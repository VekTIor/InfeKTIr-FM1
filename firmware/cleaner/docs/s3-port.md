# The S3 variant

A build of InfeKt-FM1 for a board with an ESP32-S3's memory, such as RaspiAudio's announced replacement board for
the FM-1 (512 KB of RAM, 8 MB of PSRAM, 16 MB of flash). Started 2026-12 from 1.26.0.

**State: it runs on the computer and in the browser, not on an ESP32-S3.** There is no platform layer for that chip
here yet, and the board's pinout is not public. The variant is the same app and engine, built against fm1-base's
simulated FM-1 (`fm1/build_s3.sh`), with the options the FM-1's memory ruled out.

## What differs from 1.26.0's Bluetooth build

| | 1.26.0 (two parts, Bluetooth) | S3 variant |
| --- | --- | --- |
| Reverb ring | 16-bit; float only on memory lent while Bluetooth is off | float (`HYB_RV_BITS=32`), always |
| FX > SHIMMER | only with Bluetooth off at power-on | always |
| GLO > AUDIO > OSC (CLEAN oscillators) | compiled out | built in (`SY_OSC_CLEAN=1`) |
| Hi-hat tables | a separate object the update writes | in the image |
| Journal, reverb tables, LFO waves | packed for flash | the journal and reverb tables as the USB build has them |

Not changed: 16 voices (`app.c` sets `SY_MAX_VOICES`; the engine itself takes 40, its governor and unison caps are
tuned to the FM-1's processor), the delay's length, six user banks, 62 user waves. Each of these waits for a
measurement on the real chip or for the platform layer's storage.

## What it needs (measured)

The same options without the radio, linked for the FM-1 with JieLi's toolchain (`build_variant.py --set
ram_text_kb=92 --cflag=-DHYB_MULTI --cflag=-DHYB_RV_BITS=32 --cflag=-DSY_OSC_CLEAN=1 -- . --no-ble`):

| | needs | an ESP32-S3 board has |
| --- | --- | --- |
| Image (flash) | 438,908 B | 16 MB |
| RAM, `.data` + `.bss` | 65,688 B | 512 KB of RAM in the chip |
| Pool (the big buffers) | 296,932 B | 8 MB of PSRAM |
| Code kept in RAM | 92 KB region on the FM-1 | to be decided in the port |

Not measured: Bluetooth's own memory on the ESP32-S3, and the processor load.

## Checked

- The host simulator builds; 50 of the 53 host scripts pass, 3 are skipped (they test the shimmer's lock under
  Bluetooth, which this variant does not have). For two of them `tools/perf/host/hostcmd.c`'s `bleoff`, `bleis` and
  `blestis` commands now exist in every Bluetooth build, not only with `HYB_RV_LEND`.
- The same notes (the init patch, dry) rendered by the host simulators of the USB build, the Bluetooth build and this
  variant: identical samples.
- The browser module run without a browser (`tools/web/wasm_render.mjs`) against the host simulator's WAV: the level
  within 0.03 dB, octave bands within 0.06 dB above 100 Hz (the note timing differs by a few milliseconds, so no
  sample comparison).
- Not checked: a patch with reverb or shimmer, and the page in a real browser.

## Building

    sh firmware/cleaner/fm1/build_s3.sh          # host simulator, its tests, the browser emulator
    sh firmware/cleaner/fm1/build_s3.sh web      # the browser emulator alone -> emulator-s3.html

fm1-base as for the firmware (`firmware/fm1-base`, or `FM1_BASE`). The browser build wants Emscripten's `emcc`; where
that cannot be installed, `pip install ziglang` and the script uses `tools/web/emcc_zig.py` (zig's clang for
wasm32-wasi) in its place. `emulator-s3.html` is fm1-base's emulator page with the module inside it, so it opens from
the disk; it starts with empty banks (the init patch), as the firmware does.

## Patches in the page

Under the panel, "Patches" opens a `.syx` or `.mid` file of single dumps and lists them. Choosing one sends it to
the edit buffer, as a single sent to the FM-1 over USB; "Store all in bank" writes up to 128 of them into a user
bank with the bank upload's handshake. 512-byte singles of the bigger model are converted as on the web page
(`BK.bigConvert`). The parts: `fm1/web.c` (the module's `web_app_sx`: a frame to `app_sysex`),
`fm1/web/emu/app_worklet.js` and `fm1/web/emu/s3_patches.js`, with the web page's `bankcore` script for the parsing.
Stored banks last until the page is reloaded (the emulator keeps the settings objects, not the bank store).
Checked without a browser: three singles from a `.mid` into the edit buffer change the sound as their bytes say; the
bank upload's frames are taken (its result not read back).

## TI singles: the unison (2026-12-23)

A 512-byte single keeps its unison in the second block (D120 voices - 1, D121 detune, D122 pan spread, D123 LFO
phase) and leaves the classic A97-A100 at 0: all 128 singles of a TI sound set had 0 there, 101 of them a unison in
D120. The web page's converter plays such a single as the classic model would, so without unison. The S3 page's
loader (`fm1/web/emu/s3_patches.js` `tiUnison`) copies the four bytes across; the FM-1's web page is unchanged.

Measured against the reference (OsTIrus in REAPER, a plain saw patch, key 57, the lines around harmonic 24), the
reference first, then this engine with the bytes copied:

| D120 / D121 | reference: lines, cents | ours: lines, cents |
| --- | --- | --- |
| 0 / 64 | 1: +0.1 | 1: +0.8 |
| 1 / 64 | 2: -2.4 +7.5 | 2: -1.6 +8.3 |
| 2 / 64 | 3: -4.1 -1.6 +5.9 | 3: -3.7 -0.9 +6.2 |
| 7 / 64 | 6 resolved: -4.5 -3.7 -2.8 -1.2 +3.0 +7.1 | 6 resolved: -3.7 -2.9 -2.1 -0.5 +3.7 +7.9 |
| 2 / 16 | 3: -2.0 +0.1 +0.9 | 3: -1.2 +1.5 +1.9 |
| 2 / 127 | 3: -27.1 +3.0 +24.6 | 3: -25.7 -2.5 +25.7 |

The same number of voices and the same detune law; this engine reads 0.8 cent higher throughout (not looked into).
Without the copy every case plays one voice. Not compared: the pan spread, the LFO phase, the level per voice count
(the reference grows 0.8 / 1.6 / 3.4 / 5.9 dB for 2 / 3 / 5 / 8 voices, ours 0.4 / 2.8 / 5.2 / 6.6 dB over a 1.8 s
window that the beating makes uneven). The parameter map and the recordings stay outside this repository.

## The HyperSaw (2026-12-23, `SY_TI_HS`)

The bigger model's HyperSaw oscillator for osc 1 and 2, in the S3 variant only (`engine/synth.c` `hs_setup`,
`engine/sy_voice.c` `hs_run`; the classic oscillators and every other build are as before). A patch asks for it in
page B 62 / 63 (1 = HyperSaw), two bytes the classic format leaves unused; the S3 page's loader puts the TI single's
oscillator models (C30, C35) there. The shape byte is then the density, the pulse width byte the spread.

Measured on the reference (OsTIrus in REAPER; a plain patch, one oscillator, key 69; the lines around one harmonic):

- Density d to saws n, with x = d + 1: 1 + x / 32 up to x = 64, 3 + (x - 64) / 16 up to 96, 5 + (x - 96) / 8 up
  to 128 (nine saws). The part past a whole number is the newest saw's level: -6 dB at a half, -18 to -21 dB at
  an eighth.
- The saws a constant step apart: at spread 64, 10.2 cents with two saws, 6.4 with three, 5.1, 4.4, 4.1, 3.8, 3.6,
  3.5 with nine (2.543 + 7.657 / (n - 1)); between whole numbers of saws the step moves in a straight line.
- The spread byte s scales the step by e^(0.03616 (s - 64)): with nine saws 1.1 cents at 32, 3.5 at 64, 11.2 at 96,
  34.4 at 127.
- The level does not change with the density (-25.2 to -25.8 dB over all of them); a single saw is 0.6 dB above the
  classic saw.

Ours against it (the same cases through the S3 module): the same number of saws and fade levels at every density
tried; the step within 0.1 cent at spread 64 and within 0.3 cent up to spread 127; the level against the classic
saw +0.5 to +0.7 dB (the reference +0.6 to +0.8).

Open, own choices for now: where the group of saws sits around the pitch (the reference's centre moves by a cent
or two from note to note, not understood yet; ours is centred); the start phases (free); the 2-point polyBLEP,
which leaves lines about 19 dB down near 14 kHz that the reference does not have. Not done: sync and FM in
HyperSaw mode, the sub oscillator's HyperSaw role, the processor load of nine saws a voice.

## TI singles that were silent (2026-12-23)

Of a 128-single TI set, 38 made no sound here. Two causes, both a byte that means something else on the bigger model:

- Page B 99: the classic model's input ring modulator, which fades the patch out as it rises; the bigger model's own
  ring modulator's mix (27 singles had it up). The S3 page's loader sets it to 0 and says so; that ring modulator
  is not built.
- Filter 1's modes 4 and 6 (`SY_TI_F1`): on the classic reference mode 4 is silent in a voice and mode 6 a bypass, as
  this engine has them; on the bigger model modes 4 to 7 are analog 1 to 4 pole (11 singles). In the S3 variant they
  are the ladder's stages 1 to 4 (`sy_int.h` `SY_ANA`), the ladder's own values as for 5 and 7.

Against the reference (a saw at key 36 through filter 1 alone, cutoff 50 and 80, resonance 0; harmonics 8 to 128
against the fundamental): stage 1 within 5 dB of analog 1 pole and stage 3 within 6 dB of analog 3 pole, about what
the existing 5 and 7 show against analog 2 and 4 pole (within 7 dB). The fundamental's level against the plain low
pass was brought to the reference's for 4 and 6 (-5.9 dB and -0.9 dB). Not compared: the resonance, the envelope's
and the key follow's reach, the saturation. After both changes all 128 sound.

## The bigger model's reverb, beside the delay (2026-12-23, `SY_TI_RV`)

A TI single has a delay and a reverb at once (its second block: C1 mode, C2 send, C3 room, C4 time, C5 damping, C6
colour, C7 pre-delay, C8 clock, C9 feedback); the classic format has one slot for either. Measured on the reference
(a short note, the reverb fully wet): that reverb behaves as the classic one of modes 2-4 with the same values: the
time doubles about every 27 steps (0.72 s at 32, 1.7 s at 64, 4.0 s at 96) and holds at 127, the rooms differ little
in time, the colour is flat at 64, the pre-delay stops at the room's longest (0.17 s in the hall). So the S3 variant
runs this engine's reverb a second time, on a ring of its own, at the end of the part's chain (`engine/sy_fx.c`
`ti_reverb`), with those values; the S3 page's loader puts them into unused bytes of the patch (page B 28, 51-53,
62, 63, 122; listed at `ti_reverb`). The effects' rest waits for that ring too.

Ours against the reference, T60 in seconds (ambience / hall): time 32: 0.75 / 0.88 against 0.71 / 0.71; time 64:
1.68 / 1.66 against 1.51 / 1.74; time 96: 4.39 / 3.78 against 3.88 / 3.92. The wet level at full send within 0.3
dB. The damping at 127 is off: 0.36 s here, 0.98 s there. Not carried: the reverb's clock (35 of 128 singles set
it), the matrix on the reverb's values. One instance of the reverb's state: if the classic slot is a reverb too,
that one plays alone.

The same loader step puts the delay's mode right: the bigger model's list has no reverbs in it (Off, Simple, four
ratios, 17 patterns), so its modes 2 and up are the classic 5 and up; before, 32 of 128 singles got a reverb or
another pattern than they asked for.

Over the 128-single set (one note, one chord, the release; `ti-ref` tests set): the tail after the release was a
median 23 dB lower here than on the reference and more than 10 dB short in 86 singles; now 0.7 dB lower, short in 38.

## The bigger model's wavetable oscillator (2026-12-23, `SY_TI_WT`)

Oscillator models 2 (Wavetable; C30 for osc 1, C35 for osc 2) play from a table of single-cycle waves: the
oscillator's wave byte (A19, A24) is the table, 0 to 99, its shape byte (A17, A22) the index, and C44 / C64 the
Interpolation. Until now such a single played the classic oscillator with those bytes.

**No wave data is in this repository.** The engine has the oscillator and a loader (`engine/sy_ti_wt.inc`,
`sy_ti_wt_load`); tables come in at run time. The page takes `.wav` files of 2048-sample frames (Patches, "Wavetables")
and makes table 0, a sine, itself. A full-scale sine in a table plays at the level the reference's sine table has
against its classic saw.

Measured on the reference (renders `wt1` to `wt6`, the working folder's `tests/mk_wt*.py`, `an_wt*.py`):

- **The index.** A table has a small number of waves (2 to 16 in 92 of the 99; found by sweeping the index with the
  Interpolation at 127 and counting where the sound changes). They lie evenly over the index, the first at 0 and the
  last at 127: position = index x (waves - 1) / 127.
- **Interpolation 0** blends the two neighbours in a straight line. The blend adds the harmonics' levels, as waves
  with the same phases do (78 % of 309 readings within a tenth of that).
- **Interpolation 127** holds the nearer wave (a table of 8: index 63 the fourth, 64 the fifth); at 64 the blend
  happens over about a quarter of the way, around the middle. The engine takes the blend's zone as
  (1 - Interpolation / 127)^2: **an assumption** between those three readings.
- **The waves** end near their 130th harmonic.

The loader keeps each wave band-limited for every octave of pitch (ten levels, 4092 floats a wave); the oscillator
reads the two waves around the position by straight lines and glides the position over a block.

Against the reference, with tables made from its own renders (kept outside this repository):

| | |
|---|---|
| every table at index 64, Interpolation 0 (100 cases) | level within 1 dB in 99; the harmonics' rms difference 0.6 dB (median), under 1.5 dB in 96 |
| one table, index 60 to 65, Interpolation 0, 64, 127 (18 cases) | level within 0.2 dB, harmonics 0.6 to 0.7 dB rms |
| two tables, 17 index values each | harmonics within about 1 dB up to the 58th |

Known gaps:

- The reference dulls a wavetable as the note rises (against its lowest notes: about 3 dB down at 5 kHz at C2, and at
  12.5 kHz at C4). Not modelled: ours is brighter up there.
- Seven tables have many waves (30 and more) and do not follow the even spacing exactly. For those the tables used in
  the tests hold what the reference plays at each of the 128 index values with Interpolation 0, so they are right at
  0 and less exact above it.
- Model 3 (Wave PWM) still plays the classic oscillator. A wavetable oscillator 2 takes no sync and no FM from
  oscillator 1 yet, and a table's number cannot be modulated.
- Memory: about 33 kB a wave. The page's module has room for about a thousand waves at a time and loads a table when
  a patch that asks for it is sent; a board would keep them in its large memory.

Patch bytes the loader sets for it (unused by the classic model): B62 bit 5 / B63 bit 6 (osc 1 / 2 is a wavetable),
B23 / B24 (their Interpolation). B63's reverb feedback moved to bits 1 to 5 (in steps of 4) to make room.

## Levels and the ceiling (2026-12-23, `SY_TI_KNEE`, `SY_TI_DMIX`, `SY_TI_UNI`, `VC6_GAIN=0`)

Against the reference's own ceiling the sound set played 2.1 dB hotter here (median), and three-note chords sat at the
ceiling for more than 1 % of their samples in 42 of 128 patches (the reference: 7). One note of the plain patch was
level with the reference all along (0.1 dB), so the difference is in what patches add. Measured feature by feature
on the plain patch (renders `lv1` to `lv7`, the working folder's `tests/mk_lv*.py`, `an_lv1.py`):

**Already right** (within 0.3 dB of the reference): patch volume, oscillator volume, the two oscillators' balance,
sub oscillator, noise, the voice saturation types 1 to 6, filter resonance, routing, the amplifier's sustain, velocity
to volume, the EQ's three bands, distortion types 1 to 11, analog boost, the phaser, panning, the unison of 2 to 5
voices (each voice's level too), unison with the oscillators' initial phase set, and chords up to 5 notes.

**Changed:**

- **The output's ceiling.** The classic model clips hard at full scale. The bigger model bends from half of full
  scale and reaches it at one and a half: y = x - (|x| - 0.5)^2 / 2 between. Read from a loud sine with the patch
  volume rising: the peaks at 8 drives between 0.55 and 1.33 of full scale within 0.004 of that curve
  (`SY_TI_KNEE`, the engine's `OUT_CLIP`).
- **Distortion Mix (C72).** A straight blend of the distortion against its input; 84 of the set's 94 patches with a
  distortion have it below full, most of them near a quarter. Until now they played the full distortion. Levels
  after the change within 0.1 dB of the reference at mix 0, 16, 32, 64, 96 on four types (`SY_TI_DMIX`; the loader
  keeps 127 - mix in B59).
- **Six voices and more.** The classic model plays 0.55 dB louder with 6 or more voices on; the bigger one does not
  (chords of 6 to 10 plain notes: exactly the sum of the notes). Off here (`VC6_GAIN=0`): ours now the same up to
  10 notes.
- **Unison of 6, 7, 8 voices.** One note reads 0.4, 1.6 and 2.2 dB under the law the smaller counts follow (five
  renders each). Taken as a level (`SY_TI_UNI`). **Not a law:** on the reference some of those voices share a pitch
  and partly cancel, always the same way; two notes at once of 8 voices read only 0.4 dB under. Chords of such
  patches therefore come out up to 1.8 dB low here, and ours still varies from note to note where the reference
  does not.

The sound set after it:

| | before | after | reference |
|---|---|---|---|
| note level against the ceiling, ours - reference (median) | +2.1 dB | +1.7 dB | |
| patches that touch the ceiling | 89 | 70 | 52 |
| chord with more than 1 % of its samples at the ceiling | 42 | 21 | 7 |
| one note with more than 1 % at the ceiling | not read | 9 | 3 |

(The distortion's mix alone raised the count at the ceiling, to 101 patches and 45 chords: less of the distortion's own
clipping, more signal reaching the output. The bend took it down from there.)
| spectrum, octave bands (median rms difference) | 5.1 dB | 4.7 dB | |

**Still open** (what the remaining +1.7 dB points at; none of it is one cause):

- Distortion types 12 to 25 do nothing here (29 patches), nor its treble booster, high cut, quality and tone.
- Character types other than analog boost are not played (21 patches, +2.7 dB in a fit over the set), and the fit
  also puts patches with an analog filter mode (+2.2 dB) and with voice saturation (+1.9 dB) too hot: both are right
  on the plain patch, so it is in how they act together with drive or resonance. Not found yet.
- Unison with free-running oscillators (58 patches) adds by chance on both sides: single renders differ by several
  dB either way.
- The bigger model's reverb at send 64 with the plain patch's settings adds 3.2 dB during the note on the reference
  and nothing here.
- Twelve notes at once came out 0.5 dB low here.

## The bigger model's filter bank, and its ring modulator mix (2026-12-23, `SY_TI_FB`)

**The ring modulator mix (B99) does nothing on the reference**: a sine with it at 32, 64 and 127 comes out
unchanged, with the filter bank off and on. The loader already cleared it (the classic model's byte there mutes the
patch); nothing is missing for it.

**The filter bank** (C19 type, C20 mix, C21 frequency, C22 stereo phase, C25 resonance, C23 / C24 the shifter's
shapes) has eleven types; the sound set uses four, in 63 of 128 patches, and those four are played now
(`engine/sy_ti_fbank.inc`, after the phaser and before the EQ, part A only). Everything from the reference's output
(renders `fb1`: a sine and a saw through each; `fb2`: noise through the vowel and comb filters):

| type | what it is | against the reference |
|---|---|---|
| 1 ring modulator | the input times an oscillator, both side bands 3.0 dB under the input | lines and levels within 0.2 dB at 9 frequencies, 5 mixes, 4 stereo phases; the frequency at 127: 10538 Hz for 10627 |
| 2 frequency shifter | every frequency moved by the oscillator's; each side's Shape picks the upper band, both, or the lower | the shifted line within 1 Hz and 0.2 dB at 10 of 11 frequency values (at 127: 90 Hz under); shapes and mix as read |
| 3 vowel filter | two resonators side by side whose frequencies walk through the vowels with the frequency value | response within 0.9 dB rms (median of 32 cases: 17 frequencies, 5 resonances, mixes, stereo phases) |
| 4 comb filter | the input plus a delayed copy with feedback, the delay tuned to the frequency's note | response within 0.9 dB rms (median of 32 cases); at resonance 127 about 2 dB rms, the top end 6 dB low |

The laws read: the oscillator 12 kHz at the ends of the frequency value and three octaves lower every 16 steps
towards the middle (straight to 0 within 8 steps of it), negative below 64; the vowel's two frequencies at 17 values
with Q = 0.46 x e^(0.0293 x resonance); the comb's feedback 0.92 x resonance / 127 and its delay a period of the
note (C0 at 0 to C8 at 96) less 0.18 of a frame; the mix an equal-power blend, the comb's a straight one.

Not done: the comb's stereo phase (the two sides differ a little on the reference; the same here); types 5 to 11
(the cross-fade and vari-slope filters: none in the sound set) pass the sound unchanged; no modulation of its
parameters; part B has none.

The sound set after it: note level within 3 dB of the reference in 90 patches (85 before), beyond 6 dB in 10 (12);
the spectrum's median difference 4.6 dB (4.7), under 3 dB in 38 patches (32); the level against the ceiling +1.4 dB
(+1.7).

The loader's bytes (unused by the classic model): B29 bits 0-3 the type and bits 4-6 the shifter's right shape,
B37 mix, B38 frequency, B39 stereo phase, B40 resonance or the shifter's left shape.

## The bigger model's tape delay (2026-12-23, `SY_TI_TD`)

The bigger model's Delay Type (C10) has three tape types beside the classic delay: Tape Clocked, Tape Free, Tape
Doppler. 63 of the sound set's 128 patches have one switched on (57 Tape Clocked). Until now they played the classic
delay with the classic bytes, which for most of them means a delay time of 0: no echoes at all.

Now played (`engine/sy_ti_tape.inc`, in place of the classic delay: part A, after the EQ, before the bigger model's
reverb). Read from the reference with a short pluck, its echoes' spectra, and a held sine (renders `dl1`, `dl2`,
`dl3`):

- **One loop, two taps.** The loop is as long as the left side's time; the right side hears the same signal after
  its own time. Echoes come at left x 1, 2, 3 ... and at right + left x 0, 1, 2 ...
- **Tape Clocked:** the two times are the clocks (1/32, 1/16, 2/16 ... 5/16 of a bar) at the tempo. The ratio, the
  time byte and the classic delay's mode and clock do nothing.
- **Tape Free:** the time byte x 693.6 / 127 ms; the ratio shortens one side (2/4: left half; 4/2: right half).
- **Tape Doppler** is Tape Free while nothing moves; what it does when the time changes is not played.
- **Feedback:** value / 64 up to 64, then 1 + ((value - 64) / 64)^2. Above 64 the reference's loop grows and bends;
  here a soft limit of our own holds it (no patch of the set goes above 58).
- **Send:** the classic delay's law.
- **Frequency and Bandwidth:** a band pass in the loop, once a round; none at bandwidth 0. Its width and centre
  fitted to 29 cases.
- **Modulation:** a slow drift of the two sides against each other, about 0.6 ms, faster with the value; the rate
  byte does nothing.

Against the reference:

| | |
|---|---|
| echo times, the same 452 echoes (clocks, ratios, times, modes) | within 4 ms (after the 8 ms our note starts later in these renders) |
| echo levels, 452 echoes of 45 cases | ours 0.8 dB the louder in the median (-2.3 to +1.3); the classic delay has the same 0.5 dB |
| the loop's filter, 29 cases | 0.5 dB rms (median) over the echo's spectrum; bandwidth 96 and above 1 to 2 dB; frequency 0 with a bandwidth 2 dB high |
| pitch drift at modulation 64 and 127 | 3.3 and 31.5 cents at 0.49 and 4.93 Hz, as read; at 12 and 32 ours drifts less (under 0.2 cents for 0.4 and 1.0) |

**The tempo.** A clocked delay follows the tempo. The reference follows its host's (120 in these renders) whatever
the patch says; the emulator has no host and uses the patch's own tempo, as the engine does for everything clocked.
For the comparison the test sets every patch to 120.

The sound set after it (with the tempo set as above): tails more than 10 dB short in 20 patches (39 before); the
first note's envelope more than 4 dB off in 20 (27); note level within 3 dB in 92 (90), but beyond 6 dB in 14 (10);
the level against the ceiling +1.1 dB (+1.4); spectrum median 4.5 dB (4.6).

The loader's bytes: B62 bit 6 says tape, and the classic delay's mode (A112) and send (A113) are cleared; B20 the type
and the ratio, A116 the send, A114 the time or the two clocks, A118 the bandwidth; A115, A117, A119 stay.

## The bigger model's reverb: the loose ends (2026-12-23)

Measured again with held noise, cut after 2.5 s (renders `rv2`, `rv3`: the wet level while the noise lasts, the decay
after, octave by octave, and the onset; 57 cases over the four types, times, damping, colour, pre-delay, clock,
feedback modes and send), and `rv4` (a held saw at six notes).

Changed (`sy_fx.c ti_reverb`, the loader):

- **The top of the room.** At the same bytes the bigger model's reverb is duller than the classic room this engine
  plays: level up to 1 kHz, then 1.5, 3.3 and 2.0 dB under at 2, 4 and 8 kHz. A shelf on the wet signal now (one pole
  at 2.5 kHz, 2.8 dB).
- **Damping near its top** shortens the whole decay on the bigger model, which the classic room's does not (0.91,
  0.85, 0.87, 0.69 of the decay at 100, 110, 120, 127). The time is taken down with it.
- **The reverb's clock (C8)** is played: the pre-delay as a note value at the tempo, halved until it fits the room,
  as the classic room does with the delay clock (25 patches of the set). The loader keeps it in B122 (96 + clock;
  under 96 the pre-delay itself).

Against the reference after it:

| | rv2 (45 cases) | rv3 (12 cases, damping 64 to 127) |
|---|---|---|
| wet level | median -0.1 dB; within 1 dB in 39, beyond 2 dB in 1 | median +0.7 dB; within 1 dB in all |
| decay time, ours / reference | median 1.04; within 10 % in 40; beyond 25 % in 2 (ambience at time 116: 33 s for 24; damping 127: 1.7 s for 1.3) | median 1.05; within 10 % in 10 |
| onset (pre-delay, clock) | within 10 ms in 40 | within 10 ms in all |

Before: the wet level about 1 dB hot with the top 2 to 3 dB too bright, damping 127 at 2.4 s for 1.3 s, and no clock.

Still open:

- At high damping the reference's top holds at about 0.6 s; ours falls to 0.2 to 0.4 s there (the classic room's
  one-pole loss; its own notes say the same of the classic reference).
- With a pre-delay between about 30 and 150 ms, or a clock, the reference's wet is 3 to 10 dB down in the top octave
  (8 kHz and above). Not understood, not played.
- A new pre-delay glides to its place after a patch is loaded, so the first note after a change can come early or
  late by some tens of ms (the two onset misses above).
- **The "3 dB missing at send 64" of the levels' section is not a level error.** With a held saw the room adds to
  the dry sound by the note's own pattern of reinforcement: six notes x four settings read -0.4 to +5.0 dB on the
  reference and +0.0 to +5.4 here, 1.5 dB rms apart, mean +0.3. Turning the wet signal over made it worse (2.0 dB
  rms), so it stays as it is.

The sound set after it: tails more than 10 dB short in 15 patches (20); the level against the ceiling +0.9 dB (+1.1);
the rest within a patch or two of before.

## The grain and formant oscillators, and Wave PWM (2026-12-23, `SY_TI_WT`)

The bigger model's other oscillator models that play a table (C30 / C35): 3 Wave PWM, 4 Grain Simple, 5 Grain
Complex, 6 Formant Simple, 7 Formant Complex; 22 oscillators in 18 patches of the sound set. All are played now, by
the wavetable oscillator's code (`sy_voice.c wt_run`, `synth.c wt_setup`). Read from the reference with a table of
single harmonics and a rich one at four notes (render `fo1`):

- **Wave PWM:** 0.707 x (the wave - the wave moved by half a period x (1 - pulse width / 127)).
- **Grain Simple:** every period of the note one grain: the wave under a raised cosine, played 2^(Formant Shift / 12)
  times as fast, stretched about the grain's middle.
- **Formant Simple:** the same grain, but the wave runs at C4 x 2^(shift / 12) whatever the note, so its formants
  stand still while the note moves.
- **Grain Complex, Formant Complex:** two such grains, each two periods long, one starting every period, the wave
  running from each grain's start. At shift 0 Grain Complex is the wavetable oscillator itself.

**The waves' shapes.** A grain's spectrum depends on the phases of the wave's harmonics and on where the wave lies
under the window, which the wavetable oscillator's sound does not show. The tables used for the tests and for a
page made for one's own use are therefore rebuilt (the working folder's `tests/wt_pack3.py`): levels and phases of
every wave from the wavetable renders, and each wave's place under the window from the same sweep through Grain
Simple (`fo3`, `fo4`), found as the start whose windowed spectrum is the one read: 0.5 % of the energy left over
(median of 99 tables; a wrong start leaves 3 to 20 %). **A table loaded from one's own `.wav` files plays these
models with whatever phases the file has.**

Against the reference, the rich table (26 cases: the six models at four notes, Formant Shift down and up, the pulse
width): level within 1 dB in all; the lines within 30 dB of the strongest 0.9 dB rms apart (median), under 1.5 dB in
20, at most 2.7 dB. The wavetable oscillator itself is unchanged by the new tables (every table at index 64: level
within 1 dB in 93 of 100).

Not played: the complex models' Formant Spread and Local Detune (the loader has no byte left for them; every patch
of the set has both at 0, one has a Local Detune on a model that does not use it); sync and FM into such an
oscillator; modulation of the Formant Shift.

The sound set: of the 18 patches, the spectrum is closer in 12 and further in 4 (the largest gains 3 dB: "CX
Deimos" 6.2 to 3.2, "CX Hydra" 12.9 to 9.9; "CX Dream2" went from 1.1 to 3.3); over the whole set the spectrum is
more than 6 dB off in 37 patches (41 before).

The loader's bytes: B23 / B24 hold the model - 2 in bits 4-6 and the Interpolation / 8 in bits 0-3; for models 4 to
7 the Formant Shift is kept in the oscillator's pulse-width byte, which they do not use.

## The page's look (2026-12-23)

The S3 page has its own look, nearer the bigger model's panel than fm1-base's dark one: a silver panel between
wooden cheeks, dark knobs with a pale blue ring, dark heading bars, blue for what is lit or chosen. It is a style
sheet of ours (`fm1/web/emu/s3_theme.css`) that `make_s3_page.py --theme` puts after the page's own style; its first
line names the drawn panel's seven colours. fm1-base's page is not changed, and nothing of another product's panel
art, lettering or logo is used.

## The screen's look (2026-12-23, `UI_TI_LOOK`)

The S3 variant's screen is drawn light: a silver ground with dark writing, dark knobs with a pale blue ring, blue
for what is lit or chosen (part B green, the drums amber as before, each darkened to read on silver), the title
strip dark with pale writing. The screen's code was written light on dark with its greys where they are used, so
under the flag `ui.c` redefines `RGB()`: a grey (three values within 14 of each other) is turned over onto the
panel's scale, a colour is kept; `RGB0()` is a colour as written, used for what must not turn (the knobs, the title
strip, the piano roll's keys, writing on the accent) and for the four themes. The boot image is unchanged. Without
the flag nothing changes (the FM-1 builds). Looked at in the browser page on HOME, EDIT, ENV, LFO, GLO, SEQ, ARP
and FX; the other pages (the drum pages, the favorites, SAVE, the pickers) have not been looked at one by one.

## The distortion's types 12 to 17 and 25 (2026-12-23, `SY_TI_DS`)

The bigger model has distortion types past the classic eleven (B100 up to 25); 30 patches of the sound set use one,
and the engine passed them all by. Seven are played now (`sy_fx.c distortion`), read from the reference with a
sine through each at six intensities and a saw (render `ds1`; the working folder's `tests/fit_ds1.py`,
`cmp_ds1.py`). All seven are one shape: the signal times a drive, through the type's curve whose limit is a plain
oscillator's peak, times an output scale.

- 12 and 25: a soft clip (25 came out as 12 again, a shade more drive at intensity 0: not kept apart).
- 13: a sine fold that holds after one and a half turns; 14: the same of a triangle.
- 15, 16, 17: a sine, a triangle and a saw that go on folding.
- The drive: 0.52 at intensity 24, 2.05 at 48, 11.6 at 72, about 60 at 96, between them along its logarithm.
- The scale: a small signal comes out unchanged at 0 and 1.1 times at 24; the limit falls to a half from 96.

Against the reference (49 cases): the level within 1 dB in all; the harmonics within 30 dB of the strongest under
2 dB rms apart in 43. The other six are the folds at intensity 96 and 127, where the wave folds dozens of times and
the lines no longer line up (the level does).

The sound set (14 patches with these types): the level moved towards the reference by up to 2.5 dB ("CX Atmosp"
-4.3 to -1.8); the spectrum closer in 3, further in 5, none by more than 0.7 dB. Whole set: level within 3 dB in 91
(88 before), beyond 6 dB in 12 (14).

### Types 20, 21 and 24 (the same day)

These three change a plain signal's level over frequency already at intensity 0: a filter before the curve. Read
with a sine at seven notes (C0 to C6) and nine intensities (renders `ds2`, `ds3`; `tests/fit_ds3.py`), each is
played as a shelf (one zero, one pole, a gain) before the soft clip of type 12 and an output scale; the four
numbers per intensity are a table (`TI_OD`), between the measured intensities along a line. Where the wave is a
square the filter cannot be read: the fit of each intensity leans on the one below it.

Against the reference (189 cases, `tests/cmp_ds23.py`): the level 0.5 dB apart (median), within 1 dB in 146 and
within 2 dB in 178; the third harmonic 0.5 dB (median). **Type 20 is too loud at the bottom** (up to 5 dB at 33 Hz,
2 dB at 65 Hz, from intensity 32): the reference has a high pass after its clip as well, which is not played.

The sound set (11 patches with these types): the spectrum closer in 5 and further in 4 ("CX Acid" 18.3 to 5.9 dB,
"CX Comet" 9.7 to 8.0; "CX Freak" 6.5 to 8.4, "CX Droid" 4.6 to 6.2). Whole set: level within 3 dB in 94 (91),
spectrum more than 6 dB off in 36 (37).

**Not played: types 18, 19, 22 and 23** (4 patches of the set; none uses 18). What `ds1` to `ds3` show: 18 holds
samples (its level stays, the note's line falls and what is not on a harmonic rises with the note: a rate reducer
of its own law); 19 is a staircase, the same at every note, but its steps read off the sine did not give its lines
back (a first model was taken out again); 22 and 23 do not fit one shelf before the clip (23 is a band at intensity
0 and falls with the note at 127: filters on both sides).

The Distortion Mix (`SY_TI_DMIX`) blends these types as it does the classic ones.

## The Character types (2026-12-23, `SY_TI_CHR`)

The bigger model's Character has nine types (C26); the classic model has only the first, the boost (B97 intensity,
B98 tune), and the loader gave every type to it: a "Pad" at intensity 127 got 5 dB of bass it should not have. 22
patches of the sound set use a type other than the boost. Read from the reference with a saw through each type at
four intensities and four tunes (render `ch1`, the working folder's `tests/an_ch1.py`, `fit_ch1.py`):

- **1 to 6 (Vintage 1, 2, 3, Pad, Lead, Bass) are fixed responses**: the same at every intensity and tune. 3 is
  none at all. Played as three of the EQ's sections (a low shelf, a peak, a high shelf) and a gain, fitted to the
  saw's lines (`sy_fx.c ti_chr`, the table `TI_CHR`); in octave bands 0.2 dB from the reference (median), 2.5 dB at
  worst (the top band of 1 and 5).
- 0, the boost, is the classic one: within 0.1 dB in every band at the seven settings played.
- **7 (stereo widener) and 8 (speaker cabinet) are not played**: the loader turns the boost off for them, so that
  it is not heard in their place. 7 gives the two sides different responses (a notch on the left where the right
  has a peak, moved by the tune, several of them up the band; a delay and its sum and difference did not fit it);
  8 is a response that changes with both knobs.

The loader gives a type 1 to 6 as B98 = 120 + type with B97 = 0 (the boost off, its tune then unused); a boost
with the intensity 0 and a tune above 120 is given the tune 120.

The sound set: of the 13 patches with a type 1 to 6 the spectrum is closer in 10 and further in 3 ("CX Jupiter"
11.2 to 4.2 dB, "CX R.Busin" 13.6 to 8.5, "CX Estiva2" 24.9 to 18.9; "CX Bell 2" 9.4 to 15.0), and their level,
2 to 8 dB too high before, is within 3.5 dB in all but "CX R.Busin" (+8.2). Whole set: the spectrum 4.1 dB (median;
4.4 before), under 3 dB in 43 (40), over 6 dB in 32 (36); the level beyond 6 dB in 11 (12).

## Two bytes the loader read wrongly: the chorus type and the ring modulator (2026-12-23)

Found by taking the patches furthest in level apart on the reference, part by part (renders `lx1` to `lx3`: each
patch as it is, then without its distortion and EQ, without its effects, without unison, without saturation; the
working folder's `tests/mk_lx1.py`, `an_lx1.py`). Neither needed new engine code.

**The chorus type (A103).** The bigger model's chorus has types: 1 is the classic chorus; 0 is none, whatever the
mix says; 2 to 6 (vintage, hyper, air, vibrato, rotary) are other effects whose bytes mean other things. The
loader gave them all to the classic chorus, where a rotary's or hyper chorus's A109 of 0 (a balance) is a feedback
of -100 %: "CX T-sto" and "CX R.Busin" rang without end, 12 and 8 dB too loud. MEASURED (`cho1`: a saw through
each type with the settings of two patches of the set): 0 is silent to 0.0 dB; 2, 3 and 5 change the level by
at most 1.4 dB and leave the two sides alike; 4 makes the sides unlike (0.3) at the same level; 6 wobbles the level
by 1 to 2 dB. **The loader now turns the chorus off unless the type is 1**; types 2 to 6 are not played (23 patches
of the set have one with a mix above 0, 14 have type 0 with a mix above 0).

**The ring modulator's volume (A50).** The classic model has it at A38, the bigger model at A50: on the reference
A38 does nothing and A50 at 127 adds the ring modulator (`rm1`). The engine reads A38, so every patch's ring
modulator was silent: 73 of the 128 have it up. The loader now copies A50 to A38.

The sound set, both together (before: after the Character types): level within 3 dB in 103 (93), beyond 6 dB in 7
(11); the spectrum 4.0 dB (median; 4.1), under 3 dB in 48 (43), over 6 dB in 24 (32); the mean difference per
octave band, -2.4 dB at 1.4 kHz before, is within 1.3 dB in every band. "CX Signal" -10.5 to +0.2 dB in level and
15.1 to 3.4 dB in spectrum, "CX T-sto" +12.6 to -0.5 and 12.9 to 1.8, "CX Pirka" 12.4 to 4.6, "CX Horror" 11.0 to
4.7. Of the 54 patches the ring modulator moved, the spectrum is closer in 32 and further in 20.

Still beyond 6 dB in level: "CX Era PLK", "CX M.O.S" (both with HyperSaw oscillators: the reference loses most of
its level when the ring modulator, sub and noise are taken away, ours does not; a HyperSaw's ring modulator and sub
are not played as the reference has them), "CX Saturn", "CX Zebra", "CX Bass06", "CX Pulse" (too loud; the excess
goes when the unison is taken away or with the filter modes set to 0), "CX Bromanc" (the saturation).

## The HyperSaw's Sync and its sub (2026-12-23, `SY_TI_HS`)

Two things a HyperSaw does that the classic oscillators do not, found while taking "CX M.O.S" apart (`lx4`):

**Sync.** A HyperSaw with Sync on (A28) is not synced to anything: it plays above its note, an octave for every 32
of the sync frequency (A27; 127 counts as 128, four octaves). MEASURED (`hs3`: the lines at A27 = 0, 32, 64, 96,
127: 220, 440, 880, 1760, 3525 Hz, nothing left at the note). The filter envelope's amount on it (A30), from two
readings with the envelope held full (`hs4`: an amount of 32 takes a sync of 64 back to the note; no amount lifts
a sync of 0): ASSUMPTION the sync times (1 + (amount - 64) / 32 x envelope).

**The sub.** A HyperSaw has its own: under every saw a square an octave below it, and both oscillators as HyperSaws
have one each (`hs2`). The Sub Oscillator Volume adds it and takes the saws away only near the top. MEASURED
(`hs5`: six notes at each of five volumes, the lines' power averaged, because a HyperSaw's saws start anywhere and
one note's lines are a throw of the dice): the saws whole up to 64, 3 dB down at 96, gone at 127; the sub's first
line -15.7, -8.9, -3.4 dB at 32, 64, 96 re 127. Played as the subs' share 1.45 v^1.4 and the saws' 1 up to a half,
1 - (2 v - 1)^2 above. The classic sub is off when osc 1 is a HyperSaw. Before, the classic sub was played under a
HyperSaw (one square under osc 1 only, the saws never fading).

The sound set (27 patches moved): the spectrum closer in about 15 and further in about 11 ("CX Hydra" 9.6 to
2.7 dB, "CX S.Saw" 4.2 to 1.3; "CX Space" 4.7 to 9.0); level within 3 dB in 106 (103), beyond 6 dB in 6 (7); the
spectrum 3.8 dB (median; 4.0), under 3 dB in 51 (48).

Open: "CX Era PLK" is still 8 dB low and "CX M.O.S" 5 dB (the ring modulator between two HyperSaws with their
subs is the suspect); a HyperSaw's level from note to note differs by several dB in the reference and here, so single
notes of such patches compare loosely.

## Unison through the analog filter modes (2026-12-23, `SY_TI_UNI`)

"CX Saturn" and "CX Zebra" were 7 to 11 dB too loud, and the excess went with the unison or with the filter mode set
to the classic one. On the clean patch (`ua1` to `ua5`): unison with every voice starting at the same phase (B35
above 0, detune 0) is 12.6 dB above one voice through the classic filter modes, in the reference and here; through
an analog mode (A51 = 4 to 7) the reference's five voices (unison 4) are **not in step**: 7.2 to 10.9 dB from note
to note, 8.7 to 9.5 dB on average in each of the four modes, steady within a note; two voices (unison 1) stay in
step in all four. What the reference does there is not known. Played as each voice's starting phase thrown within
0.45 of a period, from three voices on (the width that gives a saw the measured average: 8.4 dB over eight notes
here, 9.0 in the reference; three and four voices are an ASSUMPTION). A spread of the cutoff from voice to voice,
tried first, does nothing with the filter open.

One voice through an analog mode is 1.2 dB quieter here than in the reference at an oscillator volume of 64 and up
to 2.5 dB louder at 127 (`ua3`): not changed.

The sound set: "CX Saturn" +10.7 to +3.9 dB. Such patches now differ from note to note, as in the reference, so one
note's level compares within a few dB at best ("CX Zebra" came out at +3.1 in one run and +7.4 in another). Whole
set: level within 3 dB in 108 (106), beyond 6 dB in 5 (6); the spectrum 3.6 dB (median; 3.8), under 3 dB in 49
(51), over 6 dB in 25 (24).

## More sound sets (2026-12-23)

Three more files of singles were put through the same comparison as the first set (the working folder's
`tests/mk_bank.py`, `ours_set.mjs`, `an_set.py`, each with `SETF` the file and `SETP` its prefix; a file of classic
one-block singles is taken as well). None of them had been heard while the engine was fitted. A page made for one's
own use can now carry several files, one per bank (`window.S3_PRELOAD` as a list; `s3_patches.js preload`).

| set | singles | level within 3 dB | beyond 6 dB | spectrum, median | under 3 dB | over 6 dB |
| --- | --- | --- | --- | --- | --- | --- |
| the first (bigger model) | 128 | 108 | 5 | 3.6 dB | 49 | 25 |
| C (classic singles) | 111 | 101 | 1 | 3.2 dB | 47 | 16 |
| D (bigger model) | 128 | 100 | 9 | 4.0 dB | 34 | 38 |
| E (bigger model) | 128 | 77 | 18 | 7.1 dB | 14 | 73 |

What E has that the others hardly do, each with its patches' median spectrum difference: the Formant Complex
oscillator (44 patches as osc 1, 41 as osc 2: 8.3 and 9.5 dB; its Formant Spread and Local Detune are not played),
filter bank types above 4 (27 patches: 10 dB), the distortion types 18, 22 and 23 (20 patches), the stereo widener
and the speaker cabinet (12 patches). D leans on wavetables (20 and 22 oscillators) and the vowel filter. In D the
output touches the ceiling in 112 patches here: not looked into.

## Table oscillators: the Formant Spread, no sub, the ring modulator of two (2026-12-23, `SY_TI_WT`)

From the set E, where 85 oscillators are Formant Complex and 52 of them have the Formant Spread at 127:

- **Formant Spread** (C37, C57; the complex models 5 and 7) is played: one grain's wave 2^(spread / 32) times as
  fast, the other's as slow, each read at its own level of the table; the faster one is dropped once its wave is
  above half the rate (at 127 the reference keeps the slower grain alone, 2.6 dB down). Against the reference
  (`fo1`): level within 1.2 dB at 32, 64 and 127; the lines 0.9 to 1.8 dB rms at 32 and 64, 3 to 7 dB at 127. The
  loader keeps it in A1 (osc 1) and A2 (osc 2), which the classic model does not use (A2 is the breath controller's
  number: such a controller would move it). **Local Detune** (C43, C63: 6 oscillators of E) is still not played.
- **No sub under a table oscillator.** MEASURED (`wx1`): with osc 1 a wavetable or a Formant Complex the Sub
  Oscillator Volume does nothing in the reference, 0.0 dB in every band at 64 and at 127; the engine added the
  classic sub (6 dB at 127). Now off whenever osc 1 plays a table (ASSUMPTION for the models between the two
  measured).
- **The ring modulator of two table oscillators** is 3 to 4 dB louder in the reference than here (`wx1`; with one
  of the two classic it matches within 0.3 dB): its gain times 1.5 when both play a table (within 1.4 dB now).

The sets after it (before): E the spectrum 6.3 dB (median; 7.1), over 6 dB in 70 (73), level within 3 dB in 78
(77); the first 3.5 dB (3.6), under 3 dB in 50 (49); D 3.9 dB (4.0), over 6 dB in 32 (38); C unchanged.
E is still far off: its filter bank types above 4 (27 patches) come next.

## The filter bank's filters, distortion 18, 22, 23, the stereo widener (2026-12-23)

**Filter bank types 5 to 11** (`SY_TI_FB`, `sy_ti_fbank.inc`). They are filters; 27 patches of the set E use 6, 7
or 8, nearly all as a high pass at a low frequency with some resonance, and were played without it. MEASURED
(`fb3`: a saw through each over the frequency, the resonance and the two shape bytes; `tests/fit_fb3.py`):

- 6, 7, 8 are one, two, three equal two-pole sections whose output goes from low pass through band pass to high
  pass with C23. The corner is 20.6 Hz x 2^(C21 / 12). The peak of the whole chain is 0.48 x 10^(0.0191 x
  resonance) whatever the number of sections (each section's Q its n-th root); the level falls by 2.1 dB at a
  resonance of 40 and 6.1 dB at 80. The mix only switches them on (31 is 127 to the dB); the stereo phase does
  nothing to a voice in the middle.
- Against the reference, types 6 to 8 with the resonance up to 80 (25 cases; five where the reference's own output
  breaks down at high frequencies left out): 0.5 dB rms (median), 4.4 dB at worst (the band pass in the middle:
  C23 is kept in seven steps).
- 5 (one pole) is played as 6: too steep below the corner. 9, 10, 11 (low, high, band pass of variable slope) are
  played with 1 + 2 x C23 / 127 sections times 1 - 0.67 x C24 / 127, a part of a section as a blend: the high
  pass within 2.5 dB, the low and band pass far off above the corner when the slope byte is high. A resonance of 127
  (the filter rings by itself in the reference) is not matched. No patch of the four sets uses 5 or 9.

**Distortion 18, 22, 23** (`SY_TI_DS`). 18 holds samples as the classic rate reducer does, at its own rate, read
from the images of a sine (`ds4`): 17.5, 10.5, 4.19, 1.66 kHz, 660, 262, 102, 43 Hz at the intensities 16, 32, ..,
112, 127; ours puts the images within 1 % of those. 22 and 23 are 20's kind with a filter after the clip as well
(read where the wave is a square: `tests/fit_ds5.py`): level 0.7 dB from the reference (median of 126 cases), within
2 dB in 101; 23's band at low intensities is played as a shelf (3 dB off there). **19 is still not played.**

**The stereo widener** (Character type 7, `SY_TI_CHR`). MEASURED from the two sides of one note (`ch1`,
`tests/an_wid.py`): left = x + A x, right = x - A x; A grows straight with the intensity and its pattern moves up an
octave for every 97 steps of the tune. A at full intensity is fitted as a sixth-order filter to its size and phase at
114 lines (0.026 rms of up to 1.8) and played as three two-pole sections side by side on the middle of the two
sides (ASSUMPTION: the middle; the measurement had the same signal on both). Against the reference at seven
settings: each side's level within 0.3 dB, the likeness of the two sides within 0.02, the octave bands within 0.3 dB
(0.9 where the tune falls between the eight steps it is kept in). **The speaker cabinet (8) is not played.**

**Classic singles.** A file of one-block singles holds anything in the bytes this variant reads the bigger model's
things from; the loader now clears them (and holds the boost's tune to 111). The set C, all classic singles, went
from 3.2 to 2.7 dB in spectrum (median), 45 to 63 patches under 3 dB: some of its patches had been playing a HyperSaw
or a filter bank they do not have.

**The bytes.** The Character type is now B98 = 112 with the type in B97 (1 to 6), or B98 = 113 to 120 for the
widener (its tune in eight steps, its intensity in B97); the boost keeps a tune up to 111. On an instrument this
means the boost's TUNE knob above 111 would switch to these: to be replaced by the patch's extension frame before
any firmware build.

The sets after this (before): the first 3.5 dB in spectrum (3.5), level within 3 dB in 107; C 2.7 dB (3.2), under
3 dB in 63 (47); D 3.9 dB (3.9), level within 3 dB in 105 (101); E 5.7 dB (6.3), over 6 dB in 58 (70), level within
3 dB in 82 (78).

## The vintage chorus, the speaker cabinet, distortion 19, and what the set E is missing (2026-12-23)

**Chorus.** The vintage chorus (A103 = 2) is given to the classic chorus by the loader. MEASURED (`cho2`, `cho3`):
standing still (rate and depth 0, as 8 of the 14 patches with it have it) it is a comb of 3.05 ms and a gain of
0.7 at Mix 2 = 127, whatever its Mix; nothing at Mix 2 = 0 or with the cross-over at 127. The classic chorus gives
that comb at a delay of 18 and a mix of 56 (the reference's classic chorus has 0.183 ms a step of its delay byte,
the engine's 0.172: 6 % short, not changed). ASSUMPTION: rate, depth and shape as the classic one's. Hyper, air,
vibrato and rotary are still off: with the settings the sets' patches have, hyper changes nothing measurable,
vibrato adds 1.4 dB, air makes the two sides unlike at the same level, rotary wobbles the level by 1 to 2.6 dB.

**The speaker cabinet** (Character type 8) from a table (`cb1`, `tests/fit_cb1.py`): per tune (five) the EQ's
three sections, per intensity (four) their gains, along a line between. Octave bands 1.7 dB rms from the reference
(median of the 20 grid points, 2.9 at worst). A rough picture: between the grid's tunes it takes the nearest.

**Distortion 19** is a quantiser to the nearest step, the step per intensity read from the odd harmonics of a sine
(`ds3`): level to 0.2 dB at 63 cases. Every type 1 to 25 is played now.

**What the set E is missing.** The reference played against itself over the set E (a second render) differs by
2.2 dB in spectrum (median; over 3 dB in 38 patches): its patches move by themselves, and that is the floor of this
comparison there. Of the 34 patches it repeats within 1.5 dB, the engine is 6.1 dB off (median). Taking three
of them apart (`lx6`, `lx7`) led to the modulation matrix: the bigger model has twelve sources past the classic
ones (the plug-in's names: Arp Input, the LFOs unipolar, 1 % and 10 % constants, AnaKey, **Envelope 3 and 4**)
and more destinations per slot in the second block (C90 to C107). **57 of the set E's 128 patches modulate from
Envelope 3 or 4, and 29 have destinations in the second block** (18 in D, none in the first set). The engine took
the new sources for its random source; the loader now gives the unipolar LFOs as the bipolar ones and switches the
others off. Playing them needs the second block inside the engine (two more envelopes a voice, nine more
destinations): the patch's 256 bytes have no room, so this goes with the patch format's extension, as do the
borrowed bytes above.

Checked and found right on the way: the phaser and the EQ as E's patches set them (within 0.5 dB in every band but
two), the output's knee under a hot EQ (level to 0.4 dB with one, three and six notes), the filter envelope's
amount on a low cutoff (the corner to the semitone).

The sets now: the first 3.4 dB in spectrum (median), 50 under 3 dB, level within 3 dB in 107; C 2.7 dB, 63, 105 of
111; D 3.8 dB, 36, 105; E 5.6 dB, 21, 80.

## Envelope 3 and 4, the matrix's further sources and destinations (2026-12-23, `SY_TI_X`)

The bigger model's single has a second block of 256 bytes. Until now the page's loader folded what the engine played
of it into unused bytes of the classic patch; the two extra envelopes and the matrix's extra destinations do not fit
there, so the engine now takes the first half of that block (page C) beside the patch:

    void sy_ti_page_c(sy_synth *s, const uint8_t *c128);   /* after sy_load_patch, which clears it */

It reads 28 bytes of it: C80-C84 and C85-C89 (Envelope 3 and 4: attack, decay, sustain, slope, release) and C90-C107
(slot 1's second and third destination with their amounts, slot 2's third, the second and third of slots 4, 5 and 6).
In the S3 variant's app they travel in a frame of their own after the single,
`F0 7D 49 58 02 bb pp <28 bytes> cs F7` (bb 7F the edit buffer, else the user bank with its slot pp), and are kept in
RAM beside every user slot (`fm1/app.c`, `fm1/web.c`). A firmware keeps them in the patch's extension instead.

The matrix's sources past the classic ones (the plug-in's names, `ti-ref/map/matrix_names.txt`): 29-31 the LFOs
unipolar, 32 and 33 a constant 1 % and 10 %, 38 and 39 Envelope 3 and 4; 28 (Arp Input) and 34-37 (AnaKey) give
nothing here. The loader no longer switches them off.

Measured (mm2, mm3, mm4: a saw at note 48 through filter 1 at cutoff 0, the source to the cutoff):

- Envelope 3 and 4 held, through every kind of destination (first, second, third; slots 1, 2, 4, 5, 6), amounts 101
  and 112: every octave band within 0.5 dB of the reference. Envelope 3 with a sustain of 64: the same. The two
  envelopes run by the filter envelope's laws (ASSUMPTION for the times; the levels are measured).
- The constant 10 %: within 1 dB at amounts 96 and 127. The constant 1 % moves nothing audible at a cutoff of 0 in
  either.
- A unipolar LFO (a square): it swings between nothing and the bipolar one's top (0 .. 0.5 where the bipolar one is
  -0.5 .. 0.5); the first guess of 0 .. 1 was 3.7 dB too open at the top.
- One odd case: slot 4's second destination alone read 2 to 4 dB lower than ours in mm2 and matched in mm3's other
  slots; left as it is.

The sets after it: E 5.2 dB in spectrum (5.6 before), 23 under 3 dB, level within 3 dB in 84 (80); D 3.8 dB, 37, 105;
the first 3.4 dB, 50, 106. The patches of E that the reference itself repeats within 1.5 dB stay at a median of
6.1 dB: what they miss is elsewhere.

## The chorus types Hyper, Air, Vibrato and Rotary (2026-12-23, `SY_TI_CH2`)

The four chorus types that were switched off. Measured as a black box (cho4-cho8): steady noise gives every tap's
gain and the two sides' relation; a low saw gives each harmonic's level and phase against time, left and right, which
is the effect's response against time. What was found, and what `sy_fx.c ti_cho2` plays:

- Which byte switches them: Hyper and Rotary listen to Mix 2 (A104), Air to the mix (A105), Vibrato to neither (it
  runs whenever its type is chosen). The loader puts that mix into A105 and keeps the type in A103.
- **Hyper**: the input plus one to three slow voices a side (Amount: 1 + 2 x / 127), each a delay swinging between
  0.017 and 0.175 ms per step of the depth (12 ms at most), the first over 8 s, the right side a quarter ahead; all
  at 1 / sqrt(1 + voices). On noise the reference keeps its level and its sides correlate by 0.51 / 0.35 / 0.26 with
  one, two, three voices; ours 0.55 / - / 0.30, the level 0.5 to 0.7 dB low (the top octave of a moving delay).
  A depth of 0 does nothing. The rate is not played: no set uses it, and its effect was not resolved.
- **Air**: one delay a side, the two moving against each other: no change in level, the sides apart. Its swing by
  the depth (1.1, 2.3, 8.2 ms at 16, 35, 64 over 10 s; from about 80 on it fills 11.4 ms and turns sooner: 4.45 s
  at 100, 1.64 s at 127). Ours: 1.45, 2.9, 8.35 ms; 4.1 s and 1.5 s.
- **Vibrato**: one delay for both sides. Rate 1.95, 3.91, 8.8, 15.3 Hz at 32, 64, 100, 126; swing 0.74 ms at rate
  32 / depth 64, 0.36 ms at 64 / 64, 1.6 ms at 100 / 127. Ours the same to 0.01 ms and 0.01 Hz.
- **Rotary**: approximate. The reference's is a cabinet of a dozen moving reflections; ours keeps its speed (0.65,
  1.95, 6.2 Hz at 0, 64, 127), the sides alike at a mic angle of 64 and a quarter turn apart at 0 and 127, the
  low-high balance as an equal-power pair, the top gone above 4.2 kHz, the standing comb of -0.3 at 1.72 ms on the
  top, an equal-power mix. On the saw the octave bands' levels are within 1 dB of the reference up to 2.5 kHz and
  2 dB above (balance 64; 2 dB at 32 and 96); the depth of its swing is 5 to 7 dB where the reference's is 6 to 12.
  On noise the level is within 1.1 dB at every setting tried.

In the first set: CX Atmosp 17.4 -> 9.5 dB, CX Freak 8.2 -> 6.4, CX Hypersa 8.0 -> 7.5, CX Nano 2.9 -> 2.4. Worse by
the measure: CX Guetta2 1.4 -> 1.8 (vibrato), CX Bell 2 3.7 -> 5.7 (air: the measure sums the two sides, which now
move against each other) and the two CX Zocalo 5.2 -> 11.6 and 10.4 -> 17.3 (rotary): the reference leaves a trace
above 11 kHz there, 42 dB under the middle, which ours does not have and which the measure counts as a band; below
it the bands are 1 to 6 dB apart. The set's totals do not move (3.4 dB, 50 under 3 dB).

## Next

1. The bank store kept across reloads of the page.
2. The engine work that needs the memory: the distortion's and character's missing types.
3. The platform layer: fm1-base's `include/plat.h` on ESP-IDF (audio over I2S, USB and Bluetooth LE MIDI, the screen,
   the panel, storage), once the board's pinout is published.
