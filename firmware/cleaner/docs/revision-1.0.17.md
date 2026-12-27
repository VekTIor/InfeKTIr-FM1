# InfeKTIr-FM1 1.0.17: the revision and the new look (2026-12-27)
Written while the PC was off: NOT built for the device yet. Apply over 1.0.16: these files replace theirs; app.h by hand:
HYB_VERSION "1.0.17". Then build, stack_check, the 37 / 14 scripts, a new page.
Speed and memory (no change of sound meant)
- sy_cln_rv.c RV_NO_F: rv_net_f (the FULL reverb on a lent float ring) never runs in the USB build and sat in the RAM code.
- sy_voice.c hs_run: HS_FAST, HS_TAB, HS_SUM with the sub. Simulator, instructions of the whole engine, six notes C2 to G4:
  A057 -13 %, A017 -12, A088 -10, A074 -8, A019 -5, A011 -4, A024 -3 (first measured three octaves too high by mistake:
  the script's "midi" takes hexadecimal; up there -23 % on A017). 101 of 128 patches bit for bit the same, the others'
  difference -71 dB and less. hs_run about 1.5 KB larger in the RAM code (an estimate), a 1 KB table on the stack.
- To try on the PC, one at a time, if the RAM code has the room: -DSY_TI_TDR (tape delay), -DSY_TI_FBR (filter bank) in the
  RAM code; compare HOME's CPU on A004, A006, A008. Both off; compiled for the simulator only.
- Left: the six wave tables (two parts x three, 7.2 KB each) as 16-bit words: 21.6 KB of the pool, costs CPU on tables.
  hs_setup's sync octaves: the correction's width is the unsynced pitch's (the reference first).
The look (the owner's logo, palette and mockup)
- tools/splash/boot_logo_infektir2*.png; the boot picture 4,707 B (was 6,779). _stacked: the emblem over the word, not used.
- ui.c: the palette, silver panels, the dark strip, what is chosen in E8E8F8 (UI_TI_LIGHT 0: a dark version).
- The site: make_page.py brand() turns the colours, tools/web/infektir_theme.css is the form. Errors stay red, warnings amber.
- The Support card links to https://ko-fi.com/vektior (make_page.py brand()); the README still points to the original's.
The Live tab
- live.html beside the page: this firmware built for the browser (fm1/build_live.sh OUT.html: TI_DEFS of build_infektir.sh, so it
  is what the FM-1 runs), loaded when the tab is first opened, paused while another is shown. 590 KB. On the PC: build it into
  infektir-build/live.html after the firmware (needs "pip install ziglang"); make_publish.sh copies it.
- Eight demo sounds of our own (tools/web/make_demo.mjs -> fm1/web/emu/live_demo.json), and a visitor's own .syx / .mid, which stays
  on their computer. Wavetables from wavetables/example.json beside it, else the site's.
- Checked in Chromium, over http and from the disk: every sound gives a level, the wavetables load, the pause works.
- (The user: Wave Ride bizarre, Choir Room strange, Acid Line underwhelming.) Wave Ride: a poly LFO moved each voice's index, but
  the small table oscillator has one pair of frames for all voices: LFO 2 mono (A82 1), a smoother table (15). Choir: HyperSaws
  through the vowel filter. Acid: 303 style; a TI single's distortion needs its mix (C72). A phrase for each sound, played in the
  worklet (app_worklet.js "seq"), stopped by a key played by hand.
- Wave Ride again ("cheap"): table 66 over a HyperSaw with its sub, unison to the sides, pad character, chorus, clocked tape delay, hall.
- Choir Room: the phaser on (B 84-90).
- The owner: LEVEL's bars in the lit squares' dark grey (ui.c HM_LVL), only the clip bar red. Hyperlead: osc 2 and the sub an octave
  below. Acid Line: the cutoff 32 to 86, the release 5 to 44 and the filter's decay over the eight bars.
- The owner: Wave Ride out, Trance Lead in, with a track of its own (make_demo.mjs trance(), written for the page): part A the lead and
  its chords, part B the bass, the drums on channel 10, CC 7 pumping. web.c web_multi / web_part (the browser build alone).
Built on the PC (2026-12-27)
- Image 457,284 B, pool 300,792, RAM code and data 93,956 (the tape delay in it: SY_TI_TDR on; the filter bank is 1.3 KB too big),
  the second core's stack 1,932 of 2,048.
- After an install: the demo sounds (default), the player's file or nothing, into empty banks only (make_page.py sounds(),
  test_sounds.mjs: five whole installs on a simulated FM-1). NOT tried on a device yet.
