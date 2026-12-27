# The TI's settings on the panel (1.0.20, `UI_TIP`)

Asked for and laid out with the owner (2026-12-27): FX's two pages as the TI panel's two rows of effects (its manual: delay, reverb, EQ;
distortion, analog boost, chorus, phaser), Envelopes 3 and 4 after the amp's and the filter's, the oscillators' models first on OSCS.

| Button | Tabs |
| --- | --- |
| FX | DELAY (DELAY +, DELAY MOD while it is on; CLASSIC REV for a classic patch's reverb mode), TAPE DELAY, REVERB, REVERB +, EQ, LEVEL |
| FX again | DISTORTION, CHARACTER, CHORUS, PHASER, FILTER BANK |
| ENV | AMP ENV, FILT ENV, ENV 3, ENV 4, SLOPES |
| SEL, SEL again | the filters; OSC MODEL, then the oscillators as before |

FX pressed again went to the next tab before; ENV and LFO still do. EDIT has the rest (tape ratio, right clock, bandwidth, frequency,
modulation; chorus type; filter bank phase and poles). The matrix's source list has Envelopes 3 and 4.

- The rows are `T_ROW` (ui.c), past the USER blocks' (`ROW_TI`): not among HOME's quick-access blocks, not in PLAY mode's list, no
  MIDI CC of their own. A knob with `x` 1 is a TI setting: `TV_*`, read by `tv_get`, written by `tv_put` (app.c) in the bytes the page's
  tiMap puts it (packed bits, page C, one byte by another's value). Their values stand in `shadow` past the patch (`SH_TIV`, `tv_sync`).
- One undo step a turn. A setting that does nothing now is dim ("--", `tv_idle`). The effects are part A's (`p_ofa`).
- First switched on: the reverb send 40, time 64, damping 40, colour 0, room LARGE; the tape delay takes the classic delay's send, or 48; the
  filter bank mix 100, frequency 0, resonance 40; an envelope never set gets a flat slope.
- The tape delay and the classic delay share their memory: one on turns the other off.
- A table oscillator (TABLE) is not chosen here: its frames come from the site. Its knobs read INDEX and SHIFT, a HyperSaw's DENS and SPRD.
- `INPUT` does nothing on the FM-1 (no audio reaches the engine); left as it was.
- The page's parameter list (tools/web/make_params.py) leaves these parts of ui.c out: the page has no editor.
