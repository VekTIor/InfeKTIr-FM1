#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""make_guide.py SHOTS_DIR LOGO.png VERSION OUT.html: the user guide's page (print it to PDF: Chromium, A4, no margins).
SHOTS_DIR: the screens (shots.py, the host simulator's), panel.png and page-*.png (the site's, a browser's)."""
import base64, io, pathlib, sys
from PIL import Image
S, LOGO, VER, OUT = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
def uri(im, fmt="PNG", **k):
    b = io.BytesIO(); im.save(b, fmt, **k)
    return f"data:image/{fmt.lower()};base64," + base64.b64encode(b.getvalue()).decode()
def scr(n, cap=""):
    im = Image.open(S / f"{n}.png").convert("RGB").resize((480, 480), Image.NEAREST).quantize(64)
    return f'<figure class="s"><img src="{uri(im, optimize=True)}" alt="{cap or n}"><figcaption>{cap}</figcaption></figure>'
def row(*a): return '<div class="row">' + "".join(scr(*x) for x in a) + "</div>"
def pic(n, cap, w, box=None):
    im = Image.open(S / f"{n}.png").convert("RGB")
    if box: im = im.crop(box)
    return f'<figure class="p"><img style="width:{w}" src="{uri(im, "JPEG", quality=88)}" alt="{cap}"><figcaption>{cap}</figcaption></figure>'
def tab(head, *rows): return "<table><tr>" + "".join(f"<th>{h}</th>" for h in head) + "</tr>" + "".join("<tr>" + "".join(f"<td>{c}</td>" for c in r) + "</tr>" for r in rows) + "</table>"
K = lambda *a: " ".join(f"<kbd>{x}</kbd>" for x in a)
logo = uri(Image.open(LOGO).convert("RGB"))
CSS = """@page{size:A4;margin:0}*{box-sizing:border-box}body{margin:0;font:10.6pt/1.5 Inter,sans-serif;color:#282828;-webkit-print-color-adjust:exact;print-color-adjust:exact}
section{width:210mm;height:297mm;padding:17mm 18mm 16mm;page-break-after:always;position:relative;overflow:hidden}
section>footer{position:absolute;left:18mm;right:18mm;bottom:8mm;font-size:8.5pt;color:#6f6f6f;display:flex;justify-content:space-between}
h1{font-size:22pt;line-height:1.15;margin:0 0 4mm;font-weight:650;letter-spacing:-.01em}h2{font-size:13pt;margin:6mm 0 1.5mm;font-weight:650}p{margin:0 0 2.6mm}
ol,ul{margin:0 0 3mm;padding-left:6mm}li{margin:0 0 1.2mm}kbd{font:600 8.8pt Inter,sans-serif;background:#383838;color:#e8e8f8;border-radius:3px;padding:.4mm 1.6mm;white-space:nowrap}
table{border-collapse:collapse;width:100%;margin:1mm 0 4mm;font-size:9.8pt;line-height:1.4}th{text-align:left;background:#383838;color:#e8e8e8;font-weight:600;padding:1.4mm 2.4mm}td{padding:1.4mm 2.4mm;border-bottom:.3mm solid #c8c8c8;vertical-align:top}
.row{display:flex;gap:6mm;margin:3mm 0 4mm}figure{margin:0}.s img{width:36mm;display:block;border-radius:1.5mm}.row.b .s img{width:54mm}figcaption{font-size:8.8pt;color:#585858;margin-top:1.2mm;line-height:1.35}.s figcaption{width:36mm}.row.b .s figcaption{width:54mm}
.p{margin:3mm 0 4mm}.p img{display:block;border-radius:2mm}.note{background:#e8e8f8;border-left:1.2mm solid #b8b8c8;padding:2.6mm 4mm;margin:2mm 0 4mm;font-size:10pt}.note p:last-child{margin:0}
.warn{background:#eee7e7;border-color:#585050}.two{display:flex;gap:8mm}.two>div{flex:1}
.cover{background:#00000a;color:#e8e8e8;padding:0}.cover img.l{position:absolute;left:18mm;top:62mm;width:174mm}.cover h1{position:absolute;left:18mm;top:146mm;font-size:30pt;color:#e8e8f8}.cover p{position:absolute;left:18mm;top:162mm;color:#a8a8a8;font-size:12pt}.cover .t{position:absolute;left:18mm;right:18mm;bottom:22mm;color:#c8c8c8;columns:2;column-gap:12mm;font-size:10.6pt}.cover .t div{break-inside:avoid;display:flex;justify-content:space-between;border-bottom:.2mm solid #383838;padding:1.5mm 0}
a{color:inherit}"""
P = []
def page(title, html): P.append((title, html))
page("Install", f"""<h1>Install the firmware</h1>
<p>Open <b>vektior.github.io/InfeKTIr-FM1</b> in Chrome, Edge or Brave on a computer. Safari and Firefox cannot install it.</p>
<div class="note warn"><p><b>Back up first.</b> Installing over another firmware can lose the patches, waves and projects it saved. Save them to files before you begin.</p></div>
<div class="two"><div><ol><li>Connect the FM-1 to the computer with a USB <b>data</b> cable, directly, without a hub.</li><li>Click <b>Connect</b> at the top right and allow MIDI access.</li>
<li>Choose the sounds to add:<ul><li><b>8 demo sounds</b>, with melodies for the sequencer if you like</li><li><b>My own patches</b>: a .syx or .mid file of Virus TI single patches</li><li><b>Nothing</b></li></ul></li>
<li>Click <b>Install InfeKTIr-FM1</b> and confirm. Keep the cable in until the page says it is done.</li></ol>
<p>Only empty banks and unused patterns are filled. Patches already on your FM-1 are never overwritten by the installer.</p></div>
<div style="flex:none;width:86mm">{pic("page-install", "The Install tab", "86mm", (36, 210, 1130, 1310))}</div></div>
<h2>Adding the demo sounds later</h2><p>If your FM-1 already had patches, the installer leaves it as it is. To add the demo sounds yourself, connect and click <b>Put sounds on the FM-1</b>. They go into the first empty bank.</p>
<h2>Going back</h2><p>The same tab can put the maker's stock firmware back: download it there, choose the file, and click <b>Install the stock firmware</b>. This too can lose what is saved on the FM-1.</p>""")
page("The panel", f"""<h1>The panel</h1>{pic("panel", "The FM-1's controls, as drawn in the site's Live tab", "150mm")}
{tab(("Control", "What it does"), (K("MASTER"), "Volume"), (K("SELECT"), "Moves through tabs and lists"), (K("PRESETS"), "Chooses the patch, on any page"), (K("ALGORITHM"), "Tempo"), (K("KNOB 1-4"), "Change the four values shown on the screen"),
(K("OCT-", "OCT+"), "Octave down and up. In the patch list: the bank"), (K("HOME"), "Back to the home screen, or one level up"), (K("REC"), "HOLD on and off. In lists and dialogs: confirm"), (K("PLAY"), "Starts and stops the sequencers"))}
<h2>SHIFT: hold OCT- for half a second</h2>
{tab(("Together with SHIFT", "What it does"), (K("HOME"), "Undo the last change"), (K("SEQ"), "Stop both sequencers"), ("The two black keys C#5 and D#5", "Mono / poly"), ("The black keys A#4 and F#5", "Edit part A / part B"))}
<div class="note"><p><b>A note hangs?</b> Press OCT- and OCT+ together for a moment. Everything stops.</p></div>""")
page("Screen and patches", f"""<h1>The screen and your patches</h1><div class="row b">{scr("home", "Home: the patch, tempo, level, processor load, voices in use and connections")}{scr("preset2", "Turn PRESETS to browse. The patch loads as you go")}{scr("fx-rev", "A page: four values for the four knobs, its tabs below")}</div>
<h2>How the pages work</h2><ul><li>Press a menu button, then turn {K("SELECT")} to go through its tabs.</li><li>The four knobs change the four values shown. <b>--</b> means the value does nothing with the present settings.</li>
<li>For a value with names, such as an effect type, the first click opens the list. The next clicks change it.</li><li>The last tab, <b>EDIT</b>, has the less used settings. Press {K("REC")} there to open it.</li></ul>
<h2>Choose a patch</h2><p>Turn {K("PRESETS")}. There are four banks, A to D, with 128 places each. While the list shows, {K("OCT-")} and {K("OCT+")} change the bank.</p>
<h2>Save a patch</h2><div class="two"><div><ol><li>Press {K("SAVE")}. It is lit when the patch has unsaved changes.</li><li>Choose a place with {K("SELECT")} and press {K("REC")}.</li><li>Change the name if you like: {K("SELECT")} the letter, {K("KNOB 1")} the position, {K("KNOB 2")} capitals.</li><li>Press {K("REC")} to save. If the place is filled, it asks once more.</li></ol>
<p>Changes you do not save stay until you switch the FM-1 off or load the patch again.</p></div><div style="flex:none">{row(("save", "Choose a place"), ("name", "Name it"))}</div></div>""")
page("Oscillators and filters", f"""<h1>Oscillators and filters</h1><p>{K("SEL")} has two pages. The first press opens the filters, the second the oscillators.</p>
{row(("flt1", "FILTER 1: cutoff, resonance, envelope amount, key follow"), ("model", "OSC MODEL: the type of oscillators 1 and 2"), ("osc1", "OSC 1 as a HyperSaw: density and spread"))}
{tab(("Tab", "What is on it"), ("FLT1, FLT2", "The two filters"), ("FLTM", "Filter types, routing and balance. Types: low pass, high pass, band pass, band stop, analog"), ("FVEL", "How velocity changes the filters"), ("MODL", "Oscillator types: classic, HyperSaw, table"), ("OSC1, OSC2, OSC3", "The oscillators: shape or density, wave or spread, semitones, detune"), ("MIX, MIX2", "Balance, sub oscillator, noise, ring modulator, saturation"), ("FM", "FM amount and mode, sync, oscillator 3 on or off"), ("VOIC, BEND", "Mono and poly modes, portamento, transpose, pitch bend range"))}
<h2>HyperSaw</h2><p>Up to nine detuned saws in one oscillator. <b>DENS</b> sets how many are heard, <b>SPRD</b> how far apart they are. It needs more of the processor than a classic oscillator.</p>
<h2>Wavetables</h2><p>An oscillator shows <b>TABLE</b> when its patch uses a wavetable. <b>INDEX</b> moves through the table. The tables themselves come from the site (see page 11) and cannot be chosen on the device. One table oscillator plays per patch.</p>""")
page("Effects 1", f"""<h1>Effects: delay, reverb and EQ</h1><p>{K("FX")} has two pages. The first press opens delay, tape delay, reverb and EQ. Press it again for the second page.</p>
{row(("fx-dly", "DELAY"), ("fx-tape", "TAPE DELAY"), ("fx-eq", "EQ"), ("fx-lvl", "LEVEL"))}
{tab(("Tab", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"), ("DELAY", "Mode", "Send", "Time", "Colour"), ("TAPE DELAY", "Type", "Send", "Time", "Feedback"), ("REVERB", "Send", "Time", "Damping", "Type"), ("REVERB +", "Room", "Colour", "Pre-delay", "Feedback"), ("EQ", "Low gain", "Mid gain", "Mid frequency", "High gain"), ("LEVEL", "Dry", "Effect send", "Patch volume", "Panorama"))}
<ul><li><b>Tape delay:</b> <i>Clocked</i> follows the tempo, with its own time for left and right. <i>Free</i> has a time of its own. <i>Doppler</i> bends the pitch when the time moves.</li><li>The delay and the tape delay share their memory, so switching one on turns the other off. The reverb plays beside either.</li><li><b>Rooms:</b> ambience, small, large, hall. The feedback needs one of the REV+FB types.</li></ul>
{row(("fx-rev", "REVERB"), ("fx-rev2", "REVERB +"), ("fx-edit", "EDIT: the other settings"))}""")
page("Effects 2", f"""<h1>Effects: distortion to filter bank</h1><p>Press {K("FX")} twice for the second page.</p>
{row(("fx-dist", "DISTORTION"), ("fx-char", "CHARACTER"), ("fx-chor", "CHORUS"), ("fx-phas", "PHASER"))}
{tab(("Tab", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"), ("DISTORTION", "Type", "Drive", "Mix", ""), ("CHARACTER", "Type", "Amount", "Tune", ""), ("CHORUS", "Mix", "Rate", "Depth", "Feedback"), ("PHASER", "Mix", "Rate", "Depth", "Feedback"), ("FILTER BANK", "Type", "Mix", "Frequency", "Resonance"))}
<h2>Character</h2><p><i>Analog</i> is a tunable bass boost. <i>Vintage 1 to 3, pad, lead</i> and <i>bass</i> are fixed colours without further settings. <i>Widener</i> and <i>cabinet</i> have an amount and a tune.</p>
<h2>Filter bank</h2><div class="two"><div><p>A second set of filters after the sound: ring modulator, frequency shifter, vowel, comb, and several low, high and band pass filters. More types of chorus (hyper, air, vibrato, rotary) are under EDIT, CHORUS.</p></div><div style="flex:none">{row(("fx-fb", "FILTER BANK"), ("fx-fblist", "Its types"))}</div></div>
<div class="note"><p>The tape delay, reverb, character and filter bank belong to <b>part A</b>. While you edit part B, these pages say so, and {K("REC")} takes you to part A.</p></div>""")
page("Modulation", f"""<h1>Envelopes, LFOs, matrix and arpeggiator</h1>{row(("env", "AMP ENV"), ("env3", "ENV 3"), ("lfo", "LFO 1"), ("mtx1", "A matrix slot"))}
{tab(("Button", "What is there"), (K("ENV"), "Amp envelope, filter envelope, envelopes 3 and 4, and the slopes of all four"), (K("LFO"), "Three LFOs: rate, shape, amount and destination, then their mode, clock and fixed routes"), (K("EDIT"), "The modulation matrix: six slots with a source, a destination and an amount"), (K("ARP"), "The arpeggiator: mode, pattern, octaves and clock, then note length, swing and hold"))}
<p>Pressing {K("ENV")} or {K("LFO")} again goes to the next tab.</p>
<h2>Using envelopes 3 and 4</h2><p>They do nothing by themselves. Choose them as a source in the matrix:</p><ol><li>Press {K("EDIT")}, choose a slot with {K("SELECT")} and press {K("REC")}.</li><li>Set the source to <b>ENV 3</b> or <b>ENV 4</b> with {K("KNOB 1")}.</li><li>Choose a destination with {K("KNOB 2")} and an amount with {K("KNOB 3")}.</li><li>Shape the envelope under {K("ENV")}.</li></ol>
<h2>Arpeggiator</h2><div class="two"><div><p>Set a mode other than OFF and hold a chord. The modes are up, down, up/down, as played, random and chord. {K("REC")} on the home screen holds the notes for you.</p><p>A Virus TI patch that uses the TI's own arpeggiator plays held notes for now: that setting is not taken over yet.</p></div><div style="flex:none">{row(("arp", "ARP"), ("arplist", "Its modes"))}</div></div>""")
page("Sequencer", f"""<h1>The sequencers and the demo melodies</h1><p>There are two synth sequencers (one for each part) and a drum sequencer. The <b>pattern launcher</b> plays their patterns together, row after row. Press {K("SEQ")} to go from one to the next.</p>
{row(("seq", "The synth sequencer"), ("drum", "The drum sequencer"), ("launch", "The launcher, empty"), ("run", "The launcher playing"))}
<h2>Play a demo melody</h2><div class="two"><div><ol><li>Press {K("SEQ")} until you see the launcher.</li><li>On row 1, turn {K("SELECT")} one click up. The launcher's sets appear.</li><li>Choose a set with {K("KNOB 1")}. To the left are the higher numbers.</li><li>If the button does not say LOAD, turn {K("KNOB 4")}. Press {K("REC")}.</li><li>Press {K("HOME")}, then {K("PLAY")}.</li></ol><p>To stop, hold {K("OCT-")} for half a second and press {K("SEQ")}. You can play the keys over the melody.</p></div><div style="flex:none">{row(("sets", "The sets"), ("loaded", "Set 3 loaded"))}</div></div>
{tab(("Set", "Sound", "Set", "Sound"), ("1", "HYPERPAD", "5", "CHOIR ROOM"), ("2", "HYPERLEAD", "6", "ACID LINE"), ("3", "TRANCELEAD, with bass and drums", "7", "SOLID BASS"), ("4", "GLASS WALK", "8", "VOWEL MOVE"))}
<h2>Play a pattern of your own</h2><p>Press {K("SEQ")} once. Choose a pattern (PTN), switch steps on with the white keys, and press {K("PLAY")}.</p>
<div class="note"><p>TRANCELEAD also switches part B on. To go back to one part, set {K("GLO")} MULTI, MODE to SINGLE.</p></div>""")
page("Two parts and settings", f"""<h1>Two parts, PLAY mode and settings</h1><h2>Two sounds at once</h2><div class="two"><div><p>Press {K("GLO")}, choose <b>MULTI</b> and press {K("REC")}. MODE has four choices:</p><ul><li><b>Single:</b> one sound with all the voices</li><li><b>Layer:</b> both sounds on every key</li><li><b>Split:</b> part B below the split note, part A above</li><li><b>Channels:</b> each part on its own MIDI channel</li></ul><p>On the home screen, {K("HOME")} switches between editing part A and part B.</p></div><div style="flex:none">{row(("multi", "MULTI"), ("multi2", "Its modes"))}</div></div>
<h2>PLAY mode</h2><div class="two"><div><p>Seven settings of your choice on the knobs. Hold {K("PLAY")} for a second to switch it on. For another choice, hold {K("OCT-")} for half a second and press {K("PLAY")}. {K("HOME")} leaves it.</p></div><div style="flex:none">{row(("play", "PLAY mode"), ("played", "Choosing the settings"))}</div></div>
<h2>Global settings</h2><div class="two"><div>{tab((K("GLO"), "What is there"), ("TEMPO, TRANSPOSE", "For both parts"), ("VELOCITY", "How the keys respond"), ("MIDI", "Channels, ports, clock"), ("AUDIO", "Latency, voices, unison limits"), ("SEQ, DRUM KIT", "Sequencer defaults, drum sounds"))}<p>Press {K("SAVE")} to keep the changes.</p></div><div style="flex:none">{row(("midi", "MIDI"), ("audio", "AUDIO"))}</div></div>""")
page("Your own patches", f"""<h1>Your own patches and wavetables</h1><p>Everything here happens on the site, in Chrome, Edge or Brave, with the FM-1 connected by USB.</p>
<h2>Put patches on the FM-1</h2><div class="two"><div><ol><li>Open the <b>Patches</b> tab and click <b>Connect</b>.</li><li>Drop a .syx or .mid file on <b>Files</b>. Virus TI single patches are converted, with their TI settings.</li><li>Click a patch to hear it on the FM-1. This does not save it.</li><li>Choose a bank and click <b>Upload</b>.</li></ol><div class="note warn"><p>An upload overwrites the filled places in that bank.</p></div><p><b>Open patch manager</b> shows all banks, so you can move, rename and delete patches.</p></div><div style="flex:none;width:92mm">{pic("page-patches", "The Patches tab", "92mm", (36, 210, 1944, 1480))}</div></div>
<h2>Save patches to a file</h2><p>In the same tab, choose the bank under <b>Export from the FM-1</b> and click <b>Whole bank</b>. Do this before you install another firmware.</p>
<h2>Wavetables</h2><p>Patches that need a wavetable bring it along: the site sends the tables with the upload. The FM-1 has room for 375 frames, shared by all banks, so the whole example set does not fit at once. The <b>Wavetables</b> tab shows how much is used and can clear it. You can also load your own single-cycle WAV files there.</p>
<h2>Try it without an FM-1</h2><p>The <b>Live</b> tab runs the firmware in the browser, also in Safari and Firefox. Click <b>Switch on</b>, choose a demo sound, or open a patch file of your own.</p>""")
page("Good to know", f"""<h1>Good to know</h1><h2>If something is not right</h2>{tab(("What you notice", "What to do"), ("Crackles, or notes drop out", "The patch is too heavy. Play fewer notes, lower the unison (SEL, EDIT), or turn off an effect. CPU on the home screen shows the load."), ("A note hangs", "Press OCT- and OCT+ together for a moment."), ("The site does not find the FM-1", "Use Chrome, Edge or Brave and a data cable without a hub. Close other music software, then click Connect again."), ("A wavetable patch sounds plain", "Its table is not on the FM-1. Upload the patch again from the site."), ("The launcher's sets are empty", "The melodies were not installed. On the Install tab, click Put sounds on the FM-1."), ("The FM-1 does not start", "The Install tab links to a guide for recovery with a Mac."), ("The firmware crashed", "Do not switch off. Connect and click Read the crash report on the Install tab."))}
<h2>What it does not do</h2><ul><li>No Bluetooth.</li><li>No vocoder and no audio input.</li><li>Up to 14 voices. Heavy patches get fewer.</li><li>The arpeggiator settings of Virus TI patches are not taken over yet.</li><li>In a chord, the Formant oscillators take their colour from the newest note.</li><li>Some TI settings are only close. The patch list on the site marks those patches with <b>partly</b>.</li></ul>
<h2>About</h2><p>InfeKTIr-FM1 is a free firmware by VekTIor, a fork of InfeKt-FM1 by J0KERPACK. Its licence is GPL-3.0. It is an early build and errors are possible.</p>
<p>Site: vektior.github.io/InfeKTIr-FM1<br>Source and problems: github.com/VekTIor/InfeKTIr-FM1<br>Support: ko-fi.com/vektior</p>
<p style="font-size:9pt;color:#585858">An independent hobby project. It is not affiliated with or endorsed by Access Music, Kemper or M-VAVE. Product names belong to their owners and only say what the firmware works with.</p>""")
toc = "".join(f"<div><span>{t}</span><span>{i + 2}</span></div>" for i, (t, _) in enumerate(P))
h = f'<!doctype html><html lang="en"><head><meta charset="utf-8"><title>InfeKTIr-FM1 user guide {VER}</title><style>{CSS}</style></head><body><section class="cover"><img class="l" src="{logo}" alt="InfeKTIr-FM1"><h1>User guide</h1><p>Version {VER} for the M-VAVE FM-1</p><div class="t">{toc}</div></section>'
for i, (t, x) in enumerate(P): h += f"<section>{x}<footer><span>InfeKTIr-FM1 {VER}</span><span>{i + 2}</span></footer></section>"
pathlib.Path(OUT).write_text(h + "</body></html>", encoding="utf8"); print(len(P) + 1, "pages")
