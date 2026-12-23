#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""make_s3_page.py EMU_DIR OUT.html [--title TEXT] [--bankcore PAGE.html --part PART.js] [--theme LOOK.css]: fm1-base's browser emulator (EMU_DIR: index.html, worklet.js and
app.wasm, as tools/build.py --web leaves them) as one HTML file that opens from the disk: the module gzip-packed and
base64 in the page, the worklet from a Blob. The page itself is fm1-base's (MPL-2.0), changed in the two places that
load the files and in its title. EMU_DIR/app_worklet.js (the app's part of the worklet), if there, goes in front
of the worklet. --bankcore and --part: the app's part of the page as a plain script (it sets window.s3AppPart, taken
where the page would import app.js), after the "bankcore" script of the web page PAGE.html (BK: the single dumps'
parsing, MPL-2.0)."""
import argparse, base64, gzip, pathlib, re, sys

ap = argparse.ArgumentParser()
ap.add_argument("emu", type=pathlib.Path)
ap.add_argument("out", type=pathlib.Path)
ap.add_argument("--title")
ap.add_argument("--bankcore", type=pathlib.Path)
ap.add_argument("--part", type=pathlib.Path)
ap.add_argument("--theme", type=pathlib.Path)   # a style sheet put after the page's own; its first line names the drawn panel's colours
a = ap.parse_args()
page = (a.emu / "index.html").read_text(encoding="utf8")
worklet = (a.emu / "worklet.js").read_text(encoding="utf8")
wasm = (a.emu / "app.wasm").read_bytes()
if (a.emu / "app_worklet.js").exists():
    worklet = (a.emu / "app_worklet.js").read_text(encoding="utf8") + "\n" + worklet

OLD_WASM = ('fetch("app.wasm").then((r) => { if (!r.ok) throw new Error(`app.wasm: ${r.status}`); '
            'return r.arrayBuffer(); })')
OLD_WORK = 'ac.audioWorklet.addModule("worklet.js")'
for old in (OLD_WASM, OLD_WORK):
    if page.count(old) != 1:
        sys.exit("make_s3_page: fm1-base's page changed: not found once: " + old[:50])
page = page.replace(OLD_WASM, 'packedWasm()')
page = page.replace(OLD_WORK, 'packedWorklet(ac)')
if "</script>" in worklet:
    sys.exit("make_s3_page: the worklet cannot be inlined")
inline = (
    '<script id="s3wasm" type="application/octet-stream">'
    + base64.b64encode(gzip.compress(wasm, 9, mtime=0)).decode() + '</script>\n'
    '<script id="s3worklet" type="text/plain">' + worklet + '</script>\n'
    '<script>\n'
    '// one file: the module unpacked from the page (make_s3_page.py)\n'
    'async function packedWasm() {\n'
    '  const b = Uint8Array.from(atob(document.getElementById("s3wasm").textContent), (c) => c.charCodeAt(0));\n'
    '  return new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer();\n'
    '}\n'
    '// the worklet from a Blob; a page opened from the disk (origin null) may not load a blob: module, so a data: URL then\n'
    'async function packedWorklet(ac) {\n'
    '  const W = document.getElementById("s3worklet").textContent;\n'
    '  try {\n'
    '    const url = URL.createObjectURL(new Blob([W], { type: "text/javascript" }));\n'
    '    try { await ac.audioWorklet.addModule(url); } finally { URL.revokeObjectURL(url); }\n'
    '  } catch (_) {\n'
    '    await ac.audioWorklet.addModule("data:text/javascript;base64," + btoa(unescape(encodeURIComponent(W))));\n'
    '  }\n'
    '}\n'
    '</script>\n')
if a.part:
    OLD_PART = 'import("./app.js").catch(() => null)'
    if page.count(OLD_PART) != 1:
        sys.exit("make_s3_page: fm1-base's page changed: not found once: " + OLD_PART)
    page = page.replace(OLD_PART, 'Promise.resolve(window.s3AppPart || null)')
    core = re.search(r'<script id="bankcore">([\s\S]*?)</script>', a.bankcore.read_text(encoding="utf8")).group(1)
    part = a.part.read_text(encoding="utf8")
    if "</script>" in part:
        sys.exit("make_s3_page: the app's part cannot be inlined")
    inline += '<script>' + core + '</script>\n<script>\n' + part + '</script>\n'
k = page.index("<script>")
page = page[:k] + inline + page[k:]
if a.theme:
    css = a.theme.read_text(encoding="utf8")
    cols = dict(re.findall(r"(\w+)=(#[0-9a-fA-F]{6})", css.split("\n", 1)[0]))
    m = re.search(r'const BODY = "#[0-9a-fA-F]{6}", TRAY = "#[0-9a-fA-F]{6}", KEY_W = "#[0-9a-fA-F]{6}", KEY_B = "#[0-9a-fA-F]{6}", KNOB = "#[0-9a-fA-F]{6}", BTNC = "#[0-9a-fA-F]{6}", LABEL = "#[0-9a-fA-F]{6}";', page)
    if not m or set(cols) != {"BODY", "TRAY", "KEY_W", "KEY_B", "KNOB", "BTNC", "LABEL"} or "</style>" in css:
        sys.exit("make_s3_page: the theme does not fit fm1-base's page")
    page = page[:m.start()] + "const " + ", ".join('%s = "%s"' % (k, cols[k]) for k in ("BODY", "TRAY", "KEY_W", "KEY_B", "KNOB", "BTNC", "LABEL")) + ";" + page[m.end():]
    k = page.index("</head>")
    page = page[:k] + "<style>\n" + css + "</style>\n" + page[k:]
if a.title:
    i, j = page.index("<title>") + 7, page.index("</title>")
    page = page[:i] + a.title + page[j:]
a.out.write_text(page, encoding="utf8")
print(f"page     {a.out}  {a.out.stat().st_size} B (module {len(wasm)} B)")
