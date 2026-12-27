#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""make_live_page.py EMU_DIR PAGE.html OUT.html: the Live tab's page (InfeKTIr-FM1 in the browser, one file): the
emulator as make_s3_page.py packs it, with the site's look and the demo sounds. PAGE.html: the web page's source
(infekt-fm1.html) for its patch and wave cores and the frames' record (wtlRec127). fm1/build_live.sh runs it."""
import json, pathlib, re, subprocess, sys
HERE = pathlib.Path(__file__).resolve().parent
E = HERE.parent.parent / "fm1" / "web" / "emu"
emu, src, out = map(pathlib.Path, sys.argv[1:4])
web = src.read_text(encoding="utf8")
wave = re.search(r'<script id="wavecore">(.*?)</script>', web, re.S).group(1)
cut = lambda a, b: web[web.index(a):web.index(b, web.index(a))]
rec = cut("  const wtlTrim =", "  function wtlRec(") + cut("  function wtlRec127", "  // whether the FM-1 connected")
demo = json.loads((E / "live_demo.json").read_text())
part = ("const LIVE_WV = (() => { const module = { exports: {} };\n" + wave + "\nreturn typeof WV !== 'undefined' ? WV : module.exports; })();\n"
        "const LIVE_REC = (() => { const WTL = { REC: 140 }, WV = LIVE_WV;\n" + rec + "\nreturn wtlRec127; })();\n"
        "const LIVE_DEMO = " + json.dumps(demo, separators=(",", ":")) + ";\n" + (E / "live_part.js").read_text(encoding="utf8"))
tmp = out.with_suffix(".part.js")
tmp.write_text(part, encoding="utf8")
subprocess.run([sys.executable, str(HERE / "make_s3_page.py"), str(emu), str(out), "--title", "InfeKTIr-FM1 live",
                "--bankcore", str(src), "--part", str(tmp), "--theme", str(E / "live_theme.css")], check=True)
tmp.unlink()
h = out.read_text(encoding="utf8")
h = re.sub(r'<link [^>]*fonts\.g[^>]*>\n?', "", h)               # (no fonts from other sites)
side = '''<aside class="live-side" aria-label="Sounds">
  <h2>Demo sounds</h2>
  <div id="live-demos"></div>
  <button type="button" class="plain" id="live-play" disabled aria-pressed="false">\u25B6 Play example</button>
  <button type="button" class="plain" id="live-pick">Try your own .syx / .mid</button><input type="file" id="live-file" accept=".syx,.mid,.midi" hidden>
  <select id="live-list" size="8" hidden disabled aria-label="Patches in your file"></select>
  <p id="live-note" role="status">Switch it on, then play with the mouse, touch, or the keys Q to I and A to K.</p>
</aside>
'''
h = h.replace('`INFEKTIR uses ', '`InfeKTIr-FM1 uses ').replace('<h1>INFEKTIR</h1>', '<h1>InfeKTIr-FM1 live</h1>')
m = '<div class="bar">'
assert h.count(m) == 1
h = h.replace(m, side + m)
# (the part needs the page's elements: its script and the cores before it go behind them)
k = h.index("</main>") + 7
cores = [x for x in re.findall(r"<script[^>]*>.*?</script>\n?", h[:h.index('"use strict";\nconst NS')], re.S) if "const LIVE_WV = " in x or 'id="bankcore"' in x or "const BK" in x[:400]]
for x in cores:
    assert h.count(x) == 1
    h = h.replace(x, "")
# (the hit areas over the drawn panel take its shapes' boxes once; laid out later than that, a browser gives 0 for them: taken
# again until they have a size)
a = "  const b = c.g.getBBox(), d = document.createElement(\"div\");\n"
assert h.count(a) == 1
h = h.replace(a, a.replace("const b = c.g.getBBox(), d", "const d")).replace("function hit(c, parent, attrs, cls) {", """const PLACE = [];
function placeHits() {
  for (const f of PLACE) f();
  return PLACE.length && PLACE.every((f) => f.ok);
}
addEventListener("resize", () => { if (!PLACE.every((f) => f.ok)) placeHits(); });
function hit(c, parent, attrs, cls) {""", 1)
i = h.index("  Object.assign(d.style, { left: `${b.x")
j = h.index("});\n", i) + 4
h = h[:i] + "  const place = () => {\n    const b = c.g.getBBox();\n    place.ok = b.width > 0;\n  " + h[i:j] + "  };\n  PLACE.push(place);\n  place();\n" + h[j:]
k = h.index("</main>") + 7
out.write_text(h[:k] + "\n" + "".join(cores) + h[k:], encoding="utf8")
print(f"live     {out}  {out.stat().st_size} B")
