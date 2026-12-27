<p align="center"><img src="docs/img/logo.png" alt="InfeKTIr-FM1" width="420"></p>

# InfeKTIr-FM1

**A Virus TI inspired synthesizer firmware for the M-VAVE FM-1.** Alpha version @VERSION@.
Based on [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1) by J0KERPACK.

It imports Virus TI single patches and plays them with an engine built for them: HyperSaw, wavetables, analog filters and
the TI's effects, as far as the FM-1's processor and memory allow. With it come two parts, an arpeggiator, a sequencer and
songs.

**Install it: https://vektior.github.io/InfeKTIr-FM1/** (Chrome, Edge or Brave, with the FM-1 on USB)

**Try it without an FM-1: https://vektior.github.io/InfeKTIr-FM1/#live** (this firmware, running in the browser)

**User guide (PDF): [InfeKTIr-FM1-User-Guide.pdf](InfeKTIr-FM1-User-Guide.pdf)**

<img src="docs/img/screen-home.png" alt="The home screen" width="240">

## What it does

**Sound**
- Oscillators: classic, **HyperSaw** (up to nine saws) and **wavetable**, with Wave PWM, Grain and Formant
- Two filters with analog modes, and a filter bank: ring modulator, frequency shifter, vowel, comb and more
- Four envelopes, three LFOs and a modulation matrix with six slots
- Unison, saturation, FM, sync, sub oscillator and noise

**Effects**
- Delay or tape delay, with a reverb beside it
- Distortion, character, chorus (also Hyper, Air, Vibrato and Rotary), phaser and EQ

**Playing**
- Two parts: one sound, two layered, split over the keys, or each on its own MIDI channel
- Arpeggiator with the TI's patterns, and one that takes its rhythm from the sequencer
- Sequencer: play the keys and every note is the next step, each with its own velocity, length and slide
- Songs: patterns after each other for both parts, with repeats, tempo, patches and volumes
- A home screen with the patch, its type, the levels of both parts and four knobs at hand

**Your patches**
- Import `.syx` and `.mid` files of Virus TI singles in the browser. Their TI settings and wavetables go along
- Move, rename, save and export patches on the site

## What is in it

| | |
|---|---|
| Patches | 4 banks of 128 |
| Voices | up to 14, or 16 with more latency; heavy patches get fewer |
| Wavetables | room for 375 frames, sent with the patches that use them |
| Sequencer | 64 patterns of up to 64 steps |
| Songs | 16, of up to 16 rows |
| Connections | MIDI over USB and TRS |
| To start with | eight demo sounds with melodies, if you want them |

## What is not in it

- Bluetooth
- Drums
- Vocoder and audio input
- Factory patches
- The TI effects on part B: the FM-1 has room for them on part A only
- For now: the arpeggiator settings of imported TI patches, the Formant models' Spread and Local Detune

A wavetable patch plays one table oscillator, with up to 16 frames a table. Some TI settings are only close; the site marks
those patches.

## Before you install: back up

InfeKTIr-FM1 stores patches and wavetable frames in its own layout. Installing it over another firmware
can lose the patches, user waves and projects that firmware saved, and going back does not bring them back. Save
them to files first.

## Eight demo sounds and an example wavetable set; no sound sets

This repository contains **no patches and no sound sets** of the Virus TI, and no part of its firmware. The demo sounds
and the phrases they play in the Live tab were made for this project (`firmware/cleaner/tools/web/make_demo.mjs`). It does hold an
example wavetable set, rebuilt from recordings of the instrument's tables, in `wavetables/`: the installer's
page fetches it when a patch needs a table (or by its button in the Wavetables tab), or loads a file you make from
your own instrument. Only the tables your patches use are sent: the FM-1 has room for 375 frames. Patches are imported from your own `.syx` / `.mid` files. Where to find banks to try: [`demo/`](demo/README.md).

## How it was made

By measuring a reference as a black box, as InfeKt-FM1 before it. Notes, controller values and parameter sweeps were played to
it and its audio output was analysed; the engine's numbers are fits of those measurements or own designs. No code or
memory of another instrument is part of this source; the example wavetables were rebuilt from audio recordings. The notes are in `firmware/cleaner/docs/`
(`s3-port.md`, `infektir-fm1-plan.md`) and `firmware/cleaner/PROVENANCE.md` (InfeKt-FM1's).

## Building

As InfeKt-FM1 (see [`README-SOURCE.md`](README-SOURCE.md) for the toolchain, the SDK and fm1-base, which is published
in `downloads/` as built), then:

    cd firmware/cleaner/fm1 && sh build_infektir.sh        # the FM-1 firmware (USB, two parts)
    cd firmware/cleaner/tools/web && python3 make_page.py OUT.html --fwsc ../../fm1/build/infektir-fm1-usb.fwsc \
        --lang en --brand infektir --demo ../../fm1/web/emu/live_demo.json      # the installer page
    cd firmware/cleaner/fm1 && sh build_live.sh live.html  # the Live tab's page (emcc, or pip install ziglang)

The package's identity is `FM-1_2005` followed by the version (1.0.28: `FM-1_2005010028`).
`fm1/build_s3.sh` builds the browser variant with the memory budget of an ESP32-S3 (the full wavetable oscillator and
the float reverb). `tools/publish/make_publish.sh` puts this repository's files together.

## Licence and credits

GPL-3.0-only, as InfeKt-FM1 (`LICENSE`, with the additional permission in `LICENSE-ADDITIONAL-PERMISSION.md`); files
that say otherwise keep their own licence (`README-SOURCE.md`). The platform files are fm1-base and felucca-bsp
(MPL-2.0): see `downloads/SOURCE.txt` and `downloads/CREDITS.txt`.

InfeKTIr-FM1 builds on InfeKt-FM1, Copyright (C) 2026 J0KERPACK: the original engine, FM-1 app and installer come from
that project. Support the original: https://ko-fi.com/j0kerpack

This is an independent hobby project. It is not affiliated with or endorsed by Access Music, Kemper or M-VAVE; product
names are their owners' trademarks and are used only to say what the firmware is compatible with.
