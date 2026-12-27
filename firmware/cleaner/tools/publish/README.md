<p align="center"><img src="docs/img/logo.png" alt="InfeKTIr-FM1" width="420"></p>

# InfeKTIr-FM1

*A Virus TI inspired fork of [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1), the virtual analog synthesizer
firmware for the M-VAVE FM-1 by J0KERPACK.* Version @VERSION@, an early build tested on one device: errors are possible.

InfeKt-FM1 plays classic single patches (256 bytes). InfeKTIr-FM1 goes on from there: it converts the complete TI's
512-byte singles and plays as much of what they use as the FM-1's processor and memory allow.

**Installer: https://vektior.github.io/InfeKTIr-FM1/** (open it in Chrome or Edge with the FM-1 on USB)

**User guide (PDF): [InfeKTIr-FM1-User-Guide.pdf](InfeKTIr-FM1-User-Guide.pdf)**

**Try it without an FM-1: https://vektior.github.io/InfeKTIr-FM1/#live** (this firmware, running in the browser)

<img src="docs/img/screen-home.png" alt="The home screen" width="240">

## What it adds to InfeKt-FM1

- **TI single import** in the installer page: `.syx` / `.mid` files of TI singles are converted, their TI settings
  are sent with them and stored with each patch.
- True **HyperSaw** oscillators.
- Additional TI **Wavetable oscillator** (a lite version: one table oscillator per patch, up to 16 frames per table with 127 harmonics each; tables are
  loaded from a file, see below), with its **Wave PWM, Grain and Formant** models.
- **Analog filter modes** (1-pole and 3-pole), the **filter bank** (ring modulator, frequency shifter, vowel filter,
  comb filter, further filter types).
- **Envelope 3 and 4**, the second block's modulation slots and sources.
- **Distortion types**, the distortion mix, **Character** (widener, cabinet types), unison from the second block.
- **Chorus types** Hyper, Air, Vibrato and Rotary.
- **Reverb beside the delay**, and the **tape delay** (clocked, free and Doppler).
- In the installer's patch list: tags for the TI features each patch uses.
- **The TI settings on the FM-1 itself**: FX for delay, tape delay, reverb and EQ; FX again for distortion, character, chorus, phaser
  and filter bank; envelopes 3 and 4 under ENV; the oscillator models (classic, HyperSaw) under SEL.
- Its own look: logo, colours, boot screen and site.
- A **Live** tab on the site: the firmware itself in the browser, with eight demo sounds and your own `.syx` / `.mid` files.
- **Eight demo sounds**, put on an FM-1 without patches after installing (or your own file, or nothing: your choice).
- **Their melodies for the sequencer**: one pattern per sound, and the whole Trance Lead track as song 1. Written only on an
  FM-1 that has no patterns yet. Choose the sound, press PLAY.
- **A simpler sequencer**: play the keys and every note is the next step. Per step: note or chord, velocity, length, slide.
  Per pattern: hold, speed, swing, up to 64 steps. 64 patterns, and every patch remembers its own.
- **Songs**: up to 16 rows of patterns for part A and part B, with repeats, tempo, patches and volumes; 16 songs.
- **Arpeggiator**: patterns 62 and 63 of the TI, and a USER pattern that takes its rhythm from the sequencer.

## What is different from InfeKt-FM1, and what is missing

- USB build only: no Bluetooth MIDI.
- Four patch banks (A to D) instead of six; the rest of the flash holds wavetable frames.
- No drum sequencer, no drum kit and no pattern launcher: the sequencer and the songs above take their place.
- No factory banks: eight demo sounds instead, and only if you want them. No factory wavetables.
- No Shimmer effect (its memory is the reverb's and the delay's now).
- The TI effects run on part A only due to hardware constraints.
- The Formant models take their wave for the newest note: in a chord the older notes' formants are a little off.
- Pending: the complex models' Formant Spread and Local Detune, and the TI's voice limit on heavy patches, a TI patch's
  own arpeggiator settings.
- Heavy patches (unison + HyperSaw + analog filter) can use most of the processor.

## Before you install: back up

InfeKTIr-FM1 stores patches and wavetable frames in its own layout. Installing it over InfeKt-FM1 or another firmware
can lose the patches, user waves and projects that firmware saved, and going back does not bring them back. Save
them to files first.

## Eight demo sounds and an example wavetable set; no sound sets

This repository contains **no patches and no sound sets** of the Virus TI, and no part of its firmware. The demo sounds
and the phrases they play in the Live tab were made for this project (`firmware/cleaner/tools/web/make_demo.mjs`). It does hold an
example wavetable set, rebuilt from recordings of the instrument's tables, in `wavetables/`: the installer's
page fetches it when a patch needs a table (or by its button in the Wavetables tab), or loads a file you make from
your own instrument. Only the tables your patches use are sent: the FM-1 has room for 375 frames. Patches are imported from your own `.syx` / `.mid` files. Where to find banks to try: [`demo/`](demo/README.md).

## How it was made

As the original: by measuring a reference as a black box. Notes, controller values and parameter sweeps were played to
it and its audio output was analysed; the engine's numbers are fits of those measurements or own designs. No code,
table or memory of another instrument is part of this source. The notes are in `firmware/cleaner/docs/`
(`s3-port.md`, `infektir-fm1-plan.md`) and `firmware/cleaner/PROVENANCE.md` (the original's).

## Building

As InfeKt-FM1 (see [`README-SOURCE.md`](README-SOURCE.md) for the toolchain, the SDK and fm1-base, which is published
in `downloads/` as built), then:

    cd firmware/cleaner/fm1 && sh build_infektir.sh        # the FM-1 firmware (USB, two parts)
    cd firmware/cleaner/tools/web && python3 make_page.py OUT.html --fwsc ../../fm1/build/infektir-fm1-usb.fwsc \
        --lang en --brand infektir --demo ../../fm1/web/emu/live_demo.json      # the installer page
    cd firmware/cleaner/fm1 && sh build_live.sh live.html  # the Live tab's page (emcc, or pip install ziglang)

The package's identity is `FM-1_2005` followed by the version (1.0.27: `FM-1_2005010027`).
`fm1/build_s3.sh` builds the browser variant with the memory budget of an ESP32-S3 (the full wavetable oscillator and
the float reverb). `tools/publish/make_publish.sh` puts this repository's files together.

## Licence and credits

GPL-3.0-only, as InfeKt-FM1 (`LICENSE`, with the additional permission in `LICENSE-ADDITIONAL-PERMISSION.md`); files
that say otherwise keep their own licence (`README-SOURCE.md`). The platform files are fm1-base and felucca-bsp
(MPL-2.0): see `downloads/SOURCE.txt` and `downloads/CREDITS.txt`.

InfeKt-FM1 is Copyright (C) 2026 J0KERPACK; all credit for the engine, the FM-1 app and the installer goes there. If
you like this, support the original: https://ko-fi.com/j0kerpack

This is an independent hobby project. It is not affiliated with or endorsed by Access Music, Kemper or M-VAVE; product
names are their owners' trademarks and are used only to say what the firmware is compatible with.
