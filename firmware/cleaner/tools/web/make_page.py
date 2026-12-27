#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 J0KERPACK
"""The InfeKt-FM1 page with a firmware in it: infekt-fm1.html (this directory) with the firmware package (and
m-bootloader's, optional) and the Editor tab's parameter table (make_params.py, from the firmware's ui.c) embedded,
one file that installs without a server or a network (opened by a double-click). The Guide tab's quickstart (German
and English) is made from the quickstart builder (not part of this release) (fragment.py: the same bodies as its printable PDF, build.py) and
embedded too. (Since 1.18C47w2 the page carries no boot image: the Installation tab's boot image card is gone; the
firmware's own splash is unchanged.)

Two variants from the same template: by default the page as before (no sound in the browser); --synth adds the web
synth: the engine as WebAssembly (wasm/build.sh, -Oz; or --wasm a module built before), gzipped
into #wsdata, and its dock, keyboard and worklet (websynth.inc.html). The template marks what only the synth page has:
<!--WS+--> .. <!--WS.--> and /*WS+*/ .. /*WS.*/ (kept with --synth, else dropped), /*WS+*/ A /*WS-*/ B /*WS.*/ (A with
--synth, else B); without --synth the page is the template's text without the synth's lines.

    make_page.py OUT.html --fwsc FIRMWARE.fwsc [--version 0.96] [--boot m-bootloader-1.2.fwsc --boot-license LICENSE.txt]
    make_page.py OUT.html                  (no firmware: the page asks for a .fwsc file on the Installation tab)
    make_page.py OUT.html ... --synth [--wasm ws_engine.wasm]   (with the sound in the browser)
    make_page.py OUT.html ... --factory A.syx B.syx              (the factory banks: the install's option, banks A, B)
    make_page.py OUT.html ... --waves DIR                        (Sete's wavetables: the install's option)

--factory embeds two bank files as they are (single dumps, each patch's extension frame after its single), offered on
the Installation tab as "Install factory banks" (written to banks A and B after the firmware) and in the patch manager.
Without it the page has no such option and carries no bank data (the template holds none). --waves embeds a folder's
single-cycle WAVs named "Wave NN.wav" (NN from 03; their author counts the sine as 1 and the triangle as 2, the
firmware as waves 0 and 1, so "Wave NN" is the firmware's wave NN - 1, shown "WAVE NN-1": the first user slot, 2, is
"Wave 03"), named from the folder's "Read me.txt" lines "Wave NN - Name" (else "Wave NN"); the sine and triangle files
are left out (waves 0 and 1 are the engine's own, not user slots). Offered as "Install Sete's wavetables" and played
by the web synth.

The package's identity is read from it (one marker byte after each of the first 20 blocks, as the page's productOf)
and must be this firmware's (FM-1_49..., before 1.19.5 FM-1_13...); the version, when not given, comes from the identity
(FM-1_49011905: 1.19.5, FM-1_13009600: 0.96).
m-bootloader is offered on the page only when its package is the one embedded here (its SHA-256 is checked there).
"""
import argparse, base64, gzip, hashlib, json, os, pathlib, re, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
SLOT = '<script id="fwdata" type="application/json">null</script>'
EDSLOT = '<script id="eddata" type="application/json">null</script>'
FACTSLOT = '<script id="factdata" type="application/json">null</script>'
WAVESLOT = '<script id="wavedata" type="application/json">null</script>'
QUICKSTART = pathlib.Path(os.environ.get('QUICKSTART_DIR') or HERE.parents[2] / 'quickstart')
# (QUICKSTART_DIR: another copy of the quickstart's sources for the Guide tab, e.g. a release's with its version)
GUIDESLOT = '<template id="guide-{}"></template>'
WSINC = '<!--WSINC-->'
WSSLOT = '<script id="wsdata" type="application/octet-stream">null</script>'
WSMARK = re.compile(r'(?:<!--WS\+-->|/\*WS\+\*/)(.*?)(?:(?:<!--WS--->|/\*WS-\*/)(.*?))?(?:<!--WS\.-->|/\*WS\.\*/)', re.S)


def variant(html, synth):
    """the template's synth-only parts kept (synth) or dropped, its alternatives chosen"""
    out = WSMARK.sub(lambda m: m[1] if synth else (m[2] or ''), html)
    if re.search(r'<!--WS[-+.]-->|/\*WS[-+.]\*/', out):
        raise SystemExit('make_page: an unpaired WS marker in the template')
    return out


def wasm_module(path=None):
    """the web synth's module: the given file, or built now (wasm/build.sh, -Oz)"""
    if path:
        return pathlib.Path(path).read_bytes()
    with tempfile.TemporaryDirectory() as d:
        out = pathlib.Path(d) / 'ws_engine.wasm'
        subprocess.run(['sh', str(HERE / 'wasm' / 'build.sh'), str(out), '-Oz'], check=True, capture_output=True)
        return out.read_bytes()


def product_of(raw):
    """the package identity: one marker byte after each of the first 20 blocks (the page's FW.productOf)"""
    if len(raw) < 20 * 0x30:
        raise SystemExit('not an FM-1 package (too short)')
    s = ''
    for i in range(20):
        m = raw[i * 0x30 + 0x2F]
        if m != 0x7D:
            s += chr((m - i - 1) & 0xFF)
    return s


def version_of(product):
    m = re.fullmatch(r'FM-1_2005(\d\d)(\d\d)(\d\d)', product)      # (InfeKTIr-FM1's own identity: plain X.Y.Z)
    if m:
        return f'{int(m[1])}.{int(m[2])}.{int(m[3])}'
    m = re.fullmatch(r'FM-1_(?:49|13)(\d\d)(\d\d)(\d\d)', product)   # (OWN_IDS: FM-1_49, the former FM-1_13)
    if not m:
        return ''
    three = m[3] != '00' or int(m[1]) * 100 + int(m[2]) >= 126   # (1.26.0 on: always three parts, the page's versionOf)
    return f'{int(m[1])}.{m[2]}' + (f'.{int(m[3])}' if three else '')


def brand(html, logo):
    """InfeKTIr-FM1's look on the page as made: every colour written in it (#rgb, #rrggbb, rgb()/rgba() with
    numbers) goes to the owner's palette (below); the header's logo and the title are the fork's.
    Ambers and greens (warnings, the good state) stay. The texts keep the firmware's USB name: the page finds the
    port by it."""
    import base64
    import colorsys
    import io
    import re

    # (1.0.17) the owner's palette: 282828 383838 585858 6F6F6F 888888 A8A8A8 C8C8C8 E8E8E8, B8B8C8 E8E8F8 (cool), 585050.
    # The original's greys by their lightness onto its greys, its reds onto the cool ones (dark reds: the dark greys)
    GREY = ((0, 0x08), (.03, 0x12), (.07, 0x18), (.086, 0x20), (.123, 0x28), (.16, 0x30), (.19, 0x38), (.285, 0x58),
            (.47, 0x90), (.66, 0xA8), (.86, 0xC8), (.93, 0xE8), (1, 0xFF))
    ACC = ((0, (0x12, 0x12, 0x12)), (.07, (0x1C, 0x1C, 0x1C)), (.14, (0x38, 0x38, 0x38)), (.2, (0x58, 0x58, 0x58)),
           (.3, (0x88, 0x88, 0x88)), (.38, (0xB8, 0xB8, 0xC8)), (.42, (0xB8, 0xB8, 0xC8)), (.57, (0xE8, 0xE8, 0xF8)), (1, (0xF8, 0xF8, 0xFF)))

    def ramp(t, x, f):
        for (x0, y0), (x1, y1) in zip(t, t[1:]):
            if x <= x1:
                return f(y0, y1, (x - x0) / (x1 - x0))

    def turn(r, g, b):
        h, l, s = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
        if s > 0.25 and (h < 0.06 or h > 0.94):          # the reds
            return ramp(ACC, l, lambda p, q, k: tuple(round(u + (v - u) * k) for u, v in zip(p, q)))
        if s <= 0.25 and 0 < l < 1:                       # the greys (black and white, the shadows and lights, stay)
            return (ramp(GREY, l, lambda p, q, k: round(p + (q - p) * k)),) * 3
        return r, g, b

    def hexc(m):
        v = m.group(1)
        if len(v) == 3:
            v = ''.join(c * 2 for c in v)
        return '#%02x%02x%02x' % turn(int(v[0:2], 16), int(v[2:4], 16), int(v[4:6], 16))

    def rgbc(m):
        r, g, b = turn(int(m.group(2)), int(m.group(3)), int(m.group(4)))
        return f'{m.group(1)}({r}, {g}, {b}'

    cut = html.index('<img class="logo"')
    end = html.index('>', cut) + 1
    from PIL import Image
    im = Image.open(logo).convert('RGB')
    im = im.resize((560, round(im.height * 560 / im.width)), Image.LANCZOS)
    buf = io.BytesIO()
    im.save(buf, 'PNG', optimize=True)
    img = (f'<img class="logo" width="{im.width}" height="{im.height}" alt="InfeKTIr-FM1" style="mix-blend-mode: lighten" '
           f'src="data:image/png;base64,{base64.b64encode(buf.getvalue()).decode()}">')
    # writing on the accent is dark now that the accent is light; what says "wrong" keeps a colour of its own (soft red)
    KEEP = '#e79a92'
    for old, new, n in (('--on-red: #fff;', '--on-red: #282828;', 1), ('--bad: #ff5d52;', '--bad: @KEEP@;', 1),
                        ('color: #fff; background: linear-gradient(180deg, #f2333a, #b30d14)',
                         'color: #282828; background: linear-gradient(180deg, #f2333a, #b30d14)', 2)):
        assert html.count(old) == n, (old, html.count(old))
        html = html.replace(old, new)
    cut = html.index('<img class="logo"')
    end = html.index('>', cut) + 1
    parts = [html[:cut], html[end:]]
    for k in (0, 1):                                      # (colours only outside the embedded data: none has a '#', but
        p = parts[k]                                      # the firmware's base64 has no "rgb(" either; kept apart anyway)
        p = re.sub(r'#([0-9a-fA-F]{6}|[0-9a-fA-F]{3})\b(?![0-9a-zA-Z_-])', hexc, p)
        p = re.sub(r'\b(rgba?)\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})', rgbc, p)
        parts[k] = p
    html = parts[0] + img + parts[1]
    html = html.replace('@KEEP@', KEEP)
    kofi = 'href="https://ko-fi.com/j0kerpack"'            # (the fork's own page; the original's is in the README)
    assert html.count(kofi) == 1
    html = html.replace(kofi, 'href="https://ko-fi.com/vektior"')
    hw = '<p class="small"><span data-t="hwshort"></span>'            # (the user guide, tools/guide, beside the page)
    assert html.count(hw) == 1
    html = html.replace(hw, '<p class="small"><a href="InfeKTIr-FM1-User-Guide.pdf" target="_blank" rel="noopener">Download the user guide (PDF)</a></p>\n      <p class="small"><span data-t="hwshort"></span>')
    i = html.index('</style>')                             # (the page's own style: the first)
    html = html[:i] + (HERE / 'infektir_theme.css').read_text() + html[i:]
    by = '<span class="byline" aria-hidden="true">j0kerpack\'s</span>'      # (the original's byline over its logo: the
    assert html.count(by) == 1                                              # fork's logo has its own; the credit
    html = html.replace(by, '')                                             # goes to the footer instead)
    ft = '<footer>\n'
    assert html.count(ft) == 1
    html = html.replace(ft, ft + '  <p style="margin: 0 0 6px; font-size: 13px; opacity: .8">InfeKTIr-FM1 is a fork of '
                        'InfeKt-FM1 by j0kerpack (GPL-3.0).</p>\n')
    for old, new, n in (('const NAME = "InfeKt-FM1";', 'const NAME = "InfeKTIr-FM1";', 1),     # (the name the texts show)
                        # (the fork's identity, FM-1_2005 + XXYYZZ, its version plain X.Y.Z; the original's prefixes
                        # stay known, so that an FM-1 with InfeKt-FM1 or an InfeKTIr build before 1.0.10 is updated
                        # as the page's own, named as what it is)
                        ('const ID_PREFIX = "FM-1_49";', 'const ID_PREFIX = "FM-1_2005";', 1),
                        ('const FORMER_IDS = ["FM-1_13"];', 'const FORMER_IDS = ["FM-1_49", "FM-1_13"];', 1),
                        ('    if (m) return { family: true, version: `', '    if (m && p === ID_PREFIX) return { family: true, version: `${+m[1]}.${+m[2]}.${+m[3]}` };\n    if (m) return { family: true, version: `', 1),
                        ('  if (v.family) return NAME + " " + (v.version || t("d_dev"));',
                         '  if (v.family) return id.text.startsWith(FW.ID_PREFIX) ? NAME + " " + (v.version || t("d_dev")) : v.version ? "InfeKt-FM1 " + v.version : NAME + " (before 1.0.10)";', 1),
                        ('<h1 class="sr">InfeKt-FM1</h1>', '<h1 class="sr">InfeKTIr-FM1</h1>', 1),
                        ('w_doneh: "Done, device infected 😈"', 'w_doneh: "Done, device Infekted"', 1),
                        ('kofiwhy: "Want to support this project? Want more synths?"', 'kofiwhy: "Want to support InfeKTIr-FM1?"', 1),
                        ('kofiwhy: "Du m\u00f6chtest dieses Projekt unterst\u00fctzen? Mehr Synths?"', 'kofiwhy: "Du m\u00f6chtest diese Projekte unterst\u00fctzen?"', 1),
                        ('"InfeKt_', '"InfeKTIr_', 0)):                         # (the files it saves)
        assert not n or html.count(old) == n, old
        html = html.replace(old, new)
    # (the owner's page: no Editor tab, no Guide tab, English alone. The elements stay, hidden, for the code that
    # names them; the tabs' list is the three left, so nothing shows the two panels)
    for old, new in (('const TABS = ["install", "waves", "patches", "editor", "guide"];', 'const TABS = ["install", "waves", "patches", "live"];'),
                     ('class="tab" id="tab-editor"', 'class="tab" id="tab-editor" hidden'),
                     ('class="tab" id="tab-guide"', 'class="tab" id="tab-guide" hidden'),
                     ('class="plain small lang" id="lang"', 'class="plain small lang" id="lang" hidden'),
                     ('let lang = store.get("infekt.lang") === "de" ? "de" : "en";', 'let lang = "en";')):
        assert html.count(old) == 1, old
        html = html.replace(old, new)
    # (1.0.17) the Live tab: live.html beside the page (fm1/build_live.sh), loaded when the tab is first opened; its sound
    # pauses while another tab is shown. Without the file (the page alone on a disk) a word and the site's address
    m = re.search(r'    <button type="button" role="tab" class="tab" id="tab-patches"[^\n]*\n', html)
    html = html[:m.end()] + '    <button type="button" role="tab" class="tab" id="tab-live" aria-controls="panel-live">Live</button>\n' + html[m.end():]
    live = '''<section class="tabpanel" role="tabpanel" id="panel-live" aria-labelledby="tab-live" tabindex="0" hidden>
  <p class="livenote" id="live-wait" role="status">Loading the live demo \u2026</p>
  <iframe id="live-frame" title="InfeKTIr-FM1 live demo" allow="autoplay" class="off"></iframe>
</section>
<script>
(() => {
  const p = document.getElementById("panel-live"), f = document.getElementById("live-frame"), w = document.getElementById("live-wait");
  const post = (m) => { if (f.src) f.contentWindow.postMessage({ infektirLive: m }, "*"); };
  let up = false;
  new MutationObserver(() => {
    if (p.hidden) { post("hide"); return; }
    if (f.src) { post("show"); return; }
    // (never "hidden" while it loads: a frame that is not laid out measures its panel as nothing in Firefox and does not
    // report itself in Safari; class off: laid out, not seen)
    f.addEventListener("load", () => { post("show"); });
    f.src = "live.html";
    setTimeout(() => { if (!up) w.innerHTML = 'The live demo needs live.html beside this page. <a href="https://vektior.github.io/InfeKTIr-FM1/#live" target="_blank" rel="noopener">Open it on the site</a>.'; }, 12000);
  }).observe(p, { attributes: true, attributeFilter: ["hidden"] });
  addEventListener("message", (e) => {
    if (e.source !== f.contentWindow || !e.data || e.data.infektirLive !== "size") return;
    if (!up) { up = true; w.hidden = true; f.classList.remove("off"); post("show"); }
    if (e.data.h > 100) f.style.height = e.data.h + 4 + "px";
  });
})();
</script>
'''
    m = html.index('<section class="tabpanel" role="tabpanel" id="panel-patches"')
    html = html[:m] + live + html[m:]
    html = html.replace('A\u2013F', 'A\u2013D')              # (four banks: the texts' "A-F")
    # (the fork's own words where the original's name its versions, its shimmer or what this firmware does not have:
    # the English text of a key, the second of its two, de then en)
    mono = lambda x: '<span class=\\"mono\\">' + x + '</span>'
    for key, new in (
            ('d_dev', 'firmware'),          # (the identity is a development build's, without a version: fm1.toml)
            ('e_noanswer', 'No answer: InfeKTIr-FM1 over USB needed.'),
            ('w_introshort', 'Single-cycle WAVs \u2192 waves 2\u201363 \u00b7 USB'),
            ('b_intro', f'Single dumps from {mono(".syx")}/{mono(".mid")} \u2192 bank A\u2013D or edit buffer \u00b7 TI singles (512 bytes) '
                        'are converted with their TI settings \u00b7 USB only'),
            ('b_introshort', f'Single dumps from {mono(".syx")}/{mono(".mid")} \u2192 bank A\u2013D or edit buffer'),
            ('b_conv_title', 'A TI patch: converted, with the TI settings this firmware plays'),
            ('b_log_big', ' ({k} TI singles, converted)'),
            ('x_help_ix', 'InfeKTIr format: each patch as a single dump (256 bytes), followed by its own message with the '
                          'TI settings; other software skips it. Use this one for backups.'),
            ('x_help_compat', 'Compatible: the classic single format (256 bytes) alone \u00b7 the extra TI settings '
                              '(Envelope 3 and 4, the further modulation slots) are not saved.'),
            ('x_compatwarn', 'Compatible: without the extra TI settings (Envelope 3 and 4, the further modulation slots).'),
            # (the sounds put on after an install: sounds_js below)
            ('factwarn', ''), ('facthas', ''),
            ('factgo', 'Put sounds on the FM-1'), ('factask', 'Put these sounds in the first empty bank of the FM-1? Nothing stored is overwritten.'),
            ('fact_prog', 'Sounds: bank {bank} {k}/{n}'), ('fact_done', 'Done.'), ('fact_doneonly', 'Done.'),
            ('fact_fail', 'Firmware installed, the sounds not ({why}). Later: \\"Put sounds on the FM-1\\".'),
            ('fact_failonly', 'The sounds were not put on ({why}).'), ('w_banks', 'Sounds'),
            ('x_tag_drop', 'no TI extras')):
        ms = list(re.finditer(r'\b' + key + r': "((?:[^"\\]|\\.)*)"', html))
        assert len(ms) == 2, (key, len(ms))
        html = html[:ms[1].start(1)] + new + html[ms[1].end(1):]
    html = sounds(html)
    assert html.count('<title>InfeKt-FM1</title>') == 1
    return html.replace('<title>InfeKt-FM1</title>', '<title>InfeKTIr-FM1</title>')


def sounds(html):
    """(1.0.17) After an install: the demo sounds (the default), the player's own file, or nothing. In place of the original's
    factory banks, which replaced banks A and B: only empty banks are written here. An FM-1 that holds patches is left as
    it is after an update; the button puts the sounds in its first empty bank."""
    def cut(a, b, new):
        nonlocal html
        assert html.count(a) == 1, a
        i = html.index(a)
        html = html[:i] + new + html[html.index(b, i):]

    def one(a, b):
        nonlocal html
        assert html.count(a) == 1, (a, html.count(a))
        html = html.replace(a, b)
    cut('      <div id="i-factopt" hidden>', '      <div id="i-wavesopt" hidden>', '''      <div id="i-factopt" hidden>
        <fieldset class="sndopt"><legend>Sounds after installing</legend>
          <p class="opt"><input type="radio" name="i-snd" id="i-fact" value="demo" checked><label for="i-fact">8 demo sounds (the ones in the Live tab)</label></p>
          <p class="opt sub"><input type="checkbox" id="i-tunes" checked><label for="i-tunes">with their melodies for the FM-1's sequencer</label></p>
          <p class="opt"><input type="radio" name="i-snd" id="i-sndown" value="own"><label for="i-sndown">My own patches</label>
            <button type="button" class="plain small" id="i-sndpick">Choose .syx / .mid</button><input type="file" id="i-sndfile" accept=".syx,.mid,.midi,.bin" hidden> <span class="small" id="i-sndname"></span></p>
          <p class="opt"><input type="radio" name="i-snd" id="i-sndno" value="no"><label for="i-sndno">Nothing</label></p>
          <p class="small">Only empty banks and unused patterns are filled. Nothing of yours on the FM-1 is ever overwritten.</p>
          <details class="small"><summary>How to play the melodies</summary>On the FM-1: press SEQ until you see the pattern launcher (five rows of cells). On row 1, turn SELECT up for its sets. Choose one with K1, press REC to load it, HOME, then PLAY. Hold OCT- and press SEQ to stop. The keys play over the melody. TRANCELEAD also switches part B on (MULTI: CHANNELS). The melodies take 21 of the 32 patterns, 3 drum patterns and 8 of the 16 sets.</details>
        </fieldset>
      </div>
''')
    one('const factOn = () => !!FACT && !$i("factopt").hidden && $i("fact").checked;', '''let sndOwn = null;                       /* the player's own file: { name, list } */
const sndWhat = () => ($i("sndno").checked ? "no" : $i("sndown").checked && sndOwn ? "own" : "demo");
const sndDemo = () => FACT[0].slots.filter((s) => s);
const sndSeq = (() => { try { return JSON.parse($("factdata").textContent).tunes || []; } catch (_) { return []; } })();   /* the melodies: { name, bpm, a, b, d, rows } */
document.querySelectorAll('input[name="i-snd"]').forEach((e) => e.addEventListener("change", () => { $i("tunes").disabled = sndWhat() !== "demo"; }));
$i("sndpick").addEventListener("click", () => $i("sndfile").click());
$i("sndown").addEventListener("change", () => { if (!sndOwn) $i("sndfile").click(); });
$i("sndfile").addEventListener("cancel", () => { if (!sndOwn) $i("fact").checked = true; });
$i("sndfile").addEventListener("change", async (e) => {
  const f = e.target.files[0]; e.target.value = "";
  if (!f) { if (!sndOwn) $i("fact").checked = true; return; }
  let list = [];
  try { list = BK.parseFile(new Uint8Array(await f.arrayBuffer()), f.name).singles.filter((s) => s.ok); } catch (_) { /* said below */ }
  sndOwn = list.length ? { name: f.name, list } : null;
  $i("sndname").textContent = list.length ? `${f.name}: ${list.length} patches` : `${f.name}: no patches found`;
  (list.length ? $i("sndown") : $i("fact")).checked = true;
});
const factOn = () => !!FACT && !$i("factopt").hidden && sndWhat() !== "no";''')
    # the run: what it says at its end comes from the write
    one('    const total = FACT.reduce((n, B) => n + B.slots.filter((x) => x).length, 0);\n', '''    const own = sndWhat() === "own", list = own ? sndOwn.list : sndDemo(), total = Math.max(1, list.length);
''')
    one('org.writeFactory(FACT, (b, k, n) => {', 'org.writeSounds(list, { own, after, tunes: !own && $i("tunes").checked, name: own ? sndOwn.name : "InfeKTIr_demo.syx" }, (b, k, n) => {')
    one('    sayFn(() => t(after ? "fact_done" : "fact_doneonly"));\n    iLog("factory banks: written and read back");\n',
        '    sayFn(() => (after ? "Firmware installed. " : "") + r.said);\n    iLog("sounds: " + r.said);\n')
    html = html.replace('iLog(`factory banks: bank ', 'iLog(`sounds: bank ').replace('iLog("factory banks: " + ', 'iLog("sounds: " + ')
    one('  // the factory banks (FACT: [{bank, name, file, slots}]) into the FM-1', '''  // (InfeKTIr 1.0.17) singles into the FM-1's empty banks, in order from slot 1, by the write above; nothing stored is touched.
  // o.own: the player's file, more than 128 go on in the next empty bank; else the demo sounds: after an install only onto an
  // FM-1 without any patch, by the button into the first empty bank, and not twice
  async function writeSounds(list, o, onSlot) {
    if (busy) return { ok: false };
    const L = await link();
    if (!L) return { ok: false };
    if (!(await readBanks())) return { ok: false };
    const nb = nbanks(), has = (b) => DB.banks[b].slots.some((x) => x) || DB.banks[b].pending.size > 0;
    const all = [...Array(nb).keys()], free = all.filter((b) => !has(b)), abc = (l) => l.map(dLetter).join(", ");
    if (!o.own) {
      const names = new Set(all.flatMap((b) => DB.banks[b].slots.filter((x) => x).map((x) => x.name.trim())));
      const lack = list.filter((s) => !names.has(s.name.trim()));
      if (!lack.length) return { ok: true, said: "The demo sounds are on your FM-1 already." + (await tunes(o)) };
      const at = all.find((b) => DB.banks[b].slots.filter((x) => x && list.some((s) => s.name.trim() === x.name.trim())).length >= 8);
      if (at !== undefined) {            // (1.0.17's eight are there: only what is new, into free slots of that bank)
        const gap = DB.banks[at].slots.map((x, k) => (x || DB.banks[at].pending.has(k) ? -1 : k)).filter((k) => k >= 0);
        if (gap.length < lack.length || DB.banks[at].pending.size) return { ok: true, said: "The demo sounds are on your FM-1 already." };
        lack.forEach((s, i) => DB.banks[at].pending.set(gap[i], itemOf(s, o.name)));
        render();
        const r = await write({ banks: [at], quiet: true, onSlot });
        if (!r.ok) { DB.banks[at].pending.clear(); render(); return r; }
        return { ...r, said: "The demo sounds are on your FM-1 already, " + lack.map((s) => s.name.trim()).join(", ") + ` added in bank ${dLetter(at)}.` + (await tunes(o)) };
      }
      if (o.after && free.length < nb) return { ok: true, said: `Your FM-1 has patches in bank ${abc(all.filter(has))}: left as they are, no demo sounds added.` };
    }
    if (!free.length) return { ok: false, why: "no empty bank left: use the Patches tab to choose the place" };
    const put = list.slice(0, free.length * 128), used = free.slice(0, Math.ceil(put.length / 128));
    put.forEach((s, i) => DB.banks[used[i >> 7]].pending.set(i & 127, itemOf(s, o.name)));
    render();
    const r = await write({ banks: used, quiet: true, onSlot });
    if (!r.ok) { used.forEach((b) => DB.banks[b].pending.clear()); render(); return r; }
    const left = list.length - put.length;
    return { ...r, said: `${o.own ? put.length + " of your patches" : "The demo sounds"} are in bank ${abc(used)}` + (put.length <= 128 ? ` (${dLetter(used[0])}001 to ${dLetter(used[0])}${String(put.length).padStart(3, "0")}).` : ".")
                         + (left ? ` No room for the other ${left}.` : "") + (o.own ? "" : await tunes(o)) };
  }
  // (1.0.19) the demo sounds' melodies: patterns and launcher sets (remote.c 07, 08, 0A, 0B), each only where none was ever used
  // (the firmware refuses the others too); what it says goes after the sounds' line
  async function tunes(o) {
    const L = o.tunes && sndSeq.length ? await link() : null;
    if (!L) return "";
    const R = new AskLink(L.input, L.output, RE.parse), un = (h) => Uint8Array.from(atob(h), (c) => c.charCodeAt(0));
    const ask = async (m, want) => (await R.ask(m, want, 2500)) || R.ask(m, want, 2500);
    try {
      const st = await ask(RE.msg(0x0A), (r) => r.cmd === 0x4E);
      if (!st) return " Their melodies need firmware 1.0.19 or newer.";
      const bit = (off, k) => st.a[off + ((k / 7) | 0)] >> (k % 7) & 1, none = (off, n) => [...Array(n).keys()].filter((k) => !bit(off, k));
      const free = { a: none(0, 32), d: none(5, 16), s: none(8, 16) }, have = new Set(), where = new Map();
      for (let k = 0; k < 16; k++) {     // (the melodies there already: their sets)
        if (!bit(8, k)) continue;
        const r = await ask(RE.msg(7, k), (x) => x.cmd === 0x47 && x.a[0] === k);
        if (!r || r.a[1] !== 0) continue;
        const rec = RE.unpack(r.a, 4, 192);
        if (rec[3] & 2) have.add(String.fromCharCode(...rec.slice(76, 86)).trim());
      }
      DB.banks.slice(0, nbanks()).forEach((B, b) => B.slots.forEach((x, k) => { if (x && !where.has(x.name.trim())) where.set(x.name.trim(), 256 + b * 128 + k); }));
      let n = 0, full = 0, bad = 0;
      const put = async (kind, k, u) => { const r = await ask(RE.msg(0x0B, kind, k, ...RE.pack(u)), (x) => x.cmd === 0x4F && x.a[0] === kind && x.a[1] === k); return !!r && r.a[2] === 0; };
      const need = (T) => T.a.length + T.b.length, left = sndSeq.filter((T) => !have.has(T.name));
      if (free.a.length < left.reduce((x, T) => x + need(T), 0)) left.sort((x, y) => need(x) - need(y));   // (short of patterns: the small ones first)
      for (const T of left) {
        if (!where.has(T.name) || (T.nameB && !where.has(T.nameB))) continue;
        const na = T.a.length + T.b.length;
        if (free.a.length < na || free.d.length < T.d.length || !free.s.length) { full++; continue; }
        const A = free.a.splice(0, na), D = free.d.splice(0, T.d.length), s = free.s.shift(), rec = new Uint8Array(192), pa = where.get(T.name), pb = T.nameB ? where.get(T.nameB) : null;
        let ok = true;
        for (let i = 0; ok && i < na; i++) ok = await put(0, A[i], un(i < T.a.length ? T.a[i] : T.b[i - T.a.length]));
        for (let i = 0; ok && i < D.length; i++) ok = await put(1, D[i], un(T.d[i]));
        if (ok) {
          rec.set([0x4C, 0x53, 2, 2 | (T.b.length ? 1 : 0)]);
          T.rows.forEach(([a, b, d, m], i) => rec.set([a ? A[a - 1] + 1 : 0, b ? A[T.a.length + b - 1] + 1 : 0, d ? D[d - 1] + 1 : 0, m], 4 + i * 4));
          rec.set([100, 100, 60, T.bpm - 62], 68);
          const q = pb === null ? pa : pb;
          rec.set([pa & 255, pa >> 8, q & 255, q >> 8], 72);
          [T.name, T.nameB || T.name].forEach((x, i) => [...x.padEnd(10)].forEach((c, k) => { rec[76 + i * 10 + k] = c.charCodeAt(0); }));
          const r = await ask(RE.msg(8, s, ...RE.pack(rec)), (x) => x.cmd === 0x4C && x.a[0] === s);
          ok = !!r && r.a[1] === 0;
        }
        if (!ok) { bad = 1; break; }
        n++;
      }
      return (n ? ` ${n === 1 ? "1 melody is" : n + " melodies are"} in the pattern launcher's sets.` : "") + (full ? ` No room for ${full === 1 ? "one melody" : full + " melodies"}: too few unused patterns or sets.` : "") + (bad ? " The FM-1 did not take a melody: press \\"Put sounds on the FM-1\\" again with its sequencer stopped." : "");
    } finally { try { L.output.send(RE.msg(RE.BYE)); } catch (_) { /* gone */ } R.close(); }
  }
  // the factory banks (FACT: [{bank, name, file, slots}]) into the FM-1''')
    one('rename, write, writeFactory,', 'rename, write, writeFactory, writeSounds,')
    return html


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out')
    ap.add_argument('--fwsc', help="the firmware package (tools/build.py's release .fwsc)")
    ap.add_argument('--version', help='the version shown (default: from the identity)')
    ap.add_argument('--boot', help="m-bootloader's package (an FM-1_099 package)")
    ap.add_argument('--boot-license', help="m-bootloader's licence text, shown on the page when it is embedded")
    ap.add_argument('--template', default=str(HERE / 'infekt-fm1.html'))
    ap.add_argument('--demo', metavar='live_demo.json', help='the demo sounds (make_demo.mjs) offered with the install (--brand infektir)')
    ap.add_argument('--factory', nargs=2, metavar=('A.syx', 'B.syx'), help='the factory banks for banks A and B')
    ap.add_argument('--waves', metavar='DIR', help="Sete's wavetables: a folder of 'Wave NN.wav' (and 'Read me.txt')")
    ap.add_argument('--synth', action='store_true', help='the sound in the browser (the engine as WebAssembly)')
    ap.add_argument('--wasm', help='--synth: the module (wasm/build.sh); default: built now')
    ap.add_argument('--lang', choices=('de', 'en'), default='de', help='the language the page starts in')
    ap.add_argument('--brand', choices=('infektir',), help="the fork's look: the reds turned to its blue, the greys to its "
                    "navy, its logo (--logo) and its name in the title")
    ap.add_argument('--logo', help='--brand: the logo picture (default: ../splash/boot_logo_infektir2_crop.png)')
    a = ap.parse_args()
    html = pathlib.Path(a.template).read_text(encoding='utf-8')
    if a.lang == 'en':                   # (the template starts in German; a stored choice still wins)
        for old, new in (('<html lang="de">', '<html lang="en">'),
                         ('let lang = store.get("infekt.lang") === "en" ? "en" : "de";',
                          'let lang = store.get("infekt.lang") === "de" ? "de" : "en";')):
            assert html.count(old) == 1, old
            html = html.replace(old, new)
    wasm = None
    if a.synth:
        if html.count(WSINC) != 1:
            raise SystemExit(f'{a.template}: the web synth\'s place is not there')
        html = html.replace(WSINC, (HERE / 'websynth.inc.html').read_text(encoding='utf-8').rstrip('\n'))
        if html.count(WSSLOT) != 1:
            raise SystemExit('websynth.inc.html: the wsdata slot is not there')
        wasm = wasm_module(a.wasm)
        if wasm[:4] != b'\0asm':
            raise SystemExit('--wasm: not a WebAssembly module')
        html = html.replace(WSSLOT, '<script id="wsdata" type="application/octet-stream">'
                            + base64.b64encode(gzip.compress(wasm, 9, mtime=0)).decode('ascii') + '</script>')
    elif a.wasm:
        raise SystemExit('--wasm needs --synth')
    html = variant(html, a.synth)
    if html.count(SLOT) != 1:
        raise SystemExit(f'{a.template}: the fwdata slot is not there (already filled?)')
    data = None
    if a.fwsc:
        raw = pathlib.Path(a.fwsc).read_bytes()
        product = product_of(raw)
        if not product.startswith(('FM-1_2005', 'FM-1_49', 'FM-1_13')):
            raise SystemExit(f'{a.fwsc}: identity {product!r} is not this firmware (FM-1_49..., FM-1_13...)')
        data = {'product': product, 'version': a.version or version_of(product),
                'pkg': base64.b64encode(raw).decode('ascii')}
        if a.boot:
            braw = pathlib.Path(a.boot).read_bytes()
            if product_of(braw) != 'FM-1_099':
                raise SystemExit(f'{a.boot}: not an m-bootloader package (FM-1_099)')
            data['boot'] = {'sha256': hashlib.sha256(braw).hexdigest(), 'pkg': base64.b64encode(braw).decode('ascii')}
            if a.boot_license:
                data['boot']['license'] = pathlib.Path(a.boot_license).read_text(encoding='utf-8')
    elif a.boot:
        raise SystemExit('--boot needs --fwsc')
    js = json.dumps(data, ensure_ascii=True).replace('</', '<\\/')
    html = html.replace(SLOT, f'<script id="fwdata" type="application/json">{js}</script>')
    # the factory banks: the files as they are (checked: single dumps of 267 bytes, 1..128 of them, no stray bytes)
    if html.count(FACTSLOT) != 1:
        raise SystemExit(f'{a.template}: the factdata slot is not there')
    fact = None
    if a.demo:                                             # (one bank file, the sounds at 1, 2 ..: their program numbers)
        demo = json.loads(pathlib.Path(a.demo).read_text())
        syx = [bytearray(base64.b64decode(d['b64'])) for d in demo]
        nm = lambda m: bytes(m[9 + 240:9 + 250]).decode('ascii').strip()
        tunes = [{'name': nm(m), **d['seq']} for d, m in zip(demo, syx) if d.get('seq')]
        for d, m in zip(demo, list(syx)):                  # (a tune's sound for part B: after the eight)
            if d.get('part2'):
                b = bytearray(base64.b64decode(d['part2']))
                b[265] = (b[265] + len(syx) - b[8]) & 127
                b[8] = len(syx)
                syx.append(b)
                next(t for t in tunes if t['name'] == nm(m))['nameB'] = nm(b)
        fact = {'banks': [{'name': 'Demo sounds', 'file': 'InfeKTIr_demo.syx',
                           'syx': base64.b64encode(b''.join(syx)).decode('ascii')}], 'tunes': tunes}
    if a.factory:
        fact = {'banks': []}
        for k, f in enumerate(a.factory):
            raw = pathlib.Path(f).read_bytes()
            n, i = 0, 0
            while i < len(raw):
                if raw[i] != 0xF0 or raw.find(b'\xF7', i) < 0:
                    raise SystemExit(f'{f}: not a SysEx file')
                j = raw.index(b'\xF7', i) + 1
                m = raw[i:j]
                n += len(m) == 267 and m[1:4] == b'\x00\x20\x33'
                i = j
            if not 1 <= n <= 128:
                raise SystemExit(f'{f}: {n} single dumps (1..128 expected)')
            fact['banks'].append({'name': 'Factory ' + 'AB'[k], 'file': pathlib.Path(f).name,
                                  'syx': base64.b64encode(raw).decode('ascii')})
    html = html.replace(FACTSLOT, '<script id="factdata" type="application/json">' + json.dumps(fact) + '</script>')
    # the wavetables: each 'Wave NN.wav' as it is, its slot and name
    if html.count(WAVESLOT) != 1:
        raise SystemExit(f'{a.template}: the wavedata slot is not there')
    wv = None
    if a.waves:
        d = pathlib.Path(a.waves)
        names = {}
        rm = d / 'Read me.txt'
        if rm.exists():
            for ln in rm.read_text(encoding='utf-8', errors='replace').splitlines():
                m = re.fullmatch(r'\s*Wave\s+(\d{1,2})\s*-\s*(.+?)\s*', ln)
                if m:
                    names[int(m[1])] = m[2]
        wv = {'waves': []}
        for f in sorted(d.glob('*.wav')):
            m = re.fullmatch(r'Wave\s*(\d{1,2})', f.stem, re.I)
            if not m:
                continue                 # (Sine.wav, Triangle.wav: waves 0 and 1, the engine's own)
            nn = int(m[1])
            if not 3 <= nn <= 64:
                raise SystemExit(f'{f}: wave {nn} is not a user slot (03..64)')
            raw = f.read_bytes()
            if raw[:4] != b'RIFF' or raw[8:12] != b'WAVE':
                raise SystemExit(f'{f}: not a WAV file')
            nm = re.sub(r'[^\x20-\x7E]', '?', names.get(nn, f'Wave {nn:02d}'))[:10]
            wv['waves'].append({'slot': nn - 1, 'name': nm, 'wav': base64.b64encode(raw).decode('ascii')})
        if not wv['waves']:
            raise SystemExit(f'{d}: no "Wave NN.wav" in it')
    html = html.replace(WAVESLOT, '<script id="wavedata" type="application/json">' + json.dumps(wv) + '</script>')
    # the Editor tab's parameters, from the firmware's sources (make_params.py: ui.c, app.c, init_patch.h)
    ed = subprocess.run([sys.executable, str(HERE / 'make_params.py')], check=True, capture_output=True, text=True).stdout.strip()
    if html.count(EDSLOT) != 1:
        raise SystemExit(f'{a.template}: the eddata slot is not there')
    html = html.replace(EDSLOT, '<script id="eddata" type="application/json">' + ed.replace('</', '<\\/') + '</script>')
    # the Guide tab: the quickstart in both languages (../quickstart/fragment.py)
    sys.path.insert(0, str(QUICKSTART))
    try:
        import fragment
    except ModuleNotFoundError:          # (the quickstart's sources are not in this tree: the Guide tab says so)
        class fragment:                  # noqa: N801
            @staticmethod
            def fragment(lang):
                return '<p>The guide is not part of this build. See the original project\'s guide (guide.html).</p>'
    for lang in ('de', 'en'):
        slot = GUIDESLOT.format(lang)
        if html.count(slot) != 1:
            raise SystemExit(f'{a.template}: the guide-{lang} slot is not there')
        g = fragment.fragment(lang)
        if '</template' in g or '</script' in g:
            raise SystemExit(f'the {lang} guide would end its template early')
        html = html.replace(slot, f'<template id="guide-{lang}">{g}</template>')
    if a.brand:
        html = brand(html, a.logo or str(HERE.parent / 'splash' / 'boot_logo_infektir2_crop.png'))
    pathlib.Path(a.out).write_text(html, encoding='utf-8')
    what = f"{data['product']} ({data['version']}){' + m-bootloader' if 'boot' in data else ''}" if data else 'no firmware'
    if fact:
        what += ', factory banks'
    if wv:
        what += ', ' + str(len(wv['waves'])) + ' waves'
    print(f'{a.out}: {len(html.encode()) // 1024} KB, {what}'
          f'{", web synth " + str(len(wasm)) + " B" if wasm else ""}')


if __name__ == '__main__':
    main()
