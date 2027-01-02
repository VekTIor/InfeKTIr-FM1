# InfeKTIr-FM1: plan for the original FM-1 (decided 2026-12-23)

InfeKTIr-FM1 is a separate fork of InfeKt-FM1 that aims at the bigger model (TI) instead of the classic reference.
Where the two differ, the fork takes the TI's meaning. Nothing below is built for the original FM-1 yet; the S3
variant (docs/s3-port.md) has each piece behind its own build switch.

**The build: USB only.** No Bluetooth in InfeKTIr-FM1 on the original FM-1 (decided 2026-12-23): no radio code, so its
flash and memory go to the synth. A USB MIDI keyboard still plays through the USB host mode. The S3 board later gets
everything, Bluetooth included.

| Item | Decision for the FM-1 | S3 switch / place |
| --- | --- | --- |
| TI singles: unison, delay mode, ring modulator mix | Always converted as the TI plays them (no switch) | `fm1/web/emu/s3_patches.js` |
| Filter 1 analog 1 and 3 pole | Real modes in the firmware, TI meaning for every patch | `SY_TI_F1` |
| HyperSaw | Full (nine saws), it costs voices; unison gives way first when a HyperSaw is on | `SY_TI_HS` |
| Reverb beside the delay | Both, on the memory a build without Bluetooth has (to be measured); if the second ring does not fit, the one with the higher send | `SY_TI_RV` |
| Wavetable oscillator | Proposed: the frame at the patch's index as a user wave, in the converter (not confirmed) | not built |

Also decided: classic singles are translated to the TI's meaning on import (a classic reverb mode becomes the
reverb slot, and so on); a native 512-byte patch is possible in the fork (on the FM-1 it halves the bank store).

To measure before building, on the Windows PC (JieLi toolchain; the Bluetooth build needs AC79 SDK V1.2.1):
1. the processor cost of a nine-saw voice on the device or its benchmark build;
2. the free RAM, pool and flash of the two-part USB build with the three switches on (the plain USB build: 8.0 KB
   of RAM, 10.3 KB of pool free, the image 436 KB of a 568 KB slot);
3. whether a second reverb ring fits there (128 KB float, 64 KB in 16 bit), and what a single-part build frees;
4. delay and reverb together on the second core.

Open: the fork's name is one letter from the original's (ask its author); GPL-3 and MPL-2.0 duties stay; no data
of the reference instrument in anything published.

## Name (2026-12-23)

The fork's name is **InfeKTIr-FM1** (the owner's decision; InfeKTI-FM1 before). The firmware build: `fm1/build_infektir.sh`,
its package `fm1/build/infektir-fm1-usb.fwsc`. The device's USB name and the package identity are still the original's,
so that the page finds the port and the installer takes the package; they change with the page.

## The first build (2026-12-23)

`fm1/build_infektir.sh` makes `fm1/build/infektir-fm1-usb.fwsc`: build_usb.sh's build (no Bluetooth, two parts) with
`-DSY_TI_HS -DSY_TI_DS -DSY_TI_CHR -DSY_TI_X -DSY_TI_CH2 -DSY_TI_KNEE -DSY_TI_DMIX -DSY_TI_UNI -DUI_TI_LOOK -DINFEKTIR`
and `ram_kb = 68`. Image 448 KB; RAM 67.1 of 68 KB; pool 302.4 KB of 304 (its 8 KB spare kept).

- Not in it, for memory: the bigger model's reverb, the table oscillators, the filter bank, the tape delay.
- **Five banks** (A to E). The store was full; the sixth bank's sectors hold every slot's 28 page C bytes (Envelope 3
  and 4, the matrix's further destinations), a sector a bank. In RAM they sit in `shadow` past the patch, so the
  parts' swap, the undo and SAVE carry them. Frame `F0 7D 49 58 02 bb pp <28> cs F7` (bb 0..4 a bank, 7F the edit
  buffer, 7E: write what was staged), answered `F0 7D 42 55 56 bb pp st F7`; a dump (05) sends the frame after the
  single when the slot has any (flags bit 1).
- The page (`tools/web/infekt-fm1.html`): the conversion of the bigger model's singles is in its patch core (`tiMap`,
  run by `parseFile`; `setTiCaps` says what the firmware plays: the FM-1 none of the four above, the S3 emulator
  all). The bank upload, the patch manager and the preview send the page C frames; reading a slot takes them back.
  A file exported from the page does not carry them yet.
- The boot picture `tools/splash/boot_logo_infektir.png` (`splash_logo_infektir.h`), version 1.0, name INFEKTIR-FM1;
  the light screen themes.
- Checked: the host simulator's scripts (48 of 51 pass with this build's switches; the three that fail, latency and
  two of the USB host's, fail on the unchanged source in that mode too); `tests/tix_store.txt`; the page's patch core
  on a made-up single and its upload's frames through the simulator (`tools/web/test_ti_upload.mjs`): taken, loaded,
  kept over a restart, read back. Not checked: anything on the device itself; the page in a browser.
- Still the original's: the USB name and the package identity (the page finds the port and takes the package by them).
- Open: the boost's tune above 111 with an intensity reads as a Character type; `make_page.py` has no guide text
  (the quickstart's sources are not in this tree) and was run without the boot loader's package.

## On the device (2026-12-23, the owner's FM-1)

- 1.0 installs from the page, boots and plays. CX Hypersa (a HyperSaw patch of the first set): 53 to 87 % of the
  processor, 87 % with four notes held; nothing broke.
- 1.0.1: the HyperSaw asks for its step's correction only near a saw's wrap (`sy_voice.c` HS_WIN: the same bits) and
  sums the saws' ramps as integers when its sub is off (HS_SUM: 120 dB under a saw apart). The same patch: more
  voices than before at a steady 67 %.
- Decided: one heavy patch at a time is enough on the FM-1 (the second part need not carry a HyperSaw patch too).
- Next: the table oscillators in a small form (frames in the flash, the user wave bank's way).

## The table oscillator on the FM-1 (2026-12-23, 1.0.2 to 1.0.4)

- `SY_TI_WTL` (synth.h): osc 1 plays a row of user-wave records as a table's frames, two at a time, crossfaded by the
  index (osc 1's shape byte); the second frame sits in osc 3's table, so it costs no memory. Page B 62 bit 5 switches
  it; the first frame's wave in osc 1's wave byte with bits 7 and 8 in page B 23's bits 5 and 6; the frames' count in
  B 23's bits 0 to 4. A frame is built when the index leaves the pair (`sy_wtl_service`, a table a block).
- Four banks, A to D (the owner's decision); the store's other 14 sectors hold 196 frames (`app.c wf_get`, waves
  64 ..), frame `F0 7D 49 58 03 fh fl ..` to write, `04` to read, answered `57`. The last frame is the page's list of
  the tables on the device.
- The page: Wavetables tab > TI wavetables takes the player's table file (`infektir-build/private/`, never
  published); a bank upload or a preview sends the frames of the tables its patches name first, then the patches
  pointed at them (`wtlEnsure`, `wtlData`).
- On the device (the owner, 1.0.4): the first set uploaded with its tables: "11 table(s) sent, 105 of 195 frames
  used"; CX DX7 (A050, the set's one plain wavetable patch) plays. 1.0.1's HyperSaw: six notes at 67 %.
- Limits: osc 1 only; the grain, formant and wave-PWM models play their table plainly; the patch manager does not
  send tables; the pool is 44 bytes over its spare.

### Memo: later (the owner: "keep it as memo for now")

1. **More frames in the same flash**: a frame's 64 harmonics with a byte each for level and phase (about 140 bytes
   instead of 268): about 380 frames. The first set's 105 would leave about 275 for the 39 other tables of sets D and
   E (about 7 each); today 90 are left (about 2 each). To check against the present format by ear and by level.
   Or: the page shares the frames evenly (a cap a table) instead of first come, first served. Either needs the
   tables and patches sent again.
2. A "clear wavetables" action and the frames used on the connected device, in the Wavetables tab.
3. Whether the grain / formant / wave-PWM patches should play their table plainly (as now) or the classic oscillator.
4. A table on osc 2; the frames through the patch manager; whether a frame's build clicks in a fast sweep.
5. The page's wording inherited from the original ("from 0.90" and the like), its Support card (the original author's
   Ko-fi), the package identity (still the development one), a file exported from the page without the page C bytes,
   the boost's tune above 111.


## 1.0.8 and 1.0.9: filter bank, reverb, tape delay (2026-12-23)

- 1.0.8 `-DSY_TI_FB -DFBK_N=1024`: the filter bank, its state in the pool, not in the RAM code (called far). The comb's
  line 1024 frames a side: lowest note 43 Hz. Page: `TI_CAPS.fb`. On the device: CPU acceptable (the user).
- 1.0.9 `-DHYB_RV_BITS=16 -DSY_TI_RV -DSY_TI_TD -DSY_TI_TD16`: the reverb's ring in 16-bit words (the Bluetooth
  two-part build's path), so the 128 KB the float ring had hold the delay's loop and the ring side by side
  (`SY_TI_RV_SH`, synth.h): a TI single's delay and reverb play together. The tape delay's loop is the classic delay's
  memory in 16-bit words (743 ms: a clocked time longer than that is halved). Both are far functions, not RAM code.
  Page: `TI_CAPS = {fb, tape, rv}`.
- The price: no shimmer (it needs the float ring), so its menu rows are gone; 11 host scripts that count menu lines
  or name shimmer rows fail in this flag set for that reason (edit_lists, env_slopes, filt_velo, glo_autosave,
  lfo_blocks, lfo_dest_hide, menu_edit_scroll, param_sort, user_blocks, user_blocks_old, voice_blocks), beside the
  three that failed before. Pool 296,284 of 311,296.
- Not measured against the reference in this flag set: the 16-bit ring and the 16-bit tape loop (the S3 build's
  figures are the float versions').
- On the device (the user, 2026-12-23): 1.0.9 "works/sounds good"; the roadmap's steps 1-5 are done.
- Exports (page, 2026-12-23): an InfeKTIr-format file has a page C frame (type 02) after every single, zeros too;
  a single followed by one is read back as ours (`s.ours`: `tiMap` leaves its borrowed bytes, `s.tix` from the frame).
  The compatible format: the single alone. Not carried: the wavetable frames a single's table ids point at (they stay
  on the FM-1; a cleared frame store needs the original bank uploaded again).
- Site words (make_page.py brand): the fork's own for the versions, the shimmer, the successor model. The identity
  stays the development one (FM-1_4900): a release identity would put our 1.0.x under the page's version gates,
  which are the original's numbers; shown as "InfeKTIr-FM1 firmware". Open: the Support card's link (j0kerpack's Ko-fi).
- GitHub (2026-12-23): to be a real fork of j0kerpack/InfeKt-FM1, its site our installer alone, uploaded by the user.
  The publishable tree is `InfeKTIr-FM1-github/` beside the project (README.md, index.html = the installer page,
  firmware/, downloads/ with the fm1-base source as built, .gitignore); left out: `infektir-build/private`, the work
  zips, the toolchain and SDK archives, the original's site pages and installers, the superseded infekti files.
- 1.0.10 (2026-12-23): the package's own identity, FM-1_2005 + XXYYZZ (1.0.10: FM-1_2005010010), a release build
  (`build_infektir.sh`: `--set id_prefix=FM-1_2005 --release` with app.h's version). Chosen from the firmware hub's
  table (thefirmwarehub.com/kb/#ids: nothing there begins with 2005). The page: ID_PREFIX FM-1_2005, the former ids
  FM-1_49 and FM-1_13 still its own for updating (named InfeKt-FM1 x.y, or "before 1.0.10" for our development
  builds). Also: the list emptied after a whole bank upload; bank choices A to D only. To do: tell the hub
  (zven@thefirmwarehub.com) once released. Not tried: an update on the device from FM-1_4900 to the new identity.
- Levels on the FM-1 (2026-12-23, the user: "the level meter goes to red", no audible distortion). The meter's red
  segment is the output at its ceiling (ui.c MT_T, app.c out_pk). Simulator, 1.0.10's flags, sound set A, a
  four-note chord 1.5 s each (hostcmd.c `peakmark`, new): 81 of 128 at the ceiling, 123 above half scale (in the
  knee, SY_TI_KNEE), level median 13 dB under the ceiling, the loudest 1.5 dB under (006, 090, 040). s3-port.md's
  levels chapter: the reference touches its ceiling in 52 of 128 too, ours read 1.7 dB hotter (median) there.
  Not in the FM-1 flags yet: VC6_GAIN=0 (the classic model's +0.55 dB from six voices on). No change made.

## 1.0.11 (2026-12-23)

Levels (measured on the Mac against the reference; the working folder's reports/nexus_levels_2026-12-23.txt):
- `SY_TI_RDC`: the ring modulator's DC. The product of osc 1 and a synced osc 2 has a mean (-0.325 x a plain saw's
  rms a voice; the reference none), the same sign in every voice, so unisons and chords added it up in step: CX Nexus
  (A008) distorted on the device. The oscillators' mix now without its mean while the ring is on or osc 2 synced.
  FM-1 flags in the simulator: A008's chord 5 dB lower, the DC -0.034 -> -0.0005.
- The unison of 7 and 8 plays as 6 (`UNI_PATCH_N`): the reference's seventh and eighth voice are 27 to 30 dB down.
- The 1-pole and 2-pole analog modes' taps through a limit of their own (`LAD_T4_S`, `LAD_T5_S`, `LAD_T4_G`).
- `-DVC6_GAIN=0` in the FM-1's flags (the classic model's +0.55 dB from six voices on).
- Bank A after it (browser build): chords at the ceiling 12 (21 before; reference 5), patches touching it 57 (70; 52).
- Not played: the reference's voices running out on heavy singles (about 12 on A008's oscillators and filters).

The table oscillator:
- FOUND: under CLEAN oscillators (the device's) a table never cross-faded: sy_cln_osc.inc read the first frame alone,
  so the index stepped from frame to frame (a step of the whole wave at each). Now its second frame too (`CO_TV`).
  A sweep through a table in the simulator: no step left over the brightest frame's own.
- The place follows the index by at most `WTL_SLEW` (1/8) of a frame a block.
- The other table models (`sy_waves_model`, `WTL_XK`): Wave PWM, Grain Simple / Complex, Formant Simple / Complex,
  made into the wave once (not a sample at a time as the S3 variant's). The loader: the model in the other
  oscillator's table byte (B24 for osc 1, B23 for osc 2), the Formant Shift in the pulse-width byte. The formants'
  wave is the newest note's. Checked: Grain Complex at shift 0 is the wavetable (the same level), Wave PWM at 127
  silent. NOT compared with the S3 variant's oscillator or the reference.

The tape delay when its time moves (reports/tape_doppler_2026-12-23.txt): Tape Doppler follows by one pole of
100 ms, read straight (the simulator's glide: 2.11 1.40 1.14 1.05 x the pitch against the reference's 1.97 1.50 1.18
1.07); Tape Free and Clocked cross-fade over 100 ms. The reverb's clock was in since 1.0.9 (B122).

The page: tags for the bigger model's things a single uses (tiMap `s.tags`: HyperSaw, Wavetable / Wave PWM / Grain /
Formant, Filter bank, Reverb, Tape delay, Mod+, partly), in the Patches list and the organizer.

The repository (the user's decision, 2026-12-23): `wavetables/example.json` (the table pack rebuilt from recordings
of the instrument) stays public and is not ignored; README and fmhub.json say what it is.

Host: `peakmark` (peak, DC, level), `capon FILE` / `capoff` (the output into a raw file). FM-1 flags: 37 scripts
pass, the same 14 fail as in 1.0.9. S3: 51 pass. Not tried on the device.
- The clone (Documents/GitHub/InfeKTIr-FM1) is connected to the session from 2026-12-23: the publishable files are written into it directly (never .git, never wavetables/); the user commits and pushes in GitHub Desktop.

## Where things stand (2026-12-23, evening): for whoever takes over

- 1.0.11 is built (identity FM-1_2005010011) and NOT yet tried on the user's FM-1. Installer: `infektir-build/
  infektir-fm1.html`; release file `infektir-build/infektir-fm1-1.0.11.fwsc`. The clone (Documents/GitHub/
  InfeKTIr-FM1, connected) holds 1.0.11's files, uncommitted: the user commits and pushes after the device test, then
  makes release v1.0.11. Live site and release are still 1.0.10. The hub (thefirmwarehub.com) listing is pending:
  fmhub.json with the verify code is in the repository; the hub asks for tests on a device before mailing
  zven@thefirmwarehub.com (install from V15 and from another firmware, leave again, an interrupted update).
- To test on the device: A008 (the chord that distorted), a Wavetable patch's index sweep (A050), a Formant / Grain
  patch (A006) and its processor load, a firmware update with the page in the background (the page's wait fix).
- Not verified: the Grain / Formant / Wave PWM models against the S3 variant or the reference; the processor load
  of their table builds; an update from FM-1_4900 to the new identity on a device.
- Open, by the user's order of interest: an intro animation at boot (later; options: fade and glow, a reveal, an
  animated icon; the display's full redraw is slow, flash has about 200 KB free, no RAM needed); the TI settings
  editable on the device (menu pages); wavetables following patches in the organizer; the reference's voice limit
  on heavy singles; Formant Spread and Local Detune; bank E's comparison on the FM-1 flags.
- Machines: this PC builds the firmware (scratch: ~/work/firmware/{cleaner,fm1-base}, toolchain ~/.jieli; /tmp/hostfm.sh
  HOSTDIR builds the simulator with the FM-1's flags; a new session may have to set the scratch up again from the
  connected folder: firmware/cleaner there is complete). The Mac mini has REAPER + the reference and ti-ref/ (reports,
  tests, the patch reports/levels_fix_2026-12-23.patch already applied here). One machine at a time.
- Rules that stay: nothing from the instrument's firmware goes into the source (audio and patch dumps only); the user
  commits, pushes and publishes, not the assistant; `infektir-build/private/` (sound sets, the table pack as
  example.json) is the user's; the user chose to publish wavetables/example.json in the repository and to keep it.

### 1.0.11 on the device (the user, 2026-12-23 19:58)

- A008 CX Nexus: still clips with several notes or one note played very fast; 90 % of the processor.
- A050 CX DX7 (wavetable): "a bit loud but ok". A004: ok.
- A006 CX 8205 (Formant): "sounds reasonable", but stutters with fast play.
- A017 CX SH-200: too many notes or fast play crackles.

Read as (not yet acted on):
1. Voices. A008 and A017 run the processor out (90 %; crackle) and stack more voices than the reference plays
   (about 12 on A008's oscillators and filters, nx9; here 14, and a fast repeated note keeps the old note's release
   under the new one). One thing would answer both: a voice budget by the single's weight (unison x HyperSaw x analog
   mode x ring / osc 3), taken from the newest notes, releases first. app.c has a governor (GOV_BUD, the unison caps
   SY_UNI_CAP: look there first: its costs do not know the bigger model's things).
2. The formant models' table. A new note builds two tables anew (sy_waves_build's 33 000 sines + sy_waves_model, in
   app_render, one a block): more than a block's time, so the audio stutters. To do: the base wave by rotation too
   (no sine a point) and its one level only; the build in slices over several blocks (in place, level by level: a
   short morph, not a stall), or a spare table if the pool finds 7.2 KB; a note's key quantised (a table per two or
   three semitones) and no new build while one runs.
3. Levels: A050 a little loud (the table oscillator's level against the reference on the FM-1's small oscillator was
   never compared).

## 1.0.12 (2026-12-23)

After 1.0.11 on the device (above): two changes, neither tried on the device yet.
- The governor and the budget hold the voices lower (app.c, under INFEKTIR): GOV_PCT 95 -> 84, BUD_ON 88 -> 76,
  BUD_PCT 72 -> 62. The mechanism is the original's (the voices that fit from a voice's measured cost; over BUD_ON
  the quietest release tails fade first, then extra unison voices); the numbers are a first setting, to be tuned by
  what the device shows on A008 and A017.
- A model's wave is made by a job in slices (sy_waves.c sy_waves_job, sy_waves_job_step: 32 harmonics' sums a call,
  by rotation; the plain wave's sines are not computed for it any more; a level goes into the table whole), about
  nine blocks (26 ms) a wave, the old wave playing meanwhile; one job at a time over both parts; a patch's load runs
  it to the end at once. The formants' wave is made per two keys. The job's work space is 3.1 KB of the pool
  (299,240 of 311,296). Simulator: the models' levels as in 1.0.11, the sweep as smooth; 37 scripts pass as before.

### 1.0.12 on the device (the user, 20:07) and 1.0.13

A006, A050, A004 ok (the formant stutter gone). A008: a slight clip, high processor use. A017: "cracking hard".
- A017 in the simulator (no processor limit there): four notes 13.7 dB under the ceiling, no sample near it: not the
  level. It is the processor: unison 4 x HyperSaw x analog 1-pole, with tape delay and reverb (both on since 1.0.9;
  the tape delay and the filter bank run from the flash). The governor's floor was two notes' worth (8 such voices),
  more than fits; 1.0.12's lower targets only pressed it onto that floor.
- 1.0.13: GOV_FLOOR2 0 under INFEKTIR (the floor GOV_FLOOR = 4 voices; the unison caps give later notes fewer
  voices). Not tried on the device.
- Not done, to look at next with numbers from the device (HOME held shows the block's parts): the RAM code has about
  4.6 KB left (0x1c00000 .. 0x1c15dce of 92 KB); ti_tape is about 4 KB, ti_fbank about 5 KB in the flash: one of
  them could move if the times say the effects are the cost; the 1-pole tap's limiter (1.0.11) is a table read a
  sample a voice more.
- 1.0.13 on the device (the user, 20:12): A017 and A008 "both acceptable". 1.0.13 is the version to publish (the clone holds it, uncommitted; release file infektir-build/infektir-fm1-1.0.13.fwsc).

## 1.0.14 (2026-12-23, evening): the table models against their fitted formulas (NOT yet on the device)

1.0.13 was published by the user (commit 6d8f005). Then step 2 of the open list, first half, on the PC: the FM-1's
small table oscillator in the simulator against the formulas fitted to the reference (docs/s3-port.md, the S3
variant's wt_run), table 6 of the pack, three pitches, a frame of 7 low harmonics and a bright one (19 to 64):
- Wave PWM, Grain: lines within 0.1 dB. Formant in 1.0.12 / 1.0.13: up to 8 dB off on keys an odd number of semitones
  from C4 (a wave per two keys): now a wave per key, within 0.2 dB.
- FOUND: the wave was cut to a power of two of harmonics within 64, so with the bright frame a formant patch was
  SILENT at G2 and the grains lost their top octave. Now as many harmonics as fit (SY_WM_TOP 96 at level 0, levels of
  96, 64, 32 .. 2, SY_WM_LVL; osc_setup picks a model's level by them).
- Left: above 96 x the pitch there is nothing (9.4 kHz at G2), and 3 to 5 dB is missing in 8 to 16 kHz at G3 and up.
- A wave takes about 13 blocks (38 ms) instead of 9; the peak of a frame is kept (no second sum of the whole wave).
- 37 host scripts pass as before; pool 299,520.
Second half, open: the same against the reference itself on the Mac (render fo1; tools/perf/host/hostfm.sh HOSTDIR
builds the simulator with the FM-1's flags there too).

## 1.0.15 (2026-12-23, night): the table oscillator against the reference (the Mac; NOT yet on the device)

The working folder's reports/fm1_tables_2026-12-23.txt has the figures.
- FOUND: the page sent every table at the same peak (the file's `peak` and the frame's own level dropped), so tables
  played 8 to 21 dB over the reference (the user: A050 "a bit loud"). Now: the record's trim is the frame's true peak
  (`wtlTrim`, `WV.harmonics` gives `pk`), the engine's `SY_WTL_DB` -16.65. Every table, 315 cases: median -0.2 dB, 80 %
  within 1 dB, 94 % within 3. The five models on a rich table: within 0.7 dB; lines 0.6 to 1.4 dB rms from C4 up.
- The list of tables on the FM-1 is "D2" now; an older one counts as empty, so an upload sends the tables again. ALL
  banks with wavetable patches must be uploaded again (the frames' places change).
- A frame written anew marks the tables holding it (`sy_waves_stale`; `waves_update` builds them again).
- Left: 64 harmonics a frame (low notes lose their top, bright frames their level), 16 of 128 waves in seven tables,
  Formant Spread and Local Detune.
- The user manual of the first TI OS (2006) knows Classic, HyperSaw and WaveTable only: no grain, formant or wave PWM
  model in it. It says that polyphony falls with unison, reverb and the analog filter models.

- 1.0.15 built on the PC (2026-12-24, 07:45): image 460,748, pool 299,520; 37 FM-1 scripts (the same 14 fail), 51 S3. The clone stays at 1.0.13 until the user has tried it on the device.
- The page (2026-12-24): "Load example wavetables" (wavetables/example.json beside the page, from a page on the disk the site copy); a bank upload that needs tables fetches it by itself when no file is loaded. The whole set does not fit (910 frames of 375).
- 1.0.15 on the device (the user, 2026-12-24 08:50): "all sound good". Put into the clone for the user to commit and push; release file infektir-build/infektir-fm1-1.0.15.fwsc.
- The page (2026-12-24): the maker's stock V16 (FM-1_016, 2026-10-21) was refused as damaged. Four of its small parts (types
  52, 251, 251, 161) are ciphered with the chip's key (their list entry has a second length, bytes 24-27) and their CRC
  is of the plain bytes; checkUfw takes only their place now. The file itself is whole (all eight CRCs verified).
- The page (2026-12-24): the patch organizer keeps a patch's table and model and sends the tables before it writes a bank,
  as the panel's bank upload does (it wrote those patches without their table before). tools/web/test_org_tables.mjs PAGE
  checks it with a simulated FM-1. Not tried on the device yet, not in the clone. An audition from the organizer does not
  send tables: a patch whose table is not on the FM-1 yet plays the classic oscillator there.
- 1.0.16 (2026-12-24): 127 harmonics a frame in the same 140 bytes (byte 11 C9: sy_waves.c uw_harm, the page's
  wtlRec127), level 0 of a plain table holds them all (up to 156 Hz; above, 64 as before). Models keep 96. Why: 41 of the
  99 tables hold over -30 dB in harmonics 65-96. All 910 frames, page to engine (tools/web/test_wtl127.*): level within
  0.7 dB of the frame's own, the top octave too (1.0.15: down to -16.6 dB, the top octave none, and one near-silent
  frame, table 92 / 11, 49 dB over: the trim's floor, now to -66 dB). C2 on table 35 in the simulator: 4.2-8.3 kHz +43 dB.
  No more CPU when playing. Image 460,932, pool 300,792; 37 / 14 FM-1 scripts as before, S3 51.
- The page: by the FM-1's identity (from 2005010016) it sends the new frames and lists them as "D3"; an older firmware
  gets the old ones. Tables of before (D2) are written again in place, by "Load example wavetables" or the next upload:
  the patches there stay right. Not on the device yet, not in the clone; the reference not compared again (Mac).
- 1.0.17 (2026-12-27): docs/revision-1.0.17.md has the engine side (faster HyperSaw, the tape delay in the RAM code: SY_TI_TDR
  in build_infektir.sh). New look for the FM-1's screen and the site, new logo, LEVEL dark grey with a red last bar, the site's
  Live tab (fm1/build_live.sh, live.html), Ko-fi to vektior. Eight demo sounds, all made here (tools/web/make_demo.mjs).
  Decision: after an install they go onto the FM-1 by default, unless the player chooses own patches or nothing; empty banks
  only, an FM-1 with patches is left as it is. This replaces "no factory patches". Decision: the firmware hub is for later.
  Checked: 37 FM-1 scripts as before, simulated installs (test_sounds.mjs), tables, Live tab. Not on a device yet.
- 1.0.17 went public on 2026-12-27 (the owner's commit f5b7e1c). 1.0.18 (same day): only the logo's colours, by the owner: the
  fill in a gradient 3C3C3C to 2D2D2D, all that was white (outline and letters) in CECECF to B7B7B9
  (tools/splash/logo_colours.py, from 1.0.17's pictures); on the boot screen, the site and the README. Not on a device yet.
- 1.0.18 went public on 2026-12-27 (the owner's commit 311cabb). 1.0.19 (same day; the owner: "can't they be written as a sequencer pattern
  for these patches?", yes to all eight with the short track): remote.c 0A / 0B (which patterns are used; one written, refused where
  one was ever used or has edits waiting; hello flag 16), the launcher set's fl (1: part B's sound needed, SINGLE goes to CHANNELS;
  2: a demo tune, the drum kit and drum LEVEL stay, the cursor to row 1). make_demo.mjs tune(): the patterns from the Live tab's
  phrases; make_page.py tunes(): the installer's part, with the box "with their melodies". A ninth sound, TRANCEBASS. Acid Line's own
  cutoff 40 to 62 (a pattern moves no controller; the Live tab's sweep is its own). The track: eight bars of the drop, no pumping.
  Checked: twelve whole installs on a simulated FM-1, the page's own messages fed to the firmware simulator, all eight sets loaded
  and played there by the panel's keys, notes right; 24 of 24 refused the second time; 37 FM-1 scripts, 51 S3. Image 458,044 B.
  The owner tested it on his FM-1 (2026-12-27: "tested"; no CPU figures given).
- What the TI has and we do not (2026-12-27, asked by the owner). FOUND in the TI singles: the arpeggiator's mode is not at B 1 (0 in all 512) but,
  by the data, at B 15 (0 .. 6: the manual's Off, Up, Down, Up+Down, As Played, Random, Chord), and its pattern 0 is "User": 32 steps
  at C 128 .. 223 (length, velocity, on), the last step at C 127. The converter reads neither: such patches play held notes. NOT yet
  compared with the reference (the Mac).
- The site (2026-12-27, the owner's report: Safari "needs live.html", Firefox's drawn panel dead): the Live tab's frame was "hidden" (not
  laid out) until it reported its size. Firefox gave getBBox 0 there, so the 49 hit areas had no size; Safari did not report. Now the
  frame is laid out but not seen while it loads (class off) and the panel measures again until it has a size (make_live_page.py PLACE).
  Reproduced and checked in Firefox 162 and WebKitGTK 2.52, Chromium as before. The firmware stays 1.0.19.
- 1.0.19 went public on 2026-12-27 (84769e7), the Live tab's fix too (e088c8d). 1.0.20: the TI's settings on the panel (docs/ti-pages.md),
  put into the clone at the owner's word ("put the 1.0.20 as well") before a test on a device. Host: every value against the bytes the page
  writes, undo, saved and loaded, part B; 34 scripts as before, 3 name the old tabs (block_labels, block_view, two_controls); S3 51.
  Image 464,164 B. Next: the user guide (PDF, a download on the site), then the arpeggiator (B 15, C 127 on).
- 1.0.20's logo (the owner, 2026-12-27: "i dont really see a gradient"): the fill A8A8A8 to 101010 instead of 3C3C3C to 2D2D2D (his choice after 6F6F6F to 282828).
- Asked for: Alan Marcero's free TI bank (128 patches) in bank B. Not in: no licence with it or found on his site; to be asked by the owner.
- Decision (the owner, 2026-12-27): other people's patch banks stay out of the repository and the installer until the project is finished and
  their makers were asked; until then for his own use only (infektir-build/private/).

## User guide and the original's 1.32.2 (27 Dec)

- User guide: `InfeKTIr-FM1-User-Guide.pdf` beside the page, a download link on the Install tab (no Guide tab). Made by
  `tools/guide` (shots.py the screens, make_guide.py the page, make_pdf.mjs the PDF).
- The original released the source of 1.32.2 (our base is 1.26.0). The user: **do NOT merge**. We go over its changes point
  by point and he decides which are useful; anything taken is brought over by itself and tested.
- The comparison set (`tools/titest`: make_set.py, convert.mjs, render.py, compare.py): 245 states in one MIDI file, through
  the reference plug-in on the Mac (ti-ref/wav/titest.wav, reports/titest_2026-12-27.txt), our engine and the original's
  1.32.2. Mean distance from the reference, ours 1.0.20 / his: LFO symmetry 109 / 8 cents, envelope mode 66 / 2, waves 6-67
  23 / 14, LFO 3 on the pulse widths 13 / 2 dB, noise 2.6 / 0.8, noise FM 3.6 / 1.8, analog filter 5.4 / 3.3, velocity to
  filter 2 7.1 / 7.0, delay alike, envelopes and velocity to volume the same. Open in both: the delay, velocity to filter 2.
- Agreed order, a test version each: (1) 1.0.21 the LFOs, TRS MIDI, RANDOMIZE; (2) noise, velocity to filter 2; (3) the
  analog filter. After each: the set again, the demo sounds, then the user's FM-1.

### 1.0.21 (built 27 Dec; not yet on a device)

- LFOs from 1.32.2 (engine/synth.c, sy_tables.c, sy_hyb_lfow.c): the set's LFO tests equal his, all others as 1.0.20. Of the
  user's 128 singles 90 change, one audibly (123: 4 dB closer to the reference's recording); the demo sounds do not.
- RANDOMIZE varies the patch the list opened on or rested on (his test rnd_base_c1322 passes; it fails on 1.0.20).
- The platform's TRS reader: `fm1/fm1-base-trs.patch`, put on fm1-base by build_infektir.sh; its model test passes. +128
  bytes of ring; to be tested with a keyboard on the TRS jack.
- Host scripts: the same outdated ones fail as on 1.0.20 (old tabs), S3 52 pass. .ram_text + .data 94,040 of 94,208 bytes.
- On the device (the user, 27 Dec): 123 sounds fine, 008 does not crackle but is loud; TRS MIDI and RANDOMIZE NOT tested.
- The installer's last line: "Done, device Infekted" (no emoji), by the user's wish.

### 1.0.22 (never given out) and 1.0.23 (built 27 Dec; not yet on a device)

- 1.0.22: the noise colour, the noise FM, velocity to filter 2's envelope (HYB_NCOL2, vd2). 1.0.23: the analog filter's loop
  (LAD_S1, LAD_S2). The set, 1.0.21 / 1.0.23: noise 2.6 / 0.8 dB, noise FM 3.6 / 1.8, analog filter 5.4 / 3.3: his results.
  Of the user's 128 singles the filter changes 24: tone error 5.06 to 4.96 dB, movement 1.39 to 1.23 in the mean (112 -1.9 dB).
- .ram_text + .data 93,712 of 94,208 bytes.
- OPEN, the levels: 008 (CX Nexus) is loud against the reference's recording: 3.0 dB (a note), 5.9 dB (a chord) over the set's
  usual; it was so in 1.0.20. The filter is not the cause. The excess goes with the unison's voices: median 0 dB to 4 voices,
  1.7 at 5, 4.3 at 8 (5 singles). Next: a unison series against the reference on the Mac; also 34, 106, 90, 76, 6.

### 1.0.24 (the levels; built 27 Dec, .ram_text + .data 93,856 of 94,208 bytes; not yet on a device)

- FOUND (the reference on the Mac, titest: lvl_tests.py): the saturation types 1 to 4 left a mean in the signal, the same sign in
  every voice; the reference has none. The user's 90 (type 3): a chord stood at 0.84 of full scale, clipped and 8.3 dB loud.
  Now (SY_TI_SDC) one pole at 19.7 Hz per voice after the curve, and the ring's and the sync's mean goes INTO the curve and out
  after it (SDC_KEEP). Type 3 driven hard 7.0 dB over to 1.4; the 90's chord 8.3 to 2.3, the 40's 3.4 to 1.8.
- NOT the cause, each within 0.3 dB of the reference: the unison (1-8 voices, one note), the boost (but tune 127: +0.5 to 1.4 dB), the
  EQ, the patch volume, the other saturation types; the distortion types within about 1 dB (18 at 127, 20-24 more).
- 008 (CX Nexus) stays loud on chords (6 dB over the recording): there the reference's chord is softer than its note; most likely it
  runs out of voices (34, ATW BA: it cuts the first note of the chord from 4 unison voices on: seen). Not copied.
- 102 clicks on the reference too (release 0, full distortion). 96, 32, 70, 103: 1 to 4 dB over, the cause open.
- The renders before 1.0.24 lacked page C (tix; now in convert.mjs / lab_engine.c) and still lack the table oscillator's tables:
  no level readings for the singles with models 2-7 (6, 34, 43, 50, 106, 128 ..).
- The reference's voices: the owner heard 8, 17, 96, 102 loud on 1.0.23, 112 and 89 good; no crackle on 8.
- Next, by the owner's word: the key LEDs as a progress bar in the update loader (ldr_progress), a test version of its own.
- The site's header display: light like the firmware box, a dark bezel, dark text (the owner's wish, #d-lcd in infektir_theme.css).

## 1.0.25, in progress (27 Dec 2026)
- Patch 34 (CX ATW BA) crackling at a note start: overload, confirmed by the user on the device (CPU 101 % on a tap). GOV_MEM (app.c): the voice limit the budget came to is kept for the patch (last 16 patches, until power-off) instead of rising to the cap in every pause. The first long note after power-on can still crackle. Test build infektir-build/infektir-fm1-1.0.25-test1.fwsc; not yet tried on the device. Change set: infektir-build/change-1.0.25a.tar.gz.
- Still to do for 1.0.25: loader screen A with the 16 white keys as progress; menu buttons cycling back to home.
- test1 on the device: 34 still crackles, 008 and 102 ok. The overload guard (rvq_tick) sheds before the budget learns and goes under GOV_FLOOR. test2 (change-1.0.25c.tar.gz): gm_uni / sy_uni_lim, the unison voices the guard left of a note held alone are kept for the patch; the table pair is built at the patch load at the index (the first note no longer pays for it). Not yet tried on the device.
- test2 on the device: 34 better, a brief crackle at the start left. Its release lasts ~2.9 s, so a tap doubled the voices. test3 (change-1.0.25d.tar.gz): with sy_uni_lim set, a new note ends the released tails within two blocks. Not yet tried on the device.
- test3 on the device: 34 better again, minor crackling; the user: leave it at that for now.
- test4 (change-1.0.25f.tar.gz): the menu buttons go round to HOME (app.c menu_end; FX, SEL, ENV, LFO, EDIT, ARP, GLO); the update screen A (fm1/fm1-base-loader.patch: ldr_picture.h from tools/splash/mk_update.py, ldr_keys.c the 16 white keys as progress, FL_WAIT_HOOK in fm1_flash_wait.h). ota.bin 14022 B of 19968. Checked on the host: the update 1.0.24 -> 1.0.25, 20 power cuts each finished by the next run, the key lights on a model of the 595 chain. Not yet run on the device. Still to do: the guide PDF, live.html and the site for 1.0.25.
- test4 on the device: all works (menus, update screen, key lights). test5 (change-1.0.25g.tar.gz): the user asked for the keys to fade in to the next %: ldr_keys.c lk_picture. Not yet run on the device.
- test5 on the device: all works. 1.0.25 is the version for GitHub (1.0.24 skipped; everything in it is in 1.0.25). Open for later: the minor crackle left on patch 34 at a note start; the first note after power-on still learns the limit.

## 1.0.26, in progress: the loud patches (27 Dec 2026)
- 49 is loud on the TI too (a note +0.8 dB, a chord start +3 dB). Ours against the set recordings (lev25): 8, 76, 103, 25, 70, 32, 96, 93, 108, 3, 75, 122, 14, 126 are 2 to 5 dB over; most of them hardly change between takes of ours, so it is not chance, but one TI take varies by some dB (free oscillators and LFOs): several takes are needed.
- No setting is common to them (109 patches: the fundamental is -0.6 dB in the median; analog 1-pole patches +1.2 dB in the median though the single-note filter tests agree within 0.3 to 2 dB).
- 25: a rumble at a first note is portamento from the start pitch (A 5 = 35); what the TI starts from: measured in the same job.
- The job for the Mac: private/titest/009_loud.lua (13.9 min: 12 patches, 9 versions each, 5 takes; portamento 4 tests).

- 1.0.26 test1 (infektir-1.0.26-changes-test1.tar.gz; not yet tried on the device): measured on the Mac (jobs 205-210: loud, sync, wavs, sgn, stp, grp). (1) The 62 designed waves half mixed with the saw were 1.8 dB over in the mean, up to 6: WAVE_TURN, one phase turn a wave from one level each; now 0.4. (2) The triangle on osc 1 and 2 2 dB loud: 1.75 dB under the sine. (3) uni_late: with the init phase on, a heavy patch's unison voices start up to 1.3 ms apart. Sync was right within 0.2 dB. Held chords more than 3 dB over: 9 -> 4 of 109.
- Open: 8 chords +4.6 dB, 32 notes +4.3; 126 and 76 chords 3 to 4 dB under; unison with init phase 0: the first voices of ours 5 dB under in a saw test (the reference's nearer in step than a random start); the source in the project folder is still 1.0.25.
- 1.0.26 test2 (infektir-1.0.26-changes-test2b.tar.gz): test1 and, asked for by the user, the power-on light run under the logo with a loading bar (splash.c bi_hold, bi_bar), then the menu while the key lights come up; the logo time stays 1.5 s, a button skips it. Not yet run on the device.
- 1.0.26 test1/test2 on the device: all ok to the user except 126, "hot": the TI plays it as hot (peaks -5 to 0 dB); left, Patch Volume 110 takes 4 dB off.
- 8 and 32 settled (jobs 211-215: pha, rel, rel2, fix, rst). 32: two oscillators at one pitch, the level is their phase, which a voice keeps from note to note and patch to patch on the TI as here; with the init phase fixed ours is 0 to 2 dB over. 8: wave 24 had the wrong one of its two turns (test1, test2): turned; the TI adds nearly nothing from 4 to 8 voices a key on a chord (it seems to run out of voices); at 4 a key ours is ~1.5 dB over on chords, 2 to 3 on notes. Phaser, delay, reverb and filter bank with its settings on a plain sound: within ~1 dB.
- 1.0.26 test3 (infektir-1.0.26-changes-test3.tar.gz): test2 and wave 24. Not yet run on the device.
- test3 on the device: all ok (startup bar, 8, 34). 1.0.26 released from test3 as it is; the install button now says "Infekt it".

## 1.0.27, begun (27 Dec 2026): the TI arpeggiator
- 13 of the 128 patches have B 15 set (2, 24, 46, 55, 75, 82, 86, 91, 93, 98, 114, 120, 123); 4 of them the user pattern (24, 46, 98, 123), the rest presets our arp has in its classic form (sy_arp_tab.c 1-61). BUT in the set recordings OsTIrus plays held notes for the nine preset ones (envelope match 0.5 to 0.99 with our held note, about 0 with our arp on): B 15 alone may not be the switch, or the plug-in needs something more. Not to be turned on by the converter until the job 216_arp.lua (B 1, B 15, both; clocks; patterns; 91, 2, 24, 98) has said it.
- Asked by the owner: the sequencer. The TI has an arpeggiator with a pattern (up to 32 steps, each on/off, length, velocity), no step sequencer with its own notes. Ours are InfeKt-FM1's: two synth sequencers, a drum one and the launcher.

## The simple sequencer (decided by the owner, 27 Dec 2026; after the arpeggiator, a version of its own)
- "too complicated": to work like the endless sequencer of the OP-1 Field. A key played adds the next step (a chord = one step). K1 step, K2 length (1..64), K3 semitone, K4 hold. SHIFT (proposed, shown in a mockup, not objected to): K1 speed, K2 rotate, K3 swing, K4 direction. Hold on: runs by itself, a key moves the pattern; off: plays while a key is held.
- The drum sequencer goes ("the Virus TI doesn't have that either"). The pattern launcher goes. 32 patterns stay "for now".
- Own screen layout in our palette, not a copy of TE's.
- Size today (1.0.26, by symbol name, at least): synth seq 22.0 KB code / 1.4 KB RAM, drums 15.4 / 1.0, launcher 13.9 / 0.5, undo and copies 3.6 / 5.9. App slot 581,564 B, used 501,748.
- Owner, 27 Dec 2026: what is not used is not kept in the application: the drums and the launcher are compiled out (their code stays in the source, switched off, with a comment), no RAM, and their stored objects (OBJ_DRUM, OBJ_DRUMX.., OBJ_LSET) are erased and their flash places freed. So going back to 1.0.26 finds no drum patterns, kit or launcher sets: to be said in the release notes.
- Order agreed with the owner (27 Dec 2026): 1.0.27 the TI arpeggiator with its user patterns (first the Mac: job 216_arp.lua); 1.0.28 the simple sequencer, drums and launcher out, its step screen also the arp pattern editor; 1.0.29 soft knobs per patch (B 51-55, 60-63 are candidates, NOT verified) and Arp to Matrix if its place in the patch is found. Formant Spread and Local Detune: decided after that (in the 128 set one patch, 86, uses the spread, none the detune; .ram_text has 336 B left).

- MEASURED on the Mac (27 Dec 2026, jobs 216-219): the arpeggiator is switched by B 1 (1 Up .. 6 Chord; 7 = off). B 15 does NOTHING in OsTIrus: the notes above that call it the mode are WRONG; 0 of the 128 patches have the arp on. To be confirmed on the hardware (91 CX Acid, a held chord). Ours = the reference in order, octaves, swing, hold, note length, presets 3 7 12 30 50 61. Presets 62, 63 added from the measurement. User pattern (B 2 = 0): C 127 last step, C 128 + 3 n length, velocity, on; gate = length / 127 of the time to the next step that is on; velocity = key + step - 100. Arp to Matrix ("Arp Input"): no source 1..127 found.
- Agreed (20:12): ONE version 1.0.27 = the simple sequencer (SQ_SIMPLE: fm1/sq_simple.inc the page, sq_simple_a.inc the playing) + the drums, kit, hat samples and launcher out of the build (source kept under #ifndef SQ_SIMPLE) + arp PATTERN USER = the rhythm of the part's SEQ pattern + presets 62 / 63. ss_boot at the first start erases the stored drums (32 KB), the hat's samples (0x93000, by their mark) and zeroes the launcher sets; PRESET's favorites are in the same object and stay. The S3 build keeps the old sequencer (52 scripts pass). Soft knobs then 1.0.28.
- 1.0.27 test1 built: .text 353,564 (1.0.26: 407,876), image as stored 411,300 of 581,564 B (1.0.26: 465,612; the 502 KB / 80 KB free said before took .ram_text unpacked: WRONG, 116 KB were free), pool 295,876 of 311,296 (300,804), RAM 66,816 of 69,632, .ram_text + .data 93,872 of 94,208. Update 1.0.26 -> 1.0.27 simulated: ok, 20 of 20 power cuts finished. Host: simple_seq_c1027.txt passes; the scripts of the drums / launcher / old steps fail as they must (to be marked). NOT yet tried on a device.
- TODO before the release: guide's sequencer page, README, publish README (identity), wrap the unused old functions, the four user patterns of TI singles not imported.
- Decided (20:47): a patch remembers its pattern, 32 patterns stay for now. SAVE of a patch keeps its part's pattern (none: OFF, or without a note) with its slot (OBJ_DRUM reused, "SSL1" first, 2 bytes a slot: the pattern + 1, a check of the patch's name); loaded with the sequencers stopped, the patch selects it; one without leaves the pattern. remote.c 0C: the page links the demo sounds to their melodies. Host: patch_pattern_c1027.txt. 1.0.27 test2 has it.
- 64 patterns (asked 20:50, NOT decided): 32 more = 3 store objects = 24 KB of flash, just the drums' OBJ_DRUMX places; 40 KB are free with the links in OBJ_DRUM, so 16 KB (0x93000) would be left. No RAM; the journal's keys (64) need the drums' 16 dropped.
- DECIDED (20:53): 64 patterns with the new storage. fm1/patstore.inc: a second store of bankstore.c's kind (5 logical sectors + a spare) in the drums' OBJ_DRUMX sectors 0x9F000..0xA4FFF (NOT joined to the banks' area: 1.0.26 would lose patches after a downgrade), 244 B a pattern, the patches' links behind the last four. The 32 old ones are taken over at the first start and compared; OBJ_SEQ / OBJ_SEQX (0x97000, 0x9B000..0x9EFFF, 24 KB) are left as they are for now as a safety net: to be freed in a later version. pt_test.c: 437 cuts while moving, 26,698 while saving, 0 wrong; wear even. The journal's keys: JR_D (0 without the drums). test3 has it; test2's links (OBJ_DRUM "SSL1") are not taken over.

## 1.0.27 test 4: the SONG page (27 Dec 2026)

- Decided by the owner: SEQ page 3 = the chain: rows of part A's and part B's patterns and how many times (1 to 8), tempo,
  both patches, both volumes, 16 songs, mute. No drums. While a song plays the patterns' HOLD is ignored; the keys play along.
- `fm1/sq_song.inc` (page, main loop), `sg_line` in `fm1/sq_simple_a.inc` (the patterns change in the audio interrupt, on
  the row's end), `pt_song` / `pt_song_put` / `sg_pack` in `fm1/patstore.inc` (47 bytes a song, behind the patches' links).
- A song's sounds load at its first PLAY, or at once when SELECT chooses it; SAVE before that keeps its own.
- remote.c 0D: the web page writes a song; the demo's Trance Lead is song 1 (8 rows), only on an FM-1 without patterns.
- Image 419 KB of 581 KB. Tests: song_c1027, simple_seq_c1027, patch_pattern_c1027, pt_test. Not yet tried on the device.
- Asked about 4 or 8 parts: not with 16 voices and the memory of two parts; more note lanes on the two sounds, or lanes to
  MIDI, would be possible. No decision.
- Test 5: white flashes on the keys during an update (reported by the owner, 27 Dec): a sector's CRC, read and compare held
  one LED column lit. The loader now steps the lights inside them (`fm1-base-lights.patch`: OTA_STEP in ota.c, reads of 128
  bytes). What is written and checked is unchanged.
- Test 5 "works perfectly" (the owner, 27 Dec: song page and update lights).
- Test 6, the owner's knob order on the SEQ pages: STEP, VELOCITY, NOTE, HOLD; with SHIFT LENGTH, SPEED, SWING, DIRECTION.
  ROTATE is gone. While K2 turns the bars are the steps' velocities; a chord has one velocity.
- Test 7 (the owner, 27 Dec): a length for every step and SLIDE. Knobs: STEP, VELOCITY, NOTE, LENGTH; with SHIFT HOLD, SPEED,
  SWING, STEPS (the pattern's length). DIRECTION is gone, its code too. SLIDE is the place below 1/4 on LENGTH (stored as
  length code 31): the step's pitch glides from the note before in 68 ms (`SY_SLIDE_X`), or in the patch's own portamento
  time if that is longer (`sl_key` in the engine). The step before is held over it, so mono patches do not start again.
- Left for later, asked and put off: REPEAT and CHANCE per step.
- Idea for a later version (the owner, after the M8 tracker's tables): SONG page 2, per row two parameters of part A and two
  of part B with an offset (CUT +40) while that row plays; the patch itself unchanged. About 2 KB for 16 songs (not beside
  the songs: 12 bytes left there; 24 KB free elsewhere). A fixed list of parameters; perhaps a glide across the row.
  Discussed (27 Dec): K1..K4 the amounts (A1, A2, B1, B2), with SHIFT the types, SELECT the row; an empty slot's K picks the type
  first. The amount is added to the patch's value and stops at the range's ends, 0 when the type changes, shown with its result.
  Asked too: a type PTH n, the part's patch replaced by patch n of the bank from that row on.
- Idea for a later version (the owner, 27 Dec): 4 or 8 tracks with limits: a voice pool shared by them, effects on two tracks
  alone or one master effect. Figures of 1.0.27: a part 31 KB (`S`, `SB`: 0x7A78) and 16 KB of chorus, 14 KB of the pool free,
  14 voices in all. 4 tracks look possible (two without effects, their struct made smaller, one shared delay / reverb), 8 not.
  First a build that measures what a track costs at rest; else 4 note lanes on the two parts.
- 1.0.27 final = test 7. Guide, README, Live page made anew; the scripts of the old sequencer marked "oldseq".

## 1.0.28: soft knobs and a new home screen (being designed with the owner, 27 Dec 2026)

- 1.0.27 is online (commit 52d8606).
- Decided: on HOME K1..K3 are the patch's three soft knobs (the TI's; where it stores them is NOT measured yet), K4 is PART A /
  PART B, with SHIFT MULTI's mode SINGLE, LAYER, SPLIT, CHANNELS. K1..K3 follow the part chosen.
- Proposed, not decided: one sound: the patch's name large with the knobs below; two parts: a row each with its level, the part
  chosen dark. Hold, octave, transpose, CPU only when they matter; latency and voices to GLO > AUDIO.
- Soft knobs in the TI's singles (27 Dec, read from two banks of patch dumps, 256 singles): B 51, 52, 53 are the three NAMES
  (numbers 0 .. 83 in use), B 62 and B 63 what knob 1 and 2 do (name 30 with 39, 51 with 42, 67 with 61, 31 with 18, 43 with 94:
  the same pairs on both knobs). B 54, 55, 60, 61 are not theirs. Open: knob 3's destination, which number is which name.
  The owner's TI shows "Shape, Pitch, Soften" for RAM-B 40 "Freaks MS" (photo): the names are a list of their own, not the
  parameters' names.
- Knob 3's destination: C 28 (the TI's third page; the same set of values as B 62, B 63, tied to the name in B 53). So a
  single has names B 51-53, destinations B 62, B 63, C 28. Open: which number is which name and which parameter.
- HOME rebuilt step by step with the owner (27 Dec): (1) one sound: bank and number (A 001) large, a little lighter, above the
  patch's name on one large line, only the widest names smaller. Names stay at 10 characters (the TI's format; 16 considered).
- (1) goes on: the level's thin line below the name stays. (2) The top bar: the mode left, then BPM, the CPU as a bar at the far
  right (the owner's choice; not a number).
- (2) done: "CPU" stays beside its bar; the bar turns red (C86058, "warm") from about 76 %, grey again a little below.
  Open: (3) two sounds, (4) the four knobs, (5) turning a knob, (6) SHIFT, (7) what shows only at times.
- (3) and (7), the owner: a second bar, like the top one, between the level's line and the knobs' names, with the remaining
  information. Drawn: OCT, TRANS, HOLD, voices (2/14), MIDI; grey at rest, light when set. To be confirmed.
- The second bar (the owner): OCT, TRANS, VOICE 2/14 (the word in front), MIDI. No HOLD (REC's light shows it).
- The second bar made calm (agreed): VOICE 2/14 left, always; one word at the right: USB while connected, lit while MIDI comes in,
  TRS in its place while the jack receives; OCT +1 and TR -5 between them only when not 0.
- (3) two sounds agreed: a row a part (A above, B below), the part chosen dark, small PART A / PART B labels stay.
- (4) the four knobs: the name with its value below (the owner; a line was tried and dropped); K4 PART / A.
  Asked: knobs of a patch without soft knobs: CUTOFF, RESO, ENV AMT proposed.
- Agreed: a patch without soft knobs has CUTOFF, RESO, ENV AMT. LAT asked about: it stays in GLO > AUDIO, not on HOME.
- (5) agreed: while a knob turns the screen stays; its block turns light (E8E8F8), the second bar shows what it really does
  ("Filter 1 Cutoff", no number), back after ~2 s. Dark: the part chosen.
- (6) proposed: SHIFT held: all four blocks dark: TRANS, VOL A, VOL B (-- with one sound), MODE.
- (6) the owner: with SHIFT K1..K3's blocks a little darker (989898, dark text); MODE dark as PART is (K4 is an item of its own).
- The owner's extra, an experiment: the logo's round emblem (without FM1, ~20 px) left of the BPM, grey, lit on the beat with a
  fade. K4's block is dark with one sound too (proposed). The CPU bar 28 px wide so that CHANNELS still fits.
- The emblem and the BPM: in the middle between the mode's end and CPU (equal gaps for every mode; CHANNELS written CHANNEL there).
- A setting LOGO BEAT ON / OFF (GLO; OFF: the emblem stays grey). The design is complete (22:38); building 1.0.28 started.
- The owner (22:44): the GitHub page is to be the project's own after this: a short line that it was forked from InfeKt-FM1, no
  "What it adds" / "What is different" sections; what it does, what it has (4 banks ...), what it has not (Bluetooth ...).
- 1.0.28 test 1: the HOME screen built (`fm1/home2.inc`, -DHOME_NEW; the old one's code stays in the source). K1..K3 are CUTOFF,
  RESO, ENV AMT of the part for now. A controller's name and value (CC SHOW) and the messages go to the second bar. The levels
  of two parts: the output's level shared out as the parts' own peaks stand (`sy_mx_lv`). Without a sequencer running the emblem
  counts by the tempo alone (under an external clock not in step with its beats then).
- The patch's type (the owner, 23:07: on the TI's screen "Bass" beside SINGLE): B 123 and B 124, Category 1 and 2 (1 Lead, 2 Bass,
  3 Pad, 5 Pluck by the names of a bank whose patches begin with their type). To go beside the slot's number on HOME.
- The maker's own manual of the older Virus (OS5, its MIDI appendix, public) names B 51 / 52 "Soft Knob 1 / 2 ShortName", B 62 / 63
  "Soft Knob-1 / 2 Single", B 123 / 124 Category 1 / 2: what was read from the dumps. Its tables give the numbers' names.
- 1.0.28 test 2: the patch's type on HOME, one sound laid out as a row of two (the owner, 23:09): number and type, the name below,
  the level across. Types 0 .. 16 from the maker's older manuals (Off, Lead, Bass, Pad, Decay, Pluck, Acid, Classic, Arpeggiator,
  Effects, Drums, Percussion, Input, Vocoder, Favourite 1-3); 17 .. 21 (the TI's own) not known, not shown. The demo sounds have
  types. The tables of the soft knobs' names and destinations are in the MIDI appendix of that manual (virus.info/download/170).
- 1.0.28 test 3: PRESET's list goes after 1.5 s (3 s before; the owner, 23:14). Offered, not decided: gone at a key played.
- Soft knobs, what each does (the maker's public Virus C manual, p. 184 "Soft Knob Destinations", numbered in its order from 0 Off):
  checked against 256 TI singles: 9 / 10 / 11 Contr 12 / 13 / 14 (the most used, then through the matrix), 18 Portamento, 19 / 20
  Unison detune / spread, 39 FM env amount, 42 Filter 1 reso, 61 LFO 3 osc amount, 64 PW velocity, 87 distortion, 94 phaser mix. The
  names' numbers of the TI are not in it (34 words, no numbers): read from the owner's TI with a page that sends 32 test singles
  to its edit buffer (three names and a category each): virus-ti-name-finder.html.
- 1.0.28 final = test 3 ("all work well", the owner, 23:20). The soft knobs' names put off (the owner). The GitHub page rewritten:
  "Alpha version", "Based on InfeKt-FM1 by J0KERPACK", no comparison with it. Guide: a page for the home screen.

## 1.0.29 (2027-01-01)

Measured step by step against the reference's audio output: a plain start patch, one setting at a time, dry first, then the
effects; then whole patches, and the same on an FM-1 over USB.
- The 100 wavetables and the digital waves 2 .. 63 are in the firmware (`engine/sy_rom_waves.h`, 80 KB, made by
  `tools/waves/make_rom_waves.py` from harmonics measured in recordings): our own reproduction from audio, nothing of the
  instrument's firmware. A patch names a table by its number; the store's 375 waves are for tables of the user's own.
- Both oscillators play tables, grains and formants; Formant Spread and Local Detune; sync and FM of a HyperSaw, a table and
  grains; osc 3 beside a table; the ring modulator in the split routing and between two tables.
- The matrix's destinations of the bigger model, all 128 numbers measured (the page's `td`): the filter bank's frequency,
  resonance and shape are 120 .. 122 here.
- Filter 2 behind an analog filter 1: its damping measured anew; its resonance fades out where both cutoffs meet.
- The song's second page (`fm1/sq_song2.inc`): two settings a part and row, with a slide; a patch from a row on.
- Load: HyperSaw, tape delay and filter bank in less time; a table's next wave is built after the block, from the time it
  has left; a chord's starts spread over the blocks.
- On an FM-1, 3,722 patches (private ones, for testing only): none crashed it, none silent, 167 with dropouts, 122 of them a
  single one. 225 whole patches against the reference: third octaves apart 4.0 dB in the median.
- Open: the arpeggiator of imported patches; digital waves moved by the matrix; synced HyperSaws with much unison on high
  notes are too dear.
- SysEx 0E (remote.c `re_fig`) answers with the load's figures; it changes nothing. GOV_TUNE is for test builds alone.

## 1.0.30 (2027-01-02)

- The arpeggiator of imported patches: its mode, and its own rhythm (33 bytes a patch; 52 such patches a bank; SysEx 05 sets one,
  06 clears). Mode 7, TO MATRIX: the keys sound as held, the steps' velocities are the matrix source 28 (ARP).
- Part B: a filter bank (not the comb) and a Character of its own, its own sends into the tape delay and the reverb; those two are
  one each: part A's settings while part A uses them, else part B's. The song setting REVERB for part B.
- The comb's sides half a semitone apart either way. Clocked tape times over 741 ms: the loop at half the rate.
- The matrix on a digital wave (destinations 8 and 13); on a table: under 0 table 0, nothing else. Not done: a slow LFO there moves the
  reference's table in steps of three.
- Grains: the Grain models' Formant Shift in whole ratios (17/16, 9/8, 6/5, 5/4, 4/3, 7/5, 3/2, 8/5, 5/3, 7/4, 15/8), the Formant
  models' tempered; frames read fast with the reference's own loss; no constant under a grain; a simple grain up to 128 times the note.
- A HyperSaw under sync goes from jump to jump. On an FM-1, the 32 heaviest patches: 251 dropouts with 1.0.29, 53 now.
- Open: patches four octaves up with synced HyperSaws; a chord's first block with two heavy parts.
