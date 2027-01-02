/* SPDX-License-Identifier: GPL-3.0-only */
/* The part's effects, once per part (effects.md, addendum-1.md): distortion -> chorus -> delay
 * or reverb -> phaser -> EQ -> boost. Each runs only while its mix or send is above 0. All linear but the
 * distortion. */
#include "sy_int.h"
#ifdef SY_FX_RAM
#define SY_FXR __attribute__((section(".ram_text")))   /* (the effects' code in RAM, a firmware's choice: on the FM-1 a
                                         * cold line of the flash costs ~500 cycles; the calls into the flash go through
                                         * SY_FAR) */
#else
#define SY_FXR
#endif
/* the per-block helpers out of line: inlined into sy_fx_render (one function, the target's 16 registers) each costs
 * 30-200 bytes of spill code; a call once per block is nothing */
#define SY_FXCOLD SY_FXR static __attribute__((noinline))

#define DL_SCALE 8192.f                 /* int16 delay storage: +-4 full scale */
/* The loop's rounding below DL_DEADBAND steps (2^-7 full scale, -42 dBFS) is toward zero. Rounded to the nearest, a
 * loop whose gain g is below 1 holds any value of k <= 0.5 / (1 - g) steps for good (round(g k) = k: a dead band;
 * A013, feedback 80, g -0.625: +-1 step, -76 dBFS on the output for ~30 s after the tail, the effects never at rest
 * meanwhile; g 127/128: up to 64 steps). Toward zero |q(g k)| < k: the tail decays to exact zeros at the loop's own
 * rate and the chain rests (SY_FX_REST) ~1.5 s later (the loop rewritten once). The change is below a step (-78 dBFS
 * full scale) and only where the loop is quiet; above it the rounding is the nearest, as before */
#define DL_DEADBAND 64.f
#define DL_ISCALE (1.f / 8192.f)
#define DL_MASK (SY_DELAY_FRAMES - 1)
/* the chorus's and the delay's write positions (ch_w, dl_w): their reads take the position in float ((float)w - d,
 * rd_frac, rd16), so a position that only grows loses the fraction as it grows: 1/128 of a frame after 1.4 s, none at
 * 2^23 frames (3 minutes of the effect running), every other frame read twice or skipped at 2^24 (6 minutes; the
 * chorus's and the delay's read noise -88 / -76 dB at the start, -25 / -21 dB after 6 minutes, -19 dB after 18 with a
 * 1 kHz sine: a tinny, metallic sound until a restart). Kept within one binade, [FX_POS_LO, 2 FX_POS_LO): FX_POS_LO
 * taken off when a block would reach 2 FX_POS_LO (a multiple of every buffer's length: the same indices); up to there
 * the same values as before, after it the resolution of 2.8-5.6 s (1/64 of a frame) for good */
#define FX_POS_LO 0x20000u
#define FX_POS_TOP (2u * FX_POS_LO - SY_BLOCK)
#define FX_POS(w) ((w) > FX_POS_TOP ? FX_POS_LO | ((w) & (FX_POS_LO - 1u)) : (w))
typedef char fx_pos_fits[SY_DELAY_FRAMES <= FX_POS_LO && 2048 <= FX_POS_LO ? 1 : -1];
#define ROUTE_G (-0.86f)                /* the part's route: -0.86, always (chorus.json: mix 0 dry -0.86); applied by
                                         * the last pass over the block before the phaser (the delay's own loop, else
                                         * sy_fx_render's) */

/* ---- the matrix on the effects (destinations 62-71 and their duplicates, the LFOs' own destinations). MEASURED
 *: the offsets of the voice started last (fxm, synth.c voice_block) add to the effect's
 * parameter in its steps (the law of every destination: source x (amount - 64) x 2), once per block, the sum
 * limited to 0..128 (128: one step past the top, which the sum reaches and a patch cannot); the same with a patch at
 * 0 (the chorus or the send then comes on). FXV: the value the effects read this block (fx_vals: the patch's
 * smoothed value pv plus fxm; without offsets pv to the bit). MEASURED: the reference spreads the change linearly over
 * the block, for a controller's change as for the matrix's. 0.91: the chorus and the delay do so too (chorus_rmp,
 * delay_rmp: their loops' times, depths, gains, feedback and LFO step from the last block's values, fxp, to this
 * block's, sample by sample; a step in a delay time was a jump in the waveform, a click, every block an LFO moved it).
 * A block in which none of theirs moved runs the loops as before (the same bits). the other users of FXV
 * (the send's dry part in mode 0 and part B's, the reverb, the colour filters' coefficients) step per block */
#define FXV(s, b) ((s)->fxv[(b) - 105])
/* the delay's shape (A 118; 6+: the triangle, measured) with the matrix's offset (destination 109, MEASURED: the
 * reference's modulated render is the twin's; ASSUMPTION: rounded to the nearest shape, a smoothed change too) */
#define DL_SHAPE(s) ((int)(FXV(s, 118) + 0.5f) > 5 ? 1 : (int)(FXV(s, 118) + 0.5f))   /* (FXV: pv to the bit
                                         * without an offset) */
#define FX_CH_ON(s) SY_FAR(fx_on)(s, 105)   /* the chorus runs */
#define FX_SEND_ON(s) SY_FAR(fx_on)(s, 113)   /* the send is open (or the drums send, synth.h dr_w: the
                                         * space runs as for B's send; mode 0 takes A's dry as before) */
static __attribute__((noinline)) int fx_on(const sy_synth *s, int b)   /* the patch's byte b or its offset above 0 */
{
    return s->patch[b] > 0 || s->fxm[b - 105] > 0.f || (b == 113 && s->dr_w > 0.f);
}
/* the reverb's pre-delay under the delay clock (B 20), MEASURED (the first arrival of an impulse, modes 2-4, every
 * room, 73-160 BPM, clock values 3-127): a clock value 1-19 (20-127 as 19) sets the pre-delay to its note value of the
 * tempo (the patch's or a MIDI clock's), A 114 then does nothing; halved until it fits the room's longest pre-delay
 * (the word's cap, sy_cln_rv.c). In modes 3 and 4 the feedback (A 115) repeats the input at that time: a clocked echo
 * with a reverb on it. The word as the reverb's time word (A 114 << 16: 256 frames a step): frames x 256; 0 none */
uint32_t hyb_rv_clk;
/* the pre-delay's clock: the delay clock B 20; with the bigger model's reverb on (SY_TI_RV: B 62 bits 1-2, the classic
 * mode not a reverb) that reverb's own (C8, kept by the loader in B 122 as 96 + clock; under 96 B 122 is its pre-delay) */
#ifdef SY_TI_RV
#define TI_RV_ON(s) ((((s)->patch[PB + 62] >> 1) & 3) && !((s)->patch[112] >= 2 && (s)->patch[112] <= 4))
#define TI_RV_CLK(s) (TI_RV_ON(s) ? ((s)->patch[PB + 122] >= 96 ? (s)->patch[PB + 122] - 96 : 0) : (s)->patch[PB + 20])
#else
#define TI_RV_CLK(s) ((s)->patch[PB + 20])
#endif
/* (the delay clock's note values in beats, B 20 = 0..19: delay(), dl_par, the reverb's hyb_rv_clk) */
static const float DL_BEATS[20] = {0, 0.0625f, 0.125f, 0.25f, 0.5f, 1, 2, 0.1875f, 0.375f, 0.75f, 1.5f,
    0.16667f, 0.33333f, 0.66667f, 1.33333f, 2.66667f, 3, 4, 8, 16};
/* the page B effect bytes the matrix moves (MEASURED: destinations 93-95, 102-107, 117-119 are the
 * static byte + the offset, the twin to the bit), their offsets and values at fxm / fxv [15 + j]: the boost's
 * intensity and tune, the distortion's intensity, the phaser's mix, rate, depth, frequency, feedback, spread, the
 * EQ's mid gain, frequency, Q */
const uint8_t SY_FXB[SY_FXN - 15] = {PB + 97, PB + 98, PB + 101, PB + 85, PB + 86, PB + 87, PB + 88, PB + 89, PB + 90,
                                      PB + 92, PB + 93, PB + 94, PB + 38, PB + 40, PB + 39};   /* (1.0.29: the filter bank's frequency, resonance, shape) */
enum { FB_BINT = 15, FB_BTUNE, FB_DIST, FB_PH };   /* (fxv's places; the phaser's six from FB_PH, the EQ's three after) */
#define FB_EQ (FB_PH + 6)
#define FB_BANK (FB_EQ + 3)             /* (the filter bank's three) */
int sy_fx_slot(int b)                   /* (flash: synth.c fx_tail) byte b's place in fxm + 1, 0 if none */
{
    int j;
    if (b >= 105 && b <= 119) return b - 104;
    for (j = 0; j < SY_FXN - 15; j++) if (SY_FXB[j] == b) return 16 + j;
    return 0;
}
SY_BLKR static __attribute__((noinline)) void fx_vals(sy_synth *s)   /* (once a block: the flash, or RAM, SY_BLK_RAM) */
{
    int k, rm = 0;
    NO_UNROLL for (k = 15; k < SY_FXN; k++)   /* (page B's: pv + the offset, 0..127, a step per block) */
        s->fxv[k] = sy_clampf(s->pv[SY_FXB[k - 15]] + s->fxm[k], 0.f, 127.f);
    NO_UNROLL for (k = 0; k < 15; k++) {
        float x = s->pv[105 + k] + s->fxm[k], p;
        x = x < 0.f ? 0.f : x > 128.f ? 128.f : x;
        p = s->fx_snap ? x : s->fxv[k]; /* (the last block's value: the ramp's start) */
        s->fxp[k] = p;
        if (p != x) rm |= k < 5 ? 1 : k >= 8 && k <= 12 ? 2 : 0;   /* (chorus 105-109; send, delay 113-117) */
        s->fxv[k] = x;
    }
    s->fx_rmp = (uint8_t)rm;
    s->fx_snap = 0;
#if XCLK_DL_GLIDE
    {   /* (XCLK_DL_GLIDE, 1.19.58 the default; docs/extclock-tempo.md; an own improvement, not a measured law of the
         * reference) the delay's tempo: without a clock, before the clock's first window is full, or more than
         * XCLK_DB off, the plain rule of 1.19.10 below; inside XCLK_DB it glides to the clock's at most
         * XCLK_DG of itself a block (0.07 %/s: a 0.75 s delay's pitch off by < 1 cent while it moves), so a first
         * window read 0.4 % off (or the unit's own tempo kept from before the clock) no longer stays for good; the
         * reverb's pre-delay keeps the plain rule (rv_bpm: a new pre-delay recomputes the room) */
        static float rv_bpm;
        if (!s->xclk_on || s->dl_bpm < 1.f || (s->xclk_pw > 0.f && sy_absf(s->bpm_now - s->dl_bpm) > XCLK_DB * s->dl_bpm))
            s->dl_bpm = s->bpm_now;
        else if (s->xclk_pw > 0.f)
            s->dl_bpm += XCLK_DG * (s->bpm_now - s->dl_bpm);
#ifdef HYB_MULTI
        if (!s->pidx)
#endif
        {
            const int c = TI_RV_CLK(s);
            if (!s->xclk_on || rv_bpm < 1.f || (s->xclk_pw > 0.f && sy_absf(s->bpm_now - rv_bpm) > XCLK_DB * rv_bpm))
                rv_bpm = s->bpm_now;
            hyb_rv_clk = c ? (uint32_t)(DL_BEATS[c > 19 ? 19 : c] * (60.f * REF_FS * 256.f) / rv_bpm) : 0u;
        }
    }
#else
    if (!s->xclk_on || s->dl_bpm < 1.f || (s->xclk_pw > 0.f && sy_absf(s->bpm_now - s->dl_bpm) > XCLK_DB * s->dl_bpm))
        s->dl_bpm = s->bpm_now;         /* (1.19.10: the delay's tempo; under a MIDI clock held until the first window
                                         * is full, then moved only by more than XCLK_DB: no crackle at each tick) */
    {   /* (bpm_now: set before the effects run; the fraction of a word, 1/256 of a frame, dropped) */
        const int c = TI_RV_CLK(s);
#ifdef HYB_MULTI
        if (!s->pidx)                   /* (part A's: the only space) */
#endif
        hyb_rv_clk = c ? (uint32_t)(DL_BEATS[c > 19 ? 19 : c] * (60.f * REF_FS * 256.f) / s->dl_bpm) : 0u;
    }
#endif
}
/* the reverb's bytes (it reads the patch: no smoothing) with the offsets, in whole steps 0..127 (ASSUMPTION: its
 * control words take the byte; q[112..119] written) */
static __attribute__((noinline)) const uint8_t *fx_bytes(const sy_synth *s, uint8_t *q)   /* (flash) */
{
    int k;
    if (!s->fx_mod) return s->patch;
    NO_UNROLL for (k = 112; k < 120; k++) {
        const int x = (int)s->patch[k] + (k > 112 ? sy_floori(s->fxm[k - 105] + 0.5f) : 0);
        q[k] = (uint8_t)(x < 0 ? 0 : x > 127 ? 127 : x);
    }
    return q;
}

SY_COLD void sy_fx_reset(sy_synth *s)
{
    int c, i;
    for (c = 0; c < 2; c++) {
        for (i = 0; i < SY_CH_N; i++) s->ch_buf[c][i] = 0.f;
#ifdef HYB_MULTI
        if (!c && !s->pidx) for (i = 0; i < SY_DELAY_FRAMES; i++) s->dl_buf[i] = 0;   /* (part A's: the space) */
#else
        if (!c) for (i = 0; i < SY_DELAY_FRAMES; i++) s->dl_buf[i] = 0;
#endif
        for (i = 0; i < 12; i++) s->ph_ap[c][i] = 0.f;
        for (i = 0; i < 4; i++) s->eq_z[c][i][0] = s->eq_z[c][i][1] = 0.f;
        s->dl_lp[c] = s->dl_hp[c] = s->ch_fb[c] = s->ph_fb[c] = 0.f;
    }
    for (i = 0; i < 16; i++) s->rv_state[i] = 0.f;
    s->fx_snap = 1;
    for (i = 0; i < 10; i++) s->eq_key[i] = 255;
}

/* sy_cos2pi(t) for 0 <= t <= 1 (a modulator's phase): sy_sin2pi's operations, its floor of t + 0.75 (0 or 1 in this
 * range) by a compare instead of the int round trip; bit-identical */
SY_FXR static inline __attribute__((always_inline)) float cos2pi_u(float t)
{
    float x, x2;
    t += 0.25f;
    if (t + 0.5f >= 1.f) t -= 1.f;      /* (t - 0 is t: t >= 0.25 here) */
    if (t > 0.25f) t = 0.5f - t;
    else if (t < -0.25f) t = -0.5f - t;
    x = t * SY_2PI;
    x2 = x * x;
    return x * (1.f + x2 * (-0.166666667f + x2 * (0.00833333333f + x2 * (-0.000198412698f
        + x2 * (2.75573192e-6f - x2 * 2.50521084e-8f)))));
}

#ifdef HYB_FAST_FX
/* INAUDIBLE (off by default): the chorus's and the delay's sine modulator for the block in a pass of its own, by a
 * coupled-form oscillator instead of the polynomial per frame (rc -= e rs; rs += e rc: rc is cos(t + n d) after n
 * steps when rs starts at sin(t + d / 2), e = 2 sin(pi d)), re-seeded from the phase every FX_RN frames. The phase
 * runs as in the loops (the same sums); d is its actual step ((ph + dph) - ph: the sum's rounding, constant within a
 * binade), so a run follows it but across a binade or a wrap. Out of line: the loops' registers stay as they were */
#ifndef FX_RN
#define FX_RN 16
#endif
#ifdef __clang__
#define FX_NOUNROLL _Pragma("clang loop unroll(disable)")   /* (the runs of FX_RN frames: not unrolled, RAM code) */
#endif
#ifndef FX_NOUNROLL
#define FX_NOUNROLL
#endif
SY_WORK_ATTR static float fx_ub[SY_BLOCK];
/* fx_ub[i] = 0.5 - 0.5 cos(2 pi p), p the phase after i + 1 steps ph += dph (wrapped at 1), half: p + 0.5 wrapped */
SY_FXR static __attribute__((noinline)) void fx_sine_u(float ph, float dph, int half)
{
    int i, j;
    for (j = 0; j < SY_BLOCK; j += FX_RN) {
        float t = half ? (ph < 0.5f ? ph + 0.5f : ph - 0.5f) : ph, d = (ph + dph) - ph;
        float x = 3.14159265f * d, e = 2.f * x * (1.f - x * x * (1.f / 6.f));   /* (d < 0.0011: sin(pi d) exact) */
        float rc = sy_cos2pi(t), rs = sy_sin2pi(t + 0.5f * d);
        FX_NOUNROLL for (i = j; i < j + FX_RN; i++) {
            ph += dph;
            if (ph >= 1.f) ph -= 1.f;
            rc -= e * rs;
            rs += e * rc;
            fx_ub[i] = 0.5f - 0.5f * rc;
        }
    }
}
#endif

/* a modulation LFO of the chorus / delay / phaser family: unipolar 0..1, shapes 0 sine .. 5 sample & glide */
SY_FXR static float mod_u(float ph, int shape, float from, float to)
{
    switch (shape) {
    case 1: return ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph;
    case 2: return ph;
    case 3: return ph < 0.5f ? 0.f : 1.f;
    case 4: return to;
    case 5: return from + ph * (to - from);
    default: return 0.5f - 0.5f * sy_cos2pi(ph);
    }
}

/* the chorus's own phases of the saw and the square (tracked against the reference: the saw starts half
 * way, the square starts with the short delay) */
SY_FXR static float mod_u_ch(float ph, int shape, float from, float to)
{
    if (shape == 2) return ph < 0.5f ? ph + 0.5f : ph - 0.5f;
    if (shape == 3) return ph < 0.5f ? 1.f : 0.f;
    return mod_u(ph, shape, from, to);
}

/* the delay's modulation phases (tracked against the reference: sine and triangle start at the short end,
 * the saw rises): sine and triangle on the phase + 0.5, the saw 0.5 - ph (wrapped), the square, sample & hold and
 * glide as mod_u's on the phase (delay_rmp's switch; delay()'s loops the first three, 1.18C26) */

SY_FXCOLD float onepole(float fs, float hz)
{
    float x = SY_2PI * hz / fs;
    return x >= 3.f ? 1.f : 1.f - sy_exp2(-x * 1.44269504f);
}

SY_FXR static inline __attribute__((always_inline)) float rd_frac(const float *buf, int mask, uint32_t w, float d)
{
    float p = (float)w - d, f;
    int i = sy_floori(p);
    f = p - (float)i;
    {
        int i0 = i & mask, i1 = (i + 1) & mask;     /* (the indices once) */
        float a = buf[i0];
        return a + f * (buf[i1] - a);
    }
}
SY_FXR static inline __attribute__((always_inline)) float rd16(const int16_t *buf, uint32_t w, float d)
{
    float p = (float)w - d, f;
    int i = sy_floori(p);
    f = p - (float)i;
    {
        int i0 = i & DL_MASK, i1 = (i + 1) & DL_MASK, a = buf[i0];
        return ((float)a + f * (float)(buf[i1] - a)) * DL_ISCALE;
    }
}
SY_FXR static inline __attribute__((always_inline)) int16_t to16(float x)
{
    x *= DL_SCALE;
    if (x > 32767.f) x = 32767.f;
    if (x < -32767.f) x = -32767.f;
    if (x > -DL_DEADBAND && x < DL_DEADBAND) return (int16_t)x;   /* (small: toward zero, see DL_DEADBAND) */
    return (int16_t)(x + (x >= 0.f ? 0.5f : -0.5f));
}

#ifndef PH_HOLD
#define PH_HOLD 1                       /* the chorus and phaser LFOs hold while the part is silent (the
                                         * delay's runs on: read on the modulation's phase after 20 and 300 blocks) */
#endif

/* ---- (0.91) the chorus's and the delay's blocks with a ramp (fx_vals' fx_rmp: one of their parameters moved since
 * the last block). MEASURED: the reference spreads a change linearly over the block. Their
 * loops as chorus()'s and delay()'s, every shape by one expression, with the times, the depth, the gains, the feedback
 * and the LFO's step at frame i of the block a + (b - a) (i + 1) / 128 (a from fxp, the last block's values; b from
 * fxv, this block's: its last frame takes this block's values, the next block starts there). In the flash: they run
 * only while a modulation or a controller moves the effect */
#ifdef SY_TI_CH2
/* ---- the bigger model's chorus types 2 to 6 (Vintage, Hyper, Air, Vibrato, Rotary; A 103, kept by the page's loader, which
 * also puts the mix that switches each of them into A 105). MEASURED black box through the reference (cho4 .. cho8:
 * steady noise for the taps' gains and the two sides' relation, a low saw for each harmonic's level and phase against
 * time, which is the effect's response against time); nothing of it is taken from the reference's code. They use the
 * chorus's buffer (2048 frames a side) with a write position of their own.
 *  Vintage (2, 1.0.29) and Hyper, both read as taps (cv, hy: a held 32.7 Hz saw's harmonics against the dry ones, frame by
 *   frame): the bass stays dry under one pole at 20.5 Hz x 2^(cross-over / 12) (A 111; 127: all of it); above it
 *   Vintage: the input x (1 - 0.293 m) + m x one voice (m: Mix 2, A 104) through two poles at 4213 Hz (Q 0.7), 2.994 ms
 *    at depth 0; a triangle of 0.25 Hz x 2^(rate / 24), the right side against the left, between 2.994 - 0.0202 d and
 *    2.994 + 0.0167 d ms (from 64 on 0.0025 and 0.0244 a step). Still: within 0.4 % of the reference. Mix, delay, feedback
 *    and shape do nothing.
 *   Hyper: the input and one to three voices (Amount, A 108: 1 + 2 x / 127), all at 1 / sqrt(1 + voices). Their swing: an
 *    arc (x - 0.22 x^3 of a triangle) from 1/16 of the range to 17/16; the range grows with the depth (1.44, 2.91, 6.28 ms at
 *    10, 20, 40) to 10.88 ms at 57, at 0.1 Hz; from there on it goes faster (0.1125, 0.237, 0.487, 1.31 Hz at 60, 80, 100, 127).
 *    The voices' rates half an octave apart about that one, the right side a quarter ahead. The cross-over at least 1430 Hz
 *    over the range in ms (132 .. 1800 Hz). Depth 0: nothing. The mix by a table. Rate, shape, feedback do nothing.
 *  Air: nothing but one delay a side, the two moving against each other: flat in level, the sides apart. Its swing
 *   grows by the depth (a slope of 0.23, 0.46, 1.65, 5.2, 14 ms/s at 16, 35, 64, 100, 127), over 10 s, until it fills 11.4 ms; from
 *   there on it turns sooner (4.45 s at 100, 1.64 s at 127). Rate and mix do nothing but switch it on (mix).
 *  Vibrato: one delay for both sides: 3.91 Hz x 2^((rate - 64) / 31.4) (1.95, 3.91, 8.8, 15.3 Hz at 32, 64, 100, 126),
 *   its swing 1.43 ms Hz x e^(0.036 (depth - 64)) over that rate (0.36 ms at 64 / 64). It runs whatever the two mixes
 *   say (the loader sets the mix to 127).
 *  Rotary: APPROXIMATE (the reference's is a cabinet of a dozen moving reflections). Kept of it: the speed 0.65 Hz x
 *   2^(speed / 39.5) (0.65, 1.95, 6.2 Hz at 0, 64, 127); the two sides alike at a mic angle of 64 and a quarter turn
 *   apart at 0 and 127; the low-high balance as an equal-power pair (+2.9 / 0 dB at 64, +5.3 / -5 at 32, -2.8 / +2 at
 *   96); the top gone above 4.5 kHz; the standing comb of -0.3 at 1.72 ms; a shorter distance a deeper swing. Two
 *   taps opposite each other on the rotor for the top, one for the bottom (below 300 Hz). */
#define TI_CH2(s) ((unsigned)((s)->patch[103] - 2) < 5u)
static inline float tc_rdm(const float *b, uint32_t w, float d, int mk)
{
    const float p = (float)(w + 4096u) - d;   /* (four points, a cubic through the middle two: a line between two
                                         * loses the top of a moving delay, 1.8 dB of white noise) */
    const int i = (int)p;
    const float f = p - (float)i, y0 = b[(i - 1) & mk], y1 = b[i & mk], y2 = b[(i + 1) & mk], y3 = b[(i + 2) & mk];
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}
static inline float tc_rd(const float *b, uint32_t w, float d) { return tc_rdm(b, w, d, SY_CH_N - 1); }
static inline float tc_sin(float x)     /* a sine by two parabolas, x in turns (>= 0) */
{
    x -= (float)(int)x; x -= 0.5f;
    return -8.f * x * (1.f - 2.f * (x < 0.f ? -x : x));
}
static __attribute__((noinline)) float tc_tan(float x) { return sy_sin2pi(0.5f * x) / sy_cos2pi(0.5f * x); }
static __attribute__((noinline)) void ti_cho2(sy_synth *s, float *l, float *r)
{
    const int type = s->patch[103];
    const float mix = sy_minf(FXV(s, 105), 127.f) * (1.f / 127.f), rate = sy_minf(FXV(s, 106), 127.f);
    const float depth = sy_minf(FXV(s, 107), 127.f), amt = sy_minf(FXV(s, 108), 127.f), bal = sy_minf(FXV(s, 109), 127.f);
    const float ms = s->fs * 0.001f, ifs = s->ifs;
    float *restrict bl = s->ch_buf[0], *restrict br = s->ch_buf[1];
    uint32_t w = s->tc_w & (SY_CH_N - 1u);
    int i, j, c;
    if (type <= 3) {
        const int xv = s->patch[111] > 127 ? 127 : s->patch[111];
        const float M = mix * 4.f;
        float fx = 20.5f * sy_exp2((float)xv * (1.f / 12.f)), gx, dry, lo[2] = {s->tc_lo[0], s->tc_lo[1]};
        float ph[3] = {s->tc_ph[0], s->tc_ph[1], s->tc_ph[2]}, dp[3] = {0.f, 0.f, 0.f}, a[3] = {0.f, 0.f, 0.f}, c0, sw, k3 = 0.f, side;
        float al1 = 0.f, al2 = 0.f, al3 = 0.f;
        int nv = 1;
        if (type == 2) {
            const float d1 = sy_minf(depth, 64.f), d2 = depth - d1, g = SY_FAR(tc_tan)(4213.f * ifs), k = 1.f / 0.7f;
            const float dl = 2.994f - 0.0202f * d1 - 0.0025f * d2, dh = 2.994f + 0.0167f * d1 + 0.0244f * d2;
            c0 = 0.5f * (dl + dh) * ms; sw = 0.5f * (dh - dl) * ms; side = 0.5f;
            dp[0] = 0.25f * sy_exp2(rate * (1.f / 24.f)) * ifs;
            dry = 1.f - 0.2929f * mix; a[0] = mix;
            al1 = 1.f / (1.f + g * (g + k)); al2 = g * al1; al3 = g * al2;
        } else {
            static const float MD[6] = {1.f, 0.97f, 0.91f, 0.82f, 0.7071f, 0.7071f}, MW[6] = {0.f, 0.185f, 0.41f, 0.672f, 1.f, 1.f};
            const float A = 1.f + amt * (2.f / 127.f), a2 = sy_clampf(A - 1.f, 0.f, 1.f), a3 = sy_clampf(A - 2.f, 0.f, 1.f);
            const float g = 1.f / SY_FAR(sy_sqrt)(2.f + a2 * a2 + a3 * a3), hz = depth > 56.8f ? 0.1f * sy_exp2(0.05309f * (depth - 56.8f)) : 0.1f;
            const float rg = depth < 10.f ? 0.144f * depth : depth < 20.f ? 1.44f + 0.147f * (depth - 10.f) : depth < 40.f ? 2.91f + 0.1685f * (depth - 20.f)
                           : sy_minf(6.28f + 0.2738f * (depth - 40.f), 10.88f);
            const int j0 = (int)M;
            const float mw = MW[j0] + (M - (float)j0) * (MW[j0 + 1] - MW[j0]), md = MD[j0] + (M - (float)j0) * (MD[j0 + 1] - MD[j0]);
            if (depth <= 0.f) { s->tc_w = w; return; }
            /* (the dry side of the voices' share: 0.7071 at one voice, g at more; by the mix) */
            dry = 1.f - (1.f - md) * ((1.f - g) * (1.f / 0.2929f)); a[0] = mw * g; a[1] = a[0] * a2; a[2] = a[0] * a3;
            nv = a3 > 0.f ? 3 : a2 > 0.f ? 2 : 1;
            c0 = 0.5625f * rg * ms + 1.f; sw = 0.5f * rg * ms; k3 = 0.22f; side = 0.25f;
            for (j = 0; j < 3; j++) dp[j] = hz * ifs * sy_exp2(0.5f * ((float)j - 0.5f * (A - 1.f)));
            fx = sy_maxf(fx, 1430.f / rg);
        }
        { const float g = SY_FAR(tc_tan)(sy_minf(fx * ifs, 0.47f)); gx = xv >= 126 ? 1.f : g / (1.f + g); }
        sw /= 1.f - k3;
        for (i = 0; i < SY_BLOCK; i++) {
            const float x[2] = {l[i], r[i]};
            float y[2];
            for (c = 0; c < 2; c++) {
                float *const bb = c ? br : bl;
                const float v = (x[c] - lo[c]) * gx, q = xv >= 126 ? x[c] : v + lo[c], h = x[c] - q;
                float in = h;
                lo[c] = q + v;
                if (type == 2) {
                    float *const z = s->tc_z[c][0];
                    const float v3 = h - z[1], v1 = al1 * z[0] + al2 * v3, v2 = z[1] + al2 * z[0] + al3 * v3;
                    z[0] = 2.f * v1 - z[0]; z[1] = 2.f * v2 - z[1]; in = v2;
                }
                bb[w] = in;
                y[c] = q + dry * h;
                for (j = 0; j < nv; j++) {
                    float t = ph[j] + (c ? side : 0.f);
                    if (t >= 1.f) t -= 1.f;
                    t = 1.f - 4.f * sy_absf(t - 0.5f);
                    y[c] += a[j] * tc_rd(bb, w, c0 + sw * t * (1.f - k3 * t * t));
                }
            }
            l[i] = y[0]; r[i] = y[1];
            for (j = 0; j < nv; j++) { ph[j] += dp[j]; if (ph[j] >= 1.f) ph[j] -= 1.f; }
            w = (w + 1u) & (SY_CH_N - 1u);
        }
        s->tc_lo[0] = lo[0]; s->tc_lo[1] = lo[1];
        s->tc_ph[0] = ph[0]; s->tc_ph[1] = ph[1]; s->tc_ph[2] = ph[2];
    } else if (type == 4 || type == 5) {
        float hz, h, ctr, ph = s->tc_ph[0];
        const float sg = type == 4 ? -1.f : 1.f;
        if (type == 4) {
            static const float DP[6] = {0.f, 16.f, 35.f, 64.f, 100.f, 127.f}, LS[6] = {-3.015f, -2.146f, -1.114f, 0.722f, 2.370f, 3.802f};
            const int k = depth >= 100.f ? 4 : depth >= 64.f ? 3 : depth >= 35.f ? 2 : depth >= 16.f ? 1 : 0;
            const float sl = sy_exp2(LS[k] + (depth - DP[k]) / (DP[k + 1] - DP[k]) * (LS[k + 1] - LS[k])), pp = sy_minf(5.f * sl, 11.4f);
            hz = sl / (2.f * pp); h = 0.5f * pp * ms; ctr = 6.f * ms;
        } else {
            hz = 3.91f * sy_exp2((rate - 64.f) * (1.f / 31.4f));
            h = 0.5f * sy_minf(1.43f * sy_exp2(0.05194f * (depth - 64.f)) / hz, 18.f) * ms; ctr = 2.f + h;
        }
        for (i = 0; i < SY_BLOCK; i++) {
            const float m = h * tc_sin(ph);
            bl[w] = l[i]; br[w] = r[i];
            l[i] = tc_rd(bl, w, ctr + m); r[i] = tc_rd(br, w, ctr + sg * m);
            ph += hz * ifs; if (ph >= 1.f) ph -= 1.f;
            w = (w + 1u) & (SY_CH_N - 1u);
        }
        s->tc_ph[0] = ph;
    } else {
        const float hz = 0.65f * sy_exp2(rate * (1.f / 39.5f)), off = (amt - 64.f) * (0.125f / 64.f), m = 0.9f - 0.4f * depth * (1.f / 127.f);
        const float gl = 1.98f * sy_cos2pi(bal * (0.125f / 64.f)), gh = 1.4142f * sy_sin2pi(bal * (0.125f / 64.f));
        const float kx = SY_FAR(onepole)(s->fs, 300.f), wc = sy_minf(4200.f * ifs, 0.45f), sn = sy_sin2pi(wc), cs = sy_cos2pi(wc);
        const float md = sy_cos2pi(0.25f * mix), mw = sy_sin2pi(0.25f * mix);   /* (its mix: equal power, -2.0 dB of noise at 64) */
        float q[2][5], lo[2] = {s->tc_lo[0], s->tc_lo[1]}, ph = s->tc_ph[0];
        int cd = (int)(1.72f * ms + 0.5f);
        if (cd > 127) cd = 127;
        for (j = 0; j < 2; j++) {       /* a low-pass of four poles at 4.5 kHz in two sections */
            const float al = sn * (j ? 0.3827f : 0.9239f), ia = 1.f / (1.f + al);
            q[j][0] = q[j][2] = 0.5f * (1.f - cs) * ia; q[j][1] = (1.f - cs) * ia; q[j][3] = -2.f * cs * ia; q[j][4] = (1.f - al) * ia;
        }
        for (i = 0; i < SY_BLOCK; i++) {
            const float in[2] = {l[i], r[i]};
            const uint32_t wh = w & (SY_CH_N / 4u - 1u);
            float o[2];
            for (c = 0; c < 2; c++) {   /* (each side through its own rotor pair: a side's buffer in quarters: bottom, top, the comb) */
                float *const bb = c ? br : bl, *const bt = bb + SY_CH_N / 4, *const bc = bb + SY_CH_N / 2;   /* (and its comb's line) */
                lo[c] += kx * (in[c] - lo[c]); bb[wh] = lo[c]; bt[wh] = in[c] - lo[c];
                const float th = ph + (c ? off : -off) + 1.f, s1 = tc_sin(th), c1 = tc_sin(th + 0.25f);
                float y = 0.62f * ((1.f + m * c1) * tc_rdm(bt, wh, (1.8f + 1.5f * s1) * ms, SY_CH_N / 4 - 1) + (1.f - m * c1) * tc_rdm(bt, wh, (1.8f - 1.5f * s1) * ms, SY_CH_N / 4 - 1));
                const float top = 0.03f * y;   /* (the reference keeps a trace above the low-pass: -43 dB re the middle past 11 kHz) */
                for (j = 0; j < 2; j++) {
                    float *z = s->tc_z[c][j];
                    const float v = q[j][0] * y + z[0];
                    z[0] = q[j][1] * y - q[j][3] * v + z[1]; z[1] = q[j][2] * y - q[j][4] * v; y = v;
                }
                y = gh * (y + top) - 0.3f * bc[(w - (uint32_t)cd) & (SY_CH_N / 4u - 1u)];   /* (the comb on the top only: the bottom
                                         * measures flat) */
                bc[wh] = y;
                y += gl * (1.f + 0.1f * c1) * tc_rdm(bb, wh, (0.6f + 0.15f * s1) * ms, SY_CH_N / 4 - 1);
                o[c] = md * in[c] + mw * y;
            }
            l[i] = o[0]; r[i] = o[1];
            ph += hz * ifs; if (ph >= 1.f) ph -= 1.f;
            w = (w + 1u) & (SY_CH_N - 1u);
        }
        s->tc_lo[0] = lo[0]; s->tc_lo[1] = lo[1]; s->tc_ph[0] = ph;
    }
    s->tc_w = w;
}
#endif
/* (InfeKTIr 1.0.29) the bigger model's chorus counts the same frames at 44100 Hz, the classic one's at 46875: 1.478,
 * 7.296, 18.19 ms at a delay of 8, 40, 100 (cl: a still voice's phase against the dry one's), the swing alike; its rates
 * are the classic one's in Hz (within 0.3 %) */
#ifdef SY_TI_CH2
#define CH_FS 44100.f
#else
#define CH_FS REF_FS
#endif
typedef struct { float D, d, dry, wet, fb, dph; } ch_par_t;
static void ch_par(const sy_synth *s, const float *v, ch_par_t *o)   /* chorus()'s values from v = A 105.. */
{
    float mix = v[0] + sy_maxf(0.f, v[0] - 126.f), fbv = v[4];   /* (CH_MIX: 127 counts as 128) */
    o->D = (1.f + 8.f * v[3]) * (s->fs / CH_FS);
    o->d = 8.f * v[3] * (s->fs / CH_FS) * (v[2] / 128.f);   /* (CH_DEPTH: the swing in frames) */
    o->dry = mix <= 64.f ? 1.f - 0.293f * mix / 64.f : 0.707f * (128.f - mix) / 64.f;
    o->wet = mix <= 64.f ? 0.707f * mix / 64.f : 0.707f + 0.293f * (mix - 64.f) / 64.f;
    o->fb = 0.977f * (fbv - 64.f) / 64.f;
    o->dph = sy_tab(s, T_CH_HZ, v[1]) * s->ifs;
}
static __attribute__((noinline)) void chorus_rmp(sy_synth *s, float *l, float *r)   /* (flash) */
{
    ch_par_t a, b;
    int shape = s->patch[110] > 5 ? 0 : s->patch[110], i;
#ifdef SY_TI_CH2
    if (TI_CH2(s)) { ti_cho2(s, l, r); return; }
#endif
    float sm = SY_FAR(onepole)(s->fs, 200.f), ph = s->ch_ph;
    float chu = s->ch_u, shf = s->ch_sh_from, sht = s->ch_sh_to;
    float *restrict bl = s->ch_buf[0], *restrict br = s->ch_buf[1];
    uint32_t w = s->ch_w;
    int hold = s->ch_hold, run = PH_HOLD == 0 || s->part_snd;
    const int mask = SY_CH_N - 1;
    float kD, kd, kdry, kwet, kfb, kdph;
    ch_par(s, s->fxp, &a);
    ch_par(s, s->fxv, &b);
    kD = (b.D - a.D) * (1.f / SY_BLOCK); kd = (b.d - a.d) * (1.f / SY_BLOCK);
    kdry = (b.dry - a.dry) * (1.f / SY_BLOCK); kwet = (b.wet - a.wet) * (1.f / SY_BLOCK);
    kfb = (b.fb - a.fb) * (1.f / SY_BLOCK); kdph = (b.dph - a.dph) * (1.f / SY_BLOCK);
    for (i = 0; i < SY_BLOCK; i++) {
        const float t = (float)(i + 1);
        float D = a.D + kD * t, d = a.d + kd * t, fb = a.fb + kfb * t, dph = a.dph + kdph * t;
        float u, x, dl, dr, yl, yr, ph2;
        if (hold > 0) hold--;
        else if (run) ph += dph;
        if (ph >= 1.f) ph -= 1.f;
        ph2 = ph < 0.5f ? ph + 0.5f : ph - 0.5f;
        if (ph >= 0.5f && ph - dph < 0.5f) { shf = sht; sht = 0.5f + 0.5f * sy_randf(&s->ch_rng); }
        switch (shape) {                /* (chorus()'s: CH_LOOP's expressions, mod_u_ch's) */
        case 0: x = 0.5f - 0.5f * cos2pi_u(ph); break;
        case 1: x = ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph; break;
        case 2: x = ph2; break;
        case 3: x = ph < 0.5f ? 1.f : 0.f; break;
        case 4: x = sht; break;
        default: x = shf + ph2 * (sht - shf); break;
        }
        chu += sm * (x - chu);
        u = chu;
        dl = sy_maxf(1.f, D - d * u);
        dr = sy_maxf(1.f, (D - d) + d * u);
        yl = rd_frac(bl, mask, w, dl);
        yr = rd_frac(br, mask, w, dr);
        bl[w & mask] = l[i] + fb * yl;
        br[w & mask] = r[i] + fb * yr;
        w++;
        {
            const float dry = a.dry + kdry * t, wet = a.wet + kwet * t;
            l[i] = dry * l[i] + wet * yl;
            r[i] = dry * r[i] + wet * yr;
        }
    }
    s->ch_u = chu; s->ch_sh_from = shf; s->ch_sh_to = sht; s->ch_hold = hold;
    s->ch_w = w;
    s->ch_ph = ph;
}

/* the chorus: D = 1 + 8 * delay frames, modulated downwards by depth / 128 of the 8 * delay frames (CH_DEPTH), left
 * and right in antiphase, linear interpolation.
 * MEASURED 1.19.25 (tools/measure/chorus_law.py, black box: a sine through the chorus wet only against the same render
 * dry, the delay in frames read from the phase difference): the swing is depth / 128 x 8 x delay frames, not of the
 * 1 + 8 x delay (delay 4 / 16 / 64 / 127 at depth 127: 31.76 / 127.06 / 508.09 / 1007.86 frames peak to peak; the
 * old law 1 frame x depth / 128 more), linear in depth at every delay (0-127, rates 55 / 69, sine and triangle: the
 * curves within 1-2 frames of the reference's). CH_MIX: the mix law above 64 runs to 128 (dry 0.707 (128 - m) / 64,
 * wet 0.707 + 0.293 (m - 64) / 64; read with a circle fit of the sine's wet / dry ratio over a swept delay: at 96 /
 * 112 / 120 dry 0.3535 / 0.1768 / 0.0884, wet 0.8534 / 0.9267 / 0.9633), and 127 counts as 128 (dry 0, wet 1) */
SY_FXR static void chorus_cl(sy_synth *s, float *l, float *r);
SY_FXR static void chorus(sy_synth *s, float *l, float *r)
{
#ifdef SY_TI_CH2
    if (TI_CH2(s)) { SY_FAR(ti_cho2)(s, l, r); return; }
#endif
    chorus_cl(s, l, r);
}
SY_FXR static void chorus_cl(sy_synth *s, float *l, float *r)
{
    float mix = FXV(s, 105), rate = FXV(s, 106), depth = FXV(s, 107), dly = FXV(s, 108), fbv = FXV(s, 109);
    int shape = s->patch[110] > 5 ? 0 : s->patch[110], i;
    float sc = s->fs / CH_FS, D = (1.f + 8.f * dly) * sc;
    float dry, wet;
    mix += sy_maxf(0.f, mix - 126.f);
    dry = mix <= 64.f ? 1.f - 0.293f * mix / 64.f : 0.707f * (128.f - mix) / 64.f;
    wet = mix <= 64.f ? 0.707f * mix / 64.f : 0.707f + 0.293f * (mix - 64.f) / 64.f;
    float fb = 0.977f * (fbv - 64.f) / 64.f, hz = sy_tab(s, T_CH_HZ, rate), ph = s->ch_ph, dph = hz * s->ifs;
    float sm = onepole(s->fs, 200.f);   /* tau 0.8 ms */
    uint32_t w = s->ch_w;
    const int mask = SY_CH_N - 1;
    float chu = s->ch_u, shf = s->ch_sh_from, sht = s->ch_sh_to, dm = 8.f * dly * sc * (depth / 128.f), D0 = D - dm;   /* (the states in registers) */
    float *restrict bl = s->ch_buf[0], *restrict br = s->ch_buf[1];
    int hold = s->ch_hold, run = PH_HOLD == 0 || s->part_snd;
    /* the loop once per modulator shape (the shape's expression as mod_u_ch and mod_u give it, chosen outside) */
#define CH_LOOP(UEXPR) \
    for (i = 0; i < SY_BLOCK; i++) { \
        float u, dl, dr, yl, yr, ph2; \
        if (hold > 0) hold--; \
        else if (run) ph += dph;        /* holds while the part is silent, as the phaser's */ \
        if (ph >= 1.f) ph -= 1.f; \
        /* the sample & hold (and glide) draws at half the cycle (ph + 0.5 wraps) */ \
        ph2 = ph < 0.5f ? ph + 0.5f : ph - 0.5f; \
        if (ph >= 0.5f && ph - dph < 0.5f) { shf = sht; sht = 0.5f + 0.5f * sy_randf(&s->ch_rng); } \
        (void)ph2; \
        chu += sm * ((UEXPR) - chu);    /* smoothed (chorus.json: the depth falls 7 % at 50 Hz, the saw's jump is a ramp) */ \
        u = chu; \
        dl = sy_maxf(1.f, D - dm * u); \
        dr = sy_maxf(1.f, D0 + dm * u); \
        yl = rd_frac(bl, mask, w, dl); \
        yr = rd_frac(br, mask, w, dr); \
        bl[w & mask] = l[i] + fb * yl; \
        br[w & mask] = r[i] + fb * yr; \
        w++; \
        l[i] = dry * l[i] + wet * yl; \
        r[i] = dry * r[i] + wet * yr; \
    }
    switch (shape) {                    /* (the common shapes their own loop; the rest the general expression) */
#ifdef HYB_FAST_FX
    case 0:
        if (!hold) {                    /* (a hold: the general loop, the same expression for shape 0) */
            fx_sine_u(ph, run ? dph : 0.f, 0);
            CH_LOOP(fx_ub[i])
            break;
        }
        goto ch_gen;
#else
    case 0: CH_LOOP(0.5f - 0.5f * cos2pi_u(ph)) break;
#endif
    case 1: CH_LOOP(ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph) break;
    case 2: CH_LOOP(ph < 0.5f ? ph + 0.5f : ph - 0.5f) break;
    default:
#ifdef HYB_FAST_FX
    ch_gen:
#endif
        CH_LOOP(mod_u_ch(shape >= 4 ? ph2 : ph, shape, shf, sht)) break;
    }
#undef CH_LOOP
    s->ch_u = chu; s->ch_sh_from = shf; s->ch_sh_to = sht; s->ch_hold = hold;
    s->ch_w = w;
    s->ch_ph = ph;
}

/* the delay's colour filter (inside the loop): 64 flat, below a low pass, above a high pass, first order each.
 * MEASURED (a repeat over the one before, fitted within 0.3 dB): bilinear sections (the low pass
 * a zero at fs/2, the high pass unity there), the corner 1797.5 Hz x 2^(0.12138 (c - 32)) (low pass) and 269.1 Hz x
 * 2^(0.12208 (c - 96)) (high pass). The loop runs them as a state-variable one pole: v = g (x - z), y = v + z, z = y
 * + v, g = K / (1 + K), K = tan(pi fc / fs) (the high pass x - y). Returned: g (lpa, hpa: 1 / 0 when off) */
static __attribute__((noinline)) float tpt_g(const sy_synth *s, float hz)   /* (flash) a bilinear one pole's g = K / (1 +
                                         * K), K = tan(pi hz / fs), hz below 0.49 fs: the colour's, the distortion's 10 and 11 */
{
    const float k = FTANPI(sy_minf(0.49f, hz * s->ifs));
    return k / (1.f + k);
}
SY_FXCOLD void colour_coef(const sy_synth *s, float c, float *lpa, float *hpa)
{
    float k;
    *lpa = 1.f;
    *hpa = 0.f;
    if (c > 63.5f && c < 64.5f) return;
    k = SY_FAR(tpt_g)(s, c < 64.f ? 1797.5f * sy_exp2(0.121379f * (c - 32.f)) : 269.1f * sy_exp2(0.122083f * (c - 96.f)));
    if (c < 64.f) *lpa = k; else *hpa = k;
}

SY_FXCOLD void send_law(float send, float *dry, float *wet)    /* fx.json delay send: points every 16, 127 the end */
{
    static const float X[9] = {0, 16, 32, 48, 64, 80, 96, 112, 127};
    static const float DRY[9] = {1, 1, 1, 1, 1, 1, 0.97f, 0.47f, 0};
    static const float WET[9] = {0, 0.056f, 0.145f, 0.258f, 0.415f, 0.675f, 1, 1, 1};
    int i = 0;
    float f;
    while (i < 7 && send > X[i + 1]) i++;
    f = sy_clampf((send - X[i]) / (X[i + 1] - X[i]), 0.f, 1.f);
    *dry = DRY[i] + f * (DRY[i + 1] - DRY[i]);
    *wet = WET[i] + f * (WET[i + 1] - WET[i]);
}

/* the send on the input of the delay and the reverb. MEASURED: a send the matrix moves
 * acts where the signal enters them (an echo keeps the send it went in with; the dry part follows at once). The
 * output keeps the patch's own wet (pv; 1 if that is 0), the input takes the ratio. a send the patch or a
 * controller moves stays on the output as before. Without offsets 1 (x 1: the same bits) */
static __attribute__((noinline)) float send_in(const sy_synth *s, float *wet)   /* (flash) */
{
    float d0, w0, g;
    if (s->fxm[8] == 0.f) return 1.f;
    SY_FAR(send_law)(s->pv[113], &d0, &w0);
    if (w0 <= 0.f) w0 = 1.f;
    g = *wet / w0;
    *wet = w0;
    return g;
}

/* (the delay's tables: dl_par) */
static const float DL_RATIO[4] = {0.5f, 0.75f, 0.25f, 0.875f};
static const uint8_t DL_PAT[17][2] = {{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {2, 3}, {2, 5}, {3, 2}, {3, 3}, {3, 4},
    {3, 5}, {4, 3}, {4, 5}, {5, 2}, {5, 3}, {5, 4}, {5, 5}};

/* (1.18C26) the delay's loops with both taps at least DL_FAR frames back and the line's position past the longest tap
 * (every read position p >= 1, none in this block's writes): the floor by the truncation, the time without its
 * max(1, .), the read's position counted in float (exact below 2^24), the int16 line's scale 2^-13 taken into the
 * feedback and the wet (a power of two: the same products to the bit). delay(); delay_rmp's "far" loop */
#define DL_FAR ((float)(SY_BLOCK + 2))
SY_WORK_ATTR static float dl_p[2][SY_BLOCK];   /* (delay(): the block's read positions, left and right) */
SY_FXR static inline __attribute__((always_inline)) float rd16p(const int16_t *buf, float p)   /* rd16 / DL_ISCALE, p >= 0 */
{
    const int i = (int)p;
    const float f = p - (float)i;
    const int i0 = i & DL_MASK, i1 = (i + 1) & DL_MASK, a = buf[i0];
    return (float)a + f * (float)(buf[i1] - a);
}

/* (0.91) the delay's block with a ramp (fx_rmp 2: the send, time, feedback, rate or depth moved; chorus_rmp's note):
 * delay()'s values from v = A 105.., its loop with them ramped */
typedef struct { float DL, DR, dry, wet, gin, fb, hz, depth; } dl_par_t;
/* the delay's LFO rate (Hz): the chorus's table (fx.json), but 127 runs at 58.0 Hz (the chorus's and the phaser's at
 * 127: 50.05; MEASURED: the delayed sine's frequency modulation); 126-127 between */
static __attribute__((noinline)) float dl_hz(const sy_synth *s, float v)   /* (flash) */
{
    const float h = sy_tab(s, T_CH_HZ, v);
    return v > 126.f ? h + (sy_minf(v, 127.f) - 126.f) * 7.95f : h;
}
static __attribute__((noinline)) void dl_par(const sy_synth *s, const float *v, int mode, dl_par_t *o)   /* (flash: once a
                                         * block, delay() and delay_rmp) */
{
    float sc = s->fs / REF_FS, DL, DR, dry, wet, gin;
    float bpm = s->dl_bpm >= 1.f ? s->dl_bpm : 120.f;   /* (1.19.10: the delay's own tempo, fx_vals) */
    int clk = s->patch[PB + 20];
    DL = (1.f + 256.f * v[9]) * sc;
    DR = DL;
    if (mode >= 5 && mode <= 8) DR = (1.f + 256.f * v[9] * DL_RATIO[mode - 5]) * sc;
    if (clk >= 1 && mode >= 1 && mode <= 8) {
        float t = 60.f / bpm * DL_BEATS[clk > 19 ? 19 : clk] * REF_FS;
        while (t > 32768.f) t *= 0.5f;
        DL = (1.f + t) * sc;
        DR = mode >= 5 ? (1.f + t * DL_RATIO[mode - 5]) * sc : DL;
    }
    if (mode >= 9 && mode <= 25) {
        float six = 60.f / bpm / 4.f * s->fs;
        const int a = DL_PAT[mode - 9][0], b = DL_PAT[mode - 9][1];
        while (six * (float)(a > b ? a : b) > 32768.f * sc) six *= 0.5f;
        DL = sc + six * a;
        DR = sc + six * b;
    }
    if (mode == 1) DR = DL;
    o->DL = sy_clampf(DL, 1.f, (float)(SY_DELAY_FRAMES - 4));
    o->DR = sy_clampf(DR, 1.f, (float)(SY_DELAY_FRAMES - 4));
    SY_FAR(send_law)(v[8], &dry, &wet);
    gin = SY_FAR(send_in)(s, &wet);
    dry *= s->dry_g;
    if (s->mx_ovr) { dry = 0.f; wet = s->mx_w; gin = 1.f; }
    /* MEASURED (depth 0, the colour flat): the wet at its full 1 (x the route's 0.86: 0.86 of the
     * input; 0.834 before, read with the modulation's interpolation in it), the loop's gain -feedback / 128 (64: a
     * repeat at -0.500, 127: -0.992; before -0.962 fb / 127, the repeats 0.27 dB each too quiet) */
    o->dry = dry; o->wet = wet; o->gin = gin;
    o->fb = v[10] * (-1.f / 128.f);
    o->hz = dl_hz(s, v[11]) * s->ifs;
    o->depth = 0.001552f * v[12] * sy_maxf(o->DL, o->DR);
}
static __attribute__((noinline)) void delay_rmp(sy_synth *s, float *l, float *r, int mode)   /* (flash) */
{
    dl_par_t a, b;
    int i, shape = DL_SHAPE(s), one, hpon, far;
    float lpa, hpa, ph = s->dl_ph, lp0 = s->dl_lp[0], hp0 = s->dl_hp[0], shf = s->ch_sh_from, sht = s->ch_sh_to;
    float kDL, kDR, kdry, kwet, kgin, kfb, khz, kdep, lpz;
    int16_t *restrict buf = s->dl_buf;
    uint32_t w = s->dl_w;
    if (mode >= 26) mode = 1;
    dl_par(s, s->fxp, mode, &a);
    dl_par(s, s->fxv, mode, &b);
    SY_FAR(colour_coef)(s, FXV(s, 119), &lpa, &hpa);   /* (the colour: this block's, as delay()) */
    if (hpa == 0.f) hp0 = 0.f;
    hpon = hpa != 0.f;
    lpz = lpa < 1.f ? 1.f : 0.f;
    one = a.DR == a.DL && b.DR == b.DL && a.depth == 0.f && b.depth == 0.f;
    kDL = (b.DL - a.DL) * (1.f / SY_BLOCK); kDR = (b.DR - a.DR) * (1.f / SY_BLOCK);
    kdry = (b.dry - a.dry) * (1.f / SY_BLOCK); kwet = (b.wet - a.wet) * (1.f / SY_BLOCK);
    kgin = (b.gin - a.gin) * (1.f / SY_BLOCK); kfb = (b.fb - a.fb) * (1.f / SY_BLOCK);
    khz = (b.hz - a.hz) * (1.f / SY_BLOCK); kdep = (b.depth - a.depth) * (1.f / SY_BLOCK);
    /* (1.18C26) both ends' taps at least DL_FAR back and the line past the longest (delay()'s test, the ramp between
     * the two blocks' values): the far loop (rd16p; the feedback's and the wet's ramps x 2^-13, each term scaled
     * alone: the same sums to the bit). Else the near loop, as before */
    far = sy_minf(sy_minf(a.DL, b.DL), sy_minf(a.DR, b.DR)) - 1.01f * sy_maxf(a.depth, b.depth) >= DL_FAR
          && (float)w >= sy_maxf(sy_maxf(a.DL, b.DL), sy_maxf(a.DR, b.DR)) + 2.f;
#define RMP_LOOP(FAR) \
    for (i = 0; i < SY_BLOCK; i++) { \
        const float t = (float)(i + 1); \
        float u, yl, yr, xl, xr, q, dep = a.depth + kdep * t; \
        ph += a.hz + khz * t; \
        if (ph >= 1.f) { ph -= 1.f; shf = sht; sht = 0.5f + 0.5f * sy_randf(&s->ch_rng); } \
        q = ph < 0.5f ? ph + 0.5f : ph - 0.5f; \
        switch (shape) {                /* (delay()'s: DL_LOOP's expressions; 3-5 here alone, 1.18C26) */ \
        case 0: u = 0.5f - 0.5f * sy_cos2pi(q); break; \
        case 1: u = q < 0.5f ? 2.f * q : 2.f - 2.f * q; break; \
        case 2: u = ph < 0.5f ? 0.5f - ph : 1.5f - ph; break; \
        case 3: u = ph < 0.5f ? 0.f : 1.f; break; \
        case 4: u = sht; break; \
        default: u = shf + ph * (sht - shf); break; \
        } \
        if (FAR) { \
            yl = rd16p(buf, pf - (a.DL + kDL * t - dep * u)); \
            yr = one ? yl : rd16p(buf, pf - (a.DR + kDR * t - dep * (1.f - u))); \
        } else { \
            yl = rd16(buf, w, sy_maxf(1.f, a.DL + kDL * t - dep * u)); \
            yr = one ? yl : rd16(buf, w, sy_maxf(1.f, a.DR + kDR * t - dep * (1.f - u))); \
        } \
        xl = l[i]; xr = r[i]; \
        q = 0.5f * (xl + xr) * (a.gin + kgin * t) + (FAR ? fbS + kfbS * t : a.fb + kfb * t) * yl; \
        {   /* (delay()'s colour) */ \
            float v = lpa * (q - lp0); \
            q = v + lp0; lp0 = q + lpz * v; \
            if (hpon) { float y; v = hpa * (q - hp0); y = v + hp0; hp0 = y + v; q -= y; } \
        } \
        buf[w & DL_MASK] = to16(q); \
        w++; \
        pf += 1.f; \
        { \
            const float dry = a.dry + kdry * t, wet = FAR ? wetS + kwetS * t : a.wet + kwet * t; \
            l[i] = (dry * xl + wet * yl) * ROUTE_G; \
            r[i] = (dry * xr + wet * yr) * ROUTE_G; \
        } \
    }
    {
        const float fbS = a.fb * DL_ISCALE, kfbS = kfb * DL_ISCALE, wetS = a.wet * DL_ISCALE, kwetS = kwet * DL_ISCALE;
        float pf = (float)w;
        if (far) RMP_LOOP(1)
        else RMP_LOOP(0)
    }
#undef RMP_LOOP
    s->dl_lp[0] = lp0; s->dl_hp[0] = hp0; s->ch_sh_from = shf; s->ch_sh_to = sht;
    s->dl_w = w;
    s->dl_ph = ph;
}

SY_FXR static void delay(sy_synth *s, float *l, float *r, int mode)
{
    float DL, DR, dry, wet, gin, fb, lpa, hpa, hz, depth, ph = s->dl_ph;
    int i, shape = DL_SHAPE(s);
    uint32_t w = s->dl_w;
    if (mode >= 26) mode = 1;
    {   /* the times, the send, the feedback, the modulation: dl_par (the flash, once a block; delay_rmp's). One loop
         * (fx.json delay mode): the left output reads it at DL, the right taps the same line at DR (its first echo at
         * DR, then DR + k DL); the times 1 + the measured length (frames); the delay clock (B 20) and the sync
         * patterns (9-25) as dl_par has them. ASSUMPTION: the loop takes the sum of both inputs (the measurements fed
         * both alike) */
        dl_par_t P;
        SY_FAR(dl_par)(s, s->fxv, mode, &P);
        DL = P.DL; DR = P.DR; dry = P.dry; wet = P.wet; gin = P.gin; fb = P.fb; hz = P.hz; depth = P.depth;
    }
    /* (1.18C26) a tap nearer than DL_FAR (a time below ~2.8 ms; the modulation's depth taken off with a margin: its u
     * may pass 0..1 by a rounding), a line not yet past its longest tap (the first second after power-on), or the
     * square, sample & hold and glide shapes with a depth (none in the factory sounds): delay_rmp, which without a ramp
     * (fxp = fxv for the send, time, feedback, rate and depth: fx_vals) takes this block's values on every sample, the
     * same expressions as this loop had: the same bits */
    if (sy_minf(DL, DR) - 1.01f * depth < DL_FAR || (float)w < sy_maxf(DL, DR) + 2.f || (shape > 2 && depth != 0.f)) {
        SY_FAR(delay_rmp)(s, l, r, mode);
        return;
    }
    {   /* (1.18C26) the modulator and the read positions first, in a pass of their own (dl_p: the left's, the
         * right's; the one loop kept 25 values live on the target's 16 registers and spilled ~15 a sample): the
         * shape's expression as delay_rmp's switch has it, chosen outside; depth 0: the times as they are (DL - 0 u =
         * DL for any u), the phase and the sample & hold run on */
        float shf = s->ch_sh_from, sht = s->ch_sh_to, pf = (float)w;   /* (pf: the write position in float, w < 2^24
                                         * (FX_POS): + 1 a sample exact) */
        float *restrict pl = dl_p[0], *restrict pr = dl_p[1];
#define DL_POS(UEXPR) \
        for (i = 0; i < SY_BLOCK; i++) { \
            float u, q; \
            ph += hz; \
            if (ph >= 1.f) { ph -= 1.f; shf = sht; sht = 0.5f + 0.5f * sy_randf(&s->ch_rng); } \
            q = ph < 0.5f ? ph + 0.5f : ph - 0.5f; \
            (void)q; \
            u = (UEXPR); \
            pl[i] = pf - (DL - depth * u); \
            pr[i] = pf - (DR - depth * (1.f - u)); \
            pf += 1.f; \
        }
        if (depth == 0.f) DL_POS(0.f)
        else switch (shape) {           /* (0-2; the rest delay_rmp's, above) */
        case 0: DL_POS(0.5f - 0.5f * sy_cos2pi(q)) break;
        case 1: DL_POS(q < 0.5f ? 2.f * q : 2.f - 2.f * q) break;
        default: DL_POS(ph < 0.5f ? 0.5f - ph : 1.5f - ph) break;
        }
#undef DL_POS
        s->ch_sh_from = shf; s->ch_sh_to = sht;
    }
    colour_coef(s, FXV(s, 119), &lpa, &hpa);
    {   /* the taps, the loop's input, the colour, the write, the output */
        float lp0 = s->dl_lp[0], hp0 = s->dl_hp[0];   /* (the states in registers) */
        const float fbs = fb * DL_ISCALE, wets = wet * DL_ISCALE;   /* (rd16p's value is rd16's x 8192) */
        const float *restrict pl = dl_p[0], *restrict pr = dl_p[1];
        int16_t *restrict buf = s->dl_buf;
        const int one = DR == DL && depth == 0.f;   /* (no modulation: the right reads what the left read) */
        const float lpz = lpa < 1.f ? 1.f : 0.f;   /* (flat: lp0 += 1 (q - lp0), the same bits as before) */
        if (hpa == 0.f) hp0 = 0.f;      /* (no high pass: its state goes. Kept, it was subtracted from every sample as a
                                         * constant: a DC in the loop and on the output, after the colour went above 64
                                         * and back while a sound passed, through patch loads until the next power-on) */
#define DL_LOOP(HP) \
        for (i = 0; i < SY_BLOCK; i++) { \
            const float xl = l[i], xr = r[i], yl = rd16p(buf, pl[i]), yr = one ? yl : rd16p(buf, pr[i]); \
            float q = 0.5f * (xl + xr) * gin + fbs * yl; \
            { float v = lpa * (q - lp0); q = v + lp0; lp0 = q + lpz * v; }   /* (colour_coef's section; lpz 0: lp0 = q) */ \
            HP \
            buf[(w + (uint32_t)i) & DL_MASK] = to16(q); \
            l[i] = (dry * xl + wets * yl) * ROUTE_G;   /* (the part's route here: one pass less) */ \
            r[i] = (dry * xr + wets * yr) * ROUTE_G; \
        }
        if (hpa != 0.f) DL_LOOP({ float v = hpa * (q - hp0); float y = v + hp0; hp0 = y + v; q -= y; })
        else DL_LOOP(;)
#undef DL_LOOP
        s->dl_lp[0] = lp0; s->dl_hp[0] = hp0;
    }
    s->dl_w = w + SY_BLOCK;
    s->dl_ph = ph;
}

SY_FXR static void reverb(sy_synth *s, float *l, float *r, int mode)   /* (sy_cln_rv.c) */
{
    float dry, wet, gin;
    uint8_t q[120];                     /* (the patch with the matrix's offsets, when it has any: fx_bytes) */
    send_law(FXV(s, 113), &dry, &wet);
    gin = SY_FAR(send_in)(s, &wet);
    dry *= s->dry_g;                    /* B 58 */
    if (s->mx_ovr) { dry = 0.f; wet = s->mx_w; gin = 1.f; }   /* (B or the drums sending: the space's wet part alone, sy_fx_render) */
#ifdef HYB_SHIMMER
    hyb_rv_shm[0] = s->shm[0]; hyb_rv_shm[1] = s->shm[1];   /* (the matrix on FX > SHIMMER, synth.c fx_take) */
    hyb_rv_shm[2] = s->shm[2]; hyb_rv_shl3 = s->shx_rt[11] == 2;   /* (1.18C45: LFO 3 on SHIM MOD) */
#endif
    SY_FAR(hyb_rv_kind)(0);
    hyb_rv_run(s->rvx_ring, SY_FAR(fx_bytes)(s, q), mode, l, r, dry, wet, gin);   /* (in RAM too: RVR) */
}

/* the phaser (fx.json phaser): 1-6 second-order allpasses of a low Q (0.29: the notches of 2 sections lie 12.6:1
 * apart), the notches at 1.12 x the cutoff map of the frequency (48 -> 389 Hz), swept upwards in cutoff steps
 * (0.6 per depth step), the LFO starting at the top; dry and wet crossfade at equal power, equal at 64 (+1.5 dB).
 * ASSUMPTION: feedback and spread laws */
#ifndef PH_Q
#define PH_Q 0.287f                     /* (unused: the Q follows B 90 below) */
#endif
#ifndef PH_F0
#define PH_F0 849.f
#endif
#ifndef PH_FB
#define PH_FB 0.9375f
#endif
#ifndef PH_F
#define PH_F 1.136f
#endif
SY_FXR static void phaser(sy_synth *s, float *l, float *r)
{
    int n = (s->patch[PB + 84] > 5 ? 5 : s->patch[PB + 84]) + 1, i, k, c;
    const float *P = s->fxv + FB_PH;   /* (B 85-90 with the matrix's offsets: fx_vals) */
    float v = P[0], m = v <= 64.f ? v / 128.f : 0.5f + (v - 64.f) / 126.f, hz = sy_tab(s, T_CH_HZ, P[1]);
    float dry, wet, q;
    float dep = 0.6f * P[2], fq = P[3];
    float fb = PH_FB * (P[4] - 64.f) / 64.f   /* the loop gain read from the complex response */, spread = 0.25f * P[5] / 127.f, cw[2], al[2];
    (void)m;
    v += sy_maxf(0.f, v - 126.f);        /* (the chorus's crossfade, 127 as 128: pa, 1.0.29) */
    if (v <= 64.f) { float q = v / 64.f; dry = 1.f - 0.2929f * q; wet = 0.7071f * q; }
    else { float q = (128.f - v) / 64.f; wet = 1.f - 0.2929f * q; dry = 0.7071f * q; }
    {   /* B 90 (spread) sets the allpasses' Q, both sides alike: 2.832, 1.910, 1.339, 0.949, 0.794, 0.665, 0.497, 0.372,
         * 0.288 at 0, 16 .. 112, 127 (pa, 1.0.29: the complex response of 499 harmonics, fitted within 0.001), a line in
         * octaves between */
        static const float LQ[9] = {1.5018f, 0.9335f, 0.4208f, -0.0750f, -0.3324f, -0.5879f, -1.0090f, -1.4282f, -1.7954f};
        float x = P[5] * (1.f / 16.f);
        int j = x >= 7.f ? 7 : (int)x;
        float fr = sy_minf(x - (float)j, 15.f / 16.f) * (j == 7 ? 16.f / 15.f : 1.f);
        q = sy_exp2(LQ[j] + fr * (LQ[j + 1] - LQ[j]));
    }
    if (PH_HOLD == 0 || s->part_snd) {  /* the LFO holds while the part is silent: it neither runs from the load
                                         * nor restarts at a note (read on the notch's track: a note after 20, 200 or
                                         * 450 blocks starts at the same point; one after 0.8 s of silence continues
                                         * where the last left off; notes added to sounding ones do not move it) */
        s->ph_lfo += hz * s->bdt;
        s->ph_lfo -= (float)sy_floori(s->ph_lfo);
    }
    for (c = 0; c < 2; c++) {
        /* Measured: the notch at 849 Hz x 2^((fq + 1 - 64) / 13.28) (static, read from the complex response);
         * the LFO sweeps it above the knob, from the knob up by depth/128 of the way to 127.3, a triangle (tracked on
         * noise); the right side 1.1095 x the left; B 90 (spread) has no effect */
        float u = sy_absf(1.f - 2.f * s->ph_lfo);  /* a triangle (the notch moves at a constant rate in octaves) */
        float st = fq + 1.f + P[2] * (1.f / 128.f) * (127.3f - fq) * u;   /* (no cap: 0.47 fs below) */
        float f = sy_minf(PH_F0 * sy_exp2((st - 64.f) * (1.f / 13.28f)) * (c ? 1.1095f : 1.f), 0.47f * s->fs), w = f * s->ifs;
        (void)dep; (void)spread;
        cw[c] = sy_cos2pi(w);
        al[c] = sy_sin2pi(w) * (1.f / (2.f * q));
    }
    for (c = 0; c < 2; c++) {
        float *x = c ? r : l, *z = s->ph_ap[c], ia = 1.f / (1.f + al[c]);
        float b0 = (1.f - al[c]) * ia, b1 = -2.f * cw[c] * ia;   /* allpass: b2 = 1, a1 = b1, a2 = b0 */
        /* the stages' states in registers over the block (the same stages, the same order: transposed direct form II) */
        float z0 = z[0], z1 = z[1], z2 = z[2], z3 = z[3], z4 = z[4], z5 = z[5], z6 = z[6], z7 = z[7], z8 = z[8], z9 = z[9],
              z10 = z[10], z11 = z[11], fbv = s->ph_fb[c];
#define PH_STAGE(K, ZA, ZB) if (n > K) { float o = b0 * y + ZA; ZA = b1 * y - b1 * o + ZB; ZB = y - b0 * o; y = o; }
        for (i = 0; i < SY_BLOCK; i++) {
            float y = x[i] + fb * fbv;
            PH_STAGE(0, z0, z1)
            PH_STAGE(1, z2, z3)
            PH_STAGE(2, z4, z5)
            PH_STAGE(3, z6, z7)
            PH_STAGE(4, z8, z9)
            PH_STAGE(5, z10, z11)
            fbv = y;
            x[i] = dry * x[i] + wet * y;
        }
#undef PH_STAGE
        z[0] = z0; z[1] = z1; z[2] = z2; z[3] = z3; z[4] = z4; z[5] = z5; z[6] = z6; z[7] = z7; z[8] = z8; z[9] = z9;
        z[10] = z10; z[11] = z11; s->ph_fb[c] = fbv;
    }
    (void)k;
}

/* the EQ (fx.json eq_etc, open.json fx_more): analog-style bands, bilinear with the corner prewarped. Shelves of first
 * order, a boost 1 + (G - 1) x low pass (high pass) at a fixed corner, a cut its inverse; the mid band 1 + (G - 1) x band pass, so
 * its width grows with the gain. Recomputed when a value changes. (0.91: the coefficients' code in the flash, eq_coefs:
 * it runs when an EQ byte changes; the RAM it took, ~1.7 KB, holds the effects' ramp dispatch) */
#define EQ_COLD SY_COLD static __attribute__((noinline))
EQ_COLD float eq_x2(float x) { return FEXP2(x); }   /* (the EQ's exp2 and log2 out of line: each inlined copy costs
                                         * ~100 B of flash; the same operations) */
EQ_COLD float eq_l2(float x) { return FLOG2(x); }
EQ_COLD void bilin(float *c, float fs, float hz, const float *B, const float *A)   /* B, A: s^2, s, 1 (s / w0) */
{
    float K = 1.f / FTANPI(sy_minf(hz, 0.495f * fs) / fs), K2 = K * K;   /* (0.495: the high shelf's and the mid
                                         * band's top corners, below; 0.45 before) */
    float b0 = B[0] * K2 + B[1] * K + B[2], b1 = 2.f * (B[2] - B[0] * K2), b2 = B[0] * K2 - B[1] * K + B[2];
    float a0 = A[0] * K2 + A[1] * K + A[2], a1 = 2.f * (A[2] - A[0] * K2), a2 = A[0] * K2 - A[1] * K + A[2];
    if (B[0] == 0.f && A[0] == 0.f) {   /* first order (the shelves, the boost): a first-order section. As a biquad it had
                                         * a pole and a zero at z = -1 that cancel: that mode is never damped, and what
                                         * the rounding puts on it (a hot signal, a change of the coefficients) stayed
                                         * as a tone at fs/2 until the next power-on. The same response */
        float d0 = A[1] * K + A[2];
        c[0] = (B[1] * K + B[2]) / d0; c[1] = (B[2] - B[1] * K) / d0; c[2] = 0.f;
        c[3] = (A[2] - A[1] * K) / d0; c[4] = 0.f;
        return;
    }
    c[0] = b0 / a0; c[1] = b1 / a0; c[2] = b2 / a0; c[3] = a1 / a0; c[4] = a2 / a0;
}

EQ_COLD void band(float *c, int type, float fs, float hz, float db, float q, float e)   /* 0 low shelf, 1 peak, 2 high
                                         * shelf; e: eq_dry's share added to the dry path */
{
    float G = eq_x2(0.166096405f * db), B[3] = {0.f, 1.f, 1.f}, A[3] = {0.f, 1.f, 1.f};
    if (type == 1) { B[0] = A[0] = 1.f; B[1] = G / q; A[1] = 1.f / q; }
    else if (type == 0) { if (G >= 1.f) B[2] = G; else A[2] = 1.f / G; }   /* boost: 1 + (G - 1) LP, cut: its inverse */
    else {
        /* the high shelf, MEASURED (within 0.3 dB over the band): (G s + 1) / (s + 1), s normalized
         * and prewarped at its pole: a boost's at the corner (its zero at corner / G), a cut's at G x the corner (its
         * zero at the corner, which may lie above fs/2: B 46 = 127, 26 kHz); the pole kept below 0.4928 fs (23.1
         * kHz) by p / (1 + (p / 0.4928 fs)^16)^(1/16), applied from 0.7 of that (below it: within 0.003 dB, the
         * same coefficients as before). Before: the corner clamped at 0.45 fs, G reduced, a cut prewarped at its zero
         * (B 46 = 127, gain 10: -5.8 dB at 22.5 kHz instead of -13.4, -0.4 instead of -8.1 at 12 kHz) */
        const float cap = 0.4928f * fs;
        if (G < 1.f) hz *= G;
        if (hz > 0.7f * cap) {
            float x = hz / cap;
            x *= x; x *= x; x *= x; x *= x;
            hz /= eq_x2(eq_l2(1.f + x) * (1.f / 16.f));
        }
        B[1] = G;
    }
    B[0] += e * A[0]; B[1] += e * A[1]; B[2] += e * A[2];
    bilin(c, fs, hz, B, A);
}

typedef struct { float x, y; } pt_t;

/* the mid band's Q per B 94 (MEASURED: the reference's response fitted at every 8th value, boost and
 * cut alike within 4 %; 0.33 .. 2.73 before, 5-15 % wider below 112) */
static const pt_t EQ_Q[] = {{0, 0.281f}, {16, 0.3675f}, {32, 0.491f}, {48, 0.6565f}, {64, 0.783f}, {80, 0.9355f},
    {96, 1.316f}, {112, 1.8725f}, {127, 2.688f}};

EQ_COLD float logint(const pt_t *p, int n, float x)
{
    int i;
    float f;
    if (x <= p[0].x) return p[0].y;
    if (x >= p[n - 1].x) return p[n - 1].y;
    for (i = 1; i < n - 1 && x > p[i].x; i++)
        ;
    f = (x - p[i - 1].x) / (p[i].x - p[i - 1].x);
    return eq_x2(eq_l2(p[i - 1].y) + f * (eq_l2(p[i].y) - eq_l2(p[i - 1].y)));
}

/* the boost (B 97 intensity, B 98 tune), MEASURED (a 9 x 9 grid of the reference's responses, each
 * fitted exactly by this form): H = (A s + D) / (s + 1), bilinear at the corner 99.28 Hz x 2^(t / 24) (100 Hz .. 4
 * kHz); the high frequencies' gain A falls by i x 0.00098 x u dB, the low frequencies' D rises by
 * i x (0.07781 - 0.000615 u) dB, at most 6.02 dB (x 2), u = max(0, t - 24.46); i, t the intensity and the tune, 127
 * counting as 128. Within 0.06 dB of the fit at every grid point (before: per-tune tables, up to 2.9 dB off at
 * high intensities) */
EQ_COLD void boost_band(float *c, float fs, int iv, int tv)
{
    const float t = (float)(tv + (tv == 127)), i = (float)(iv + (iv == 127)), u = sy_maxf(0.f, t - 24.46f);
    float B[3] = {0.f, eq_x2(0.166096405f * -i * 0.00097979f * u), eq_x2(0.166096405f * sy_minf(6.016f, i * (0.077808f - 0.0006154f * u)))};
    float D[3] = {0.f, 1.f, 1.f};
    bilin(c, fs, 99.28f * eq_x2(t * (1.f / 24.005f)), B, D);
}

EQ_COLD float eq_db(int v)             /* a band's gain: MEASURED 0.2505 dB a step, 127 counting as 128 (-16.0 .. +16.05
                                         * dB; 0.254 before: 0 was -16.3) */
{
    return (float)(v + (v == 127) - 64) * 0.2505f;
}
#ifndef EQ_DRY
#define EQ_DRY 1
#endif
/* CLEANER: a band's gain 89-126 also lifts the dry path (measured, black box: bass/eqsweep2.py, shelf.py, eqmodel.py;
 * PROVENANCE 11): a parabola over each 8 values from 88, 0 at 88, 96, .., 120 and 127 (the last 7 wide), its top
 * EQ_DRY_A dB in the far band (the same for the low, mid and high band, at every frequency and Q; H + e fits within
 * 0.06 dB rms, (1 + e) H 0.09-0.14); below 89 none */
EQ_COLD float eq_dry(int v)
{
    static const float EQ_DRY_A[5] = {0.375f, 0.275f, 0.22f, 0.185f, 0.165f};
    float t;
    int k;
    if (!EQ_DRY || v <= 88 || v >= 127) return 0.f;
    k = (v - 89) >> 3;
    t = (float)(v - 88 - 8 * k) / (k == 4 ? 7.f : 8.f);
    return eq_x2(0.166096405f * EQ_DRY_A[k] * 4.f * t * (1.f - t)) - 1.f;
}
EQ_COLD void eq_coefs(sy_synth *s)     /* (flash: when a value changed) the bands from eq_key: B 92, 93, 94, 95, 96, 45,
                                         * 46, 97, 98 as they are now (eq_glide) */
{
    const uint8_t *p = s->eq_key;
    const float f = (float)p[1];
    band(s->eq_c[0], 0, s->fs, 26.3f * eq_x2((float)p[5] / 32.f), eq_db(p[3]), 0.f, eq_dry(p[3]));
    /* the mid band's centre: MEASURED 1 kHz x 2^((f - 72) / 12) (within 0.2 % from 16 to 124; a table of 17 points
     * before, within 0.6 %), above 124 to 21.8 kHz at 127 (the fit of the prewarped section) */
    band(s->eq_c[1], 1, s->fs, 1000.f * eq_x2((sy_minf(f, 124.f) - 72.f) * (1.f / 12.f) + sy_maxf(0.f, f - 124.f) * 0.03786f),
         eq_db(p[0]), logint(EQ_Q, 9, (float)p[2]), eq_dry(p[0]));
    band(s->eq_c[2], 2, s->fs, 1670.f * eq_x2((float)p[6] / 32.f), eq_db(p[4]), 0.f, eq_dry(p[4]));
    boost_band(s->eq_c[3], s->fs, p[7], p[8]);
#ifdef SY_TI_CHR
    s->eq_on = (p[0] != 64 ? 2 : 0) | (p[3] != 64 ? 1 : 0) | (p[4] != 64 ? 4 : 0) | (p[7] && p[8] < 112 ? 8 : 0);   /* (112 and up: ti_chr's) */
#else
    s->eq_on = (p[0] != 64 ? 2 : 0) | (p[3] != 64 ? 1 : 0) | (p[4] != 64 ? 4 : 0) | (p[7] ? 8 : 0);
#endif
}
/* the EQ's values this block (flash: once a block): the patch's, the mid band's and the boost's with the matrix's
 * offsets (whole steps: fxv rounded). MEASURED (the mid gain, frequency and the boost by the matrix):
 * the EQ glides to a new value at 8 steps a block (2 dB a block for a gain: +16 dB in 8 blocks); ASSUMPTION the same
 * for every EQ byte and for a knob; a patch load (eq_key 255) takes the value at once. 1: a value moved */
#if SY_BLK_RAM2
#define EQG_ATTR SY_B2
#else
#define EQG_ATTR __attribute__((noinline))
#endif
static EQG_ATTR int eq_glide(sy_synth *s)
{
    static const uint8_t K[9] = {PB + 92, PB + 93, PB + 94, PB + 95, PB + 96, PB + 45, PB + 46, PB + 97, PB + 98};
    static const int8_t V[9] = {FB_EQ, FB_EQ + 1, FB_EQ + 2, 0, 0, 0, 0, FB_BINT, FB_BTUNE};   /* (fxv's place, 0 none) */
    int k, changed = 0;
    NO_UNROLL for (k = 0; k < 9; k++) {
        const int t = V[k] && s->fx_mod ? (int)(s->fxv[V[k]] + 0.5f) : s->patch[K[k]], c = s->eq_key[k];
        if (c == t) continue;
        s->eq_key[k] = (uint8_t)(c == 255 || (c - t <= 8 && t - c <= 8) ? t : c + (t > c ? 8 : -8));
        changed = 1;
    }
    return changed;
}
#ifdef SY_TI_CHR
/* The bigger model's Character types 1 to 6 (C26: Vintage 1, 2, 3, Pad, Lead, Bass). MEASURED (ch1: a saw through
 * each at four intensities and four tunes, docs/s3-port.md): each is one fixed response, the same at every intensity
 * and tune (3 is none), where type 0 is the classic boost. Played as three of the EQ's sections and a gain, fitted
 * to the saw's lines. The loader's bytes: at ti_chr. */
static const float TI_CHR[6][8] = {   /* types 1 to 6: the low shelf's corner (Hz) and dB, the peak's centre, dB and Q, the high shelf's corner and dB, the gain (dB) */
    {2048.0f, 12.94f, 7586.0f, 15.00f, 1.266f, 18820.3f, -16.19f, -12.00f},
    {114.6f, -4.05f, 7812.7f, 4.82f, 0.650f, 18820.3f, -20.58f, 2.11f},
    {0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f},
    {714.8f, -3.52f, 10164.4f, 5.22f, 0.682f, 18820.3f, -6.81f, 1.00f},
    {354.3f, 5.78f, 5614.1f, 15.00f, 1.449f, 18820.3f, -14.76f, -4.61f},
    {41.0f, -18.00f, 5855.2f, -4.00f, 0.273f, 3136.4f, -4.71f, 5.10f}};
EQ_COLD void ti_chr_coefs(sy_synth *s, int t)
{
    const float *p = TI_CHR[t - 1];
    const float g = eq_x2(0.166096405f * p[7]);
    band(s->chr_c[0], 0, s->fs, p[0], p[1], 0.f, 0.f);
    band(s->chr_c[1], 1, s->fs, p[2], p[3], p[4], 0.f);
    band(s->chr_c[2], 2, s->fs, p[5], p[6], 0.f, 0.f);
    s->chr_c[0][0] *= g; s->chr_c[0][1] *= g; s->chr_c[0][2] *= g;
}
/* Character type 7, the stereo widener. MEASURED (ch1, the working folder's tests/an_wid.py: from the two sides of
 * one note, right / left at each of the saw's lines): left = x + A x, right = x - A x, with A a filtered copy whose size
 * is the intensity / 127 and whose pattern moves up an octave for every 97 steps of the tune (0.0103 octave a
 * step, from the tune 32). A itself at intensity 127 and tune 32, fitted as a ratio of polynomials of the sixth
 * order to its size and phase at 114 lines up to 7.5 kHz (0.026 rms of up to 1.8; fit_wid3.py), is played as three
 * two-pole sections side by side (s in units of 600 Hz): */
static const float TI_WID[3][4] = {{1.47962f, 0.25765f, 0.33424f, 0.07326f}, {2.05905f, -4.00782f, 1.43678f, 1.20751f},
                                   {-7.94378f, -3.54221f, 3.48907f, 11.40613f}};   /* (b1 s + b0) / (s^2 + a1 s + a0) */
EQ_COLD void ti_wid_coefs(sy_synth *s, int tune)
{
    const float hz = 600.f * eq_x2(((float)tune - 32.f) * 0.0103f);
    int k;
    for (k = 0; k < 3; k++) {
        const float B[3] = {0.f, TI_WID[k][0], TI_WID[k][1]}, A[3] = {1.f, TI_WID[k][2], TI_WID[k][3]};
        bilin(s->chr_c[k], s->fs, hz, B, A);
    }
}
/* Character type 8, the speaker cabinet. MEASURED (1.0.29, set tr: a dry saw, seven intensities x nine tunes, 600 lines, 0.1 to
 * 0.3 dB): two two-pole band passes side by side, Q 0.69: one at 120 Hz with the gain 3 - 2 x intensity, one that the tune
 * moves, 1 + 2 x intensity; nothing of the input itself, at intensity 0 as well. (Before: the EQ's sections from a table, 1 to
 * 6 dB off.) */
static const float TI_CABF[9] = {2045.f, 2443.f, 2916.f, 3485.f, 4166.f, 5018.f, 6062.f, 7380.f, 8960.f};   /* Hz at the tunes 0, 16, .. 112, 127 */
EQ_COLD void ti_cab_coefs(sy_synth *s, int tu, int a)
{
    const int k = tu >= 112 ? 7 : tu >> 4;
    const float w = k == 7 ? (float)(tu - 112) * (1.f / 15.f) : (float)(tu & 15) * (1.f / 16.f), i = (float)a * (2.f / 127.f);
    const float fh = TI_CABF[k] * eq_x2(w * sy_log2(TI_CABF[k + 1] / TI_CABF[k]));
    int n;
    for (n = 0; n < 2; n++) {
        const float B[3] = {0.f, (n ? 1.f + i : 3.f - i) * (1.f / 0.69f), 0.f}, A[3] = {1.f, 1.f / 0.69f, 1.f};
        bilin(s->chr_c[n], s->fs, n ? fh : 120.f, B, A);
    }
}
/* (the loader's bytes: B 98 = 121 .. 125 the cabinet, its tune the nearest of five, its intensity in B 97;
 * B 98 = 112 with the type 1 .. 6 in B 97; B 98 = 113 .. 120 the widener, its tune in eight
 * steps, its intensity in B 97; the boost itself keeps a tune up to 111) */
SY_FXR static void ti_chr(sy_synth *s, float *l, float *r)
{
    const int v = s->patch[PB + 98], a = s->patch[PB + 97] > 127 ? 127 : s->patch[PB + 97];
    const int t = v == 112 && a >= 1 && a <= 6 && a != 3 ? a : v >= 113 && v <= 125 && a ? v : 0;
    int i, c, k;
    const int tu = s->patch[8] & 127;       /* (1.0.29: the tune of 7 and 8 whole, in A 8) */
    if (t != s->chr_key || (t >= 113 && (a != s->chr_key2 || tu != s->chr_key3))) {
        s->chr_key = (uint8_t)t; s->chr_key2 = (uint8_t)a; s->chr_key3 = (uint8_t)tu;
        for (c = 0; c < 2; c++) for (k = 0; k < 3; k++) s->chr_z[c][k][0] = s->chr_z[c][k][1] = 0.f;
        if (t >= 121) SY_FAR(ti_cab_coefs)(s, tu, a);
        else if (t >= 113) SY_FAR(ti_wid_coefs)(s, tu);
        else if (t) SY_FAR(ti_chr_coefs)(s, t);
    }
    if (!t) return;
    if (t >= 113 && t <= 120) {         /* the widener: the three sections on the middle of the two sides, side by side */
        const float g = (float)a * (1.f / 127.f);
        float (*z)[2] = s->chr_z[0];
        for (i = 0; i < SY_BLOCK; i++) {
            const float m = 0.5f * (l[i] + r[i]);
            float sd = 0.f;
            for (k = 0; k < 3; k++) {
                const float *q = s->chr_c[k];
                const float y = q[0] * m + z[k][0];
                z[k][0] = q[1] * m - q[3] * y + z[k][1];
                z[k][1] = q[2] * m - q[4] * y;
                sd += y;
            }
            l[i] += g * sd; r[i] -= g * sd;
        }
        for (k = 0; k < 3; k++) { if (sy_absf(z[k][0]) < 1e-20f) z[k][0] = 0.f; if (sy_absf(z[k][1]) < 1e-20f) z[k][1] = 0.f; }
        return;
    }
    if (t >= 121) {                     /* the cabinet: its two band passes side by side */
        for (c = 0; c < 2; c++) {
            float *x = c ? r : l, (*z)[2] = s->chr_z[c], a0 = z[0][0], a1 = z[0][1], b0 = z[1][0], b1 = z[1][1];
            const float *p = s->chr_c[0], *q = s->chr_c[1];
            for (i = 0; i < SY_BLOCK; i++) {
                const float xi = x[i], u = p[0] * xi + a0, v2 = q[0] * xi + b0;
                a0 = p[1] * xi - p[3] * u + a1; a1 = p[2] * xi - p[4] * u;
                b0 = q[1] * xi - q[3] * v2 + b1; b1 = q[2] * xi - q[4] * v2;
                x[i] = u + v2;
            }
            z[0][0] = sy_absf(a0) < 1e-20f ? 0.f : a0; z[0][1] = sy_absf(a1) < 1e-20f ? 0.f : a1;
            z[1][0] = sy_absf(b0) < 1e-20f ? 0.f : b0; z[1][1] = sy_absf(b1) < 1e-20f ? 0.f : b1;
        }
        return;
    }
    for (k = 0; k < 3; k++) {
        const float *q = s->chr_c[k];
        for (c = 0; c < 2; c++) {
            float *x = c ? r : l, z0 = s->chr_z[c][k][0], z1 = s->chr_z[c][k][1];
            for (i = 0; i < SY_BLOCK; i++) {    /* transposed direct form II, as the EQ's */
                float xi = x[i], y = q[0] * xi + z0;
                z0 = q[1] * xi - q[3] * y + z1;
                z1 = q[2] * xi - q[4] * y;
                x[i] = y;
            }
            if (sy_absf(z0) < 1e-20f) z0 = 0.f;
            if (sy_absf(z1) < 1e-20f) z1 = 0.f;
            s->chr_z[c][k][0] = z0; s->chr_z[c][k][1] = z1;
        }
    }
}
#endif
#ifndef EQ_LR
#define EQ_LR 1                         /* (InfeKTIr 1.0.29, from InfeKt-FM1 1.27.33) both sides of a band in one loop, bit-identical */
#endif
SY_FXR static void eq(sy_synth *s, float *l, float *r)
{
    int i, c, k;
    if (SY_FAR(eq_glide)(s)) SY_FAR(eq_coefs)(s);
    for (k = 0; k < 4; k++) {
        static const uint8_t BIT[4] = {1, 2, 4, 8};
        const float *q = s->eq_c[k];
        if (!(s->eq_on & BIT[k])) continue;
#if EQ_LR
        {   /* (1.27.33) both sides in one pass: each side's operations as before, in its own order (the same bits);
             * the coefficients loaded once, one loop's overhead */
            float a0 = s->eq_z[0][k][0], a1 = s->eq_z[0][k][1], b0 = s->eq_z[1][k][0], b1 = s->eq_z[1][k][1];
            const float q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3], q4 = q[4];
            (void)c;
            for (i = 0; i < SY_BLOCK; i++) {    /* transposed direct form II */
                float xi = l[i], y = q0 * xi + a0;
                a0 = q1 * xi - q3 * y + a1;
                a1 = q2 * xi - q4 * y;
                l[i] = y;
                xi = r[i]; y = q0 * xi + b0;
                b0 = q1 * xi - q3 * y + b1;
                b1 = q2 * xi - q4 * y;
                r[i] = y;
            }
            s->eq_z[0][k][0] = a0; s->eq_z[0][k][1] = a1; s->eq_z[1][k][0] = b0; s->eq_z[1][k][1] = b1;
        }
#else
        for (c = 0; c < 2; c++) {
            float *x = c ? r : l, z0 = s->eq_z[c][k][0], z1 = s->eq_z[c][k][1];   /* (the states in registers) */
            float q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3], q4 = q[4];
            for (i = 0; i < SY_BLOCK; i++) {    /* transposed direct form II */
                float xi = x[i], y = q0 * xi + z0;
                z0 = q1 * xi - q3 * y + z1;
                z1 = q2 * xi - q4 * y;
                x[i] = y;
            }
            s->eq_z[c][k][0] = z0; s->eq_z[c][k][1] = z1;
        }
#endif
    }
}

/* the distortion (B 100 type 1-11, B 101 intensity; addendum-1.md, dist.json): before the delay (ASSUMPTION: also
 * before the chorus). Every law below is read from dist.json; all values before the part's route (-0.857) */

/* (1.18C37) FX_DIST_FLASH: the distortion's code in the flash, its 2.4 KB of RAM code freed for code run once a block
 * (sy_int.h SY_BLK_RAM2): a type's loop runs 128 samples a block on both sides and stays in the flash's cache as the
 * other per-sample loops there do (the device's benchmark: warm loops as fast from the flash as from RAM), its few
 * set-up lines a block are what it costs; a patch without it calls nothing (the type tested here). The same code
 * (bit-identical). 0: in RAM, as 1.18C36 */
#ifndef FX_DIST_FLASH
#define FX_DIST_FLASH 1
#endif
#if FX_DIST_FLASH && defined(SY_FX_RAM)
#define SY_DISTR static __attribute__((noinline))
#ifdef SY_TI_DS
#define DIST_HAS(t) ((unsigned)((t) - 1) < 25u)   /* (the types played: the classic 11, the
                                         * bigger model's 12-25) */
#else
#define DIST_HAS(t) ((unsigned)((t) - 1) < 11u)
#endif
#define DIST_CALL(s, l, r) do { if (DIST_HAS((s)->patch[PB + 100])) SY_FAR(distortion)(s, l, r); } while (0)
#define DIST_FAR(fn) SY_FAR(fn)         /* (its calls into the RAM code: far) */
#else
#define SY_DISTR SY_FXR static
#define DIST_CALL(s, l, r) distortion(s, l, r)
#define DIST_FAR(fn) fn
#endif
/* the rate reducer's (type 9) phase step a frame for the intensity it; inlined into distortion and, for the effects
 * at rest, sy_fx_rest_step (the same expression: the same phase to the bit) */
static inline __attribute__((always_inline)) float ds_r9_inc(const sy_synth *s, float it)
{
    static const float R9_Q[4] = {1.f, 0.84089642f, 0.70710678f, 0.59460356f};   /* 2^(-j / 4) */
    float q = sy_clampf(it, 0.f, 127.f), inc;
    if (q <= 1.f) inc = 1.f;
    else if (q <= 2.f) inc = 1.f - (q - 1.f) * (1.f - 0.4810875f);
    else if (q <= 1.f + 127.f / 22.f) inc = 0.4810875f + (q - 2.f) * (0.35355339f - 0.4810875f) / (127.f / 22.f - 1.f);
    else {
        float u = (q - 1.f) * (22.f / 127.f), w, va, vb;
        int k = (int)u;
        w = u - (float)k;
        va = k == 1 ? 0.35355339f : k == 8 ? 0.088725f : R9_Q[k & 3] * 0.35355339f / (float)(1 << (k >> 2));
        vb = k + 1 == 8 ? 0.088725f : R9_Q[(k + 1) & 3] * 0.35355339f / (float)(1 << ((k + 1) >> 2));
        inc = va + w * (vb - va);
    }
    inc *= REF_FS * s->ifs;
    return inc;
}
#ifdef SY_TI_DS
static const float TI_OD[5][9][3] = {   /* types 20 .. 24 at the intensities 0, 16, .., 112, 127: log2 of the drive, of the output, of the shelf's zero (Hz) */
    {{-3.44f, 1.16f, 6.05f}, {-1.91f, -0.34f, 6.05f}, {0.01f, -1.84f, 6.05f}, {1.74f, -2.88f, 6.05f}, {3.25f, -3.42f, 6.05f}, {4.65f, -3.56f, 6.05f}, {6.32f, -3.70f, 6.05f}, {8.25f, -3.68f, 6.05f}, {9.68f, -3.66f, 6.05f}},
    {{-2.17f, 1.20f, 6.94f}, {-0.64f, -0.50f, 6.49f}, {1.22f, -2.21f, 6.04f}, {1.03f, -2.82f, 4.41f}, {1.09f, -3.44f, 2.79f}, {3.14f, -3.57f, 3.30f}, {5.21f, -3.70f, 3.81f}, {6.71f, -3.67f, 4.32f}, {7.56f, -3.64f, 4.80f}},
    {{-2.71f, 1.60f, 6.43f}, {-1.30f, 0.22f, 6.43f}, {0.44f, -1.15f, 6.43f}, {2.15f, -2.19f, 6.43f}, {3.77f, -2.79f, 6.43f}, {5.15f, -2.94f, 6.43f}, {6.94f, -3.09f, 6.43f}, {8.62f, -3.09f, 6.43f}, {10.36f, -3.09f, 6.43f}},
    {{-8.52f, 1.39f, 1.00f}, {-6.99f, -0.10f, 1.00f}, {-5.19f, -1.59f, 1.00f}, {-3.58f, -2.53f, 1.00f}, {-1.92f, -3.18f, 1.00f}, {-0.40f, -3.36f, 1.00f}, {1.41f, -3.53f, 1.00f}, {3.08f, -3.53f, 1.00f}, {4.63f, -3.54f, 1.00f}},
    {{-4.48f, 1.18f, 5.93f}, {-4.99f, -0.22f, 3.90f}, {-5.65f, -1.63f, 1.86f}, {-3.74f, -2.68f, 1.97f}, {-1.80f, -3.34f, 2.08f}, {-0.30f, -3.50f, 2.47f}, {1.31f, -3.65f, 2.86f}, {4.13f, -3.67f, 3.25f}, {5.62f, -3.68f, 3.62f}}};
static const float TI_ODF[5][4] = {{1065.1f, 5588.3f, 3731.1f, 40.3f}, {231.1f, 2119.0f, 0.0f, 26.2f}, {847.6f, 0.0f, 20442.5f, 14.4f}, {464.1f, 155.7f, 14861.7f, 12.6f}, {1089.5f, 5940.9f, 9876.2f, 32.5f}};   /* the shelf's pole, a low pass before the curve, one after it (0 none), a high pass at the end (Hz) */
static const float TI_OD_POST[2][2] = {{354.2f, 145.2f}, {603.2f, 283.4f}};   /* types 22, 23: the filter after the clip, (1 + s / zero) / (1 + s / pole): the zero, the pole, Hz */
#endif
#ifndef TI_DS_K
#define TI_DS_K 0.1576f                   /* (a plain oscillator's peak here) */
#endif
#ifdef SY_TI_DMIX
/* (1.0.29) what the bigger model's distortion does after its shaper, before its mix. The loader's bytes: A 3 its High Cut
 * (C71), A 4 its Tone (C74, less 64: 0 the middle). MEASURED, a saw (sets fm, hc, tn):
 *   the High Cut, all types but 8 .. 11, 18, 19: two poles, flat before their corner, 845 Hz x 2^((127 - v) / 24.1);
 *   (1.0.29: the types' own filters and curves: distortion()) the Tone of 20 and 24: a shelf down, its zero fixed, its pole by the tone at 0, 16, 32, 48, from 64 on nothing (0.1 dB);
 *   of 22 and 23: from a low pass (0) over to a high pass (127), 0.6 and 0.9 dB rms;
 *   a top of their own: 25 one pole at 4300 Hz; 21 one, 20 two, 23 one (with its level), by the intensity (read at 0, 50,
 *   100: between them a line in log2, OWN).
 * Its Treble Booster (C70, in A 6): ti_dpre */
static float ti_dt[2][2][11];            /* (part, side: the states) */
#ifdef HYB_MULTI
#define TI_DT(s) ti_dt[(s)->pidx ? 1 : 0]
#else
#define TI_DT(s) ti_dt[0]
#endif
SY_DISTR float ti_dg(const sy_synth *s, float hz) { const float u = 0.5f * sy_minf(hz * s->ifs, 0.45f); return sy_sin2pi(u) / sy_sin2pi(u + 0.25f); }   /* tan */
SY_DISTR void ti_d1(float *x, float *st, float g, float cl, float ch)   /* one pole: cl x its low pass + ch x its high pass */
{
    const float k = g / (1.f + g);
    float z = *st;
    int i;
    for (i = 0; i < SY_BLOCK; i++) { const float v = (x[i] - z) * k, lo = z + v; z = lo + v; x[i] = cl * lo + ch * (x[i] - lo); }
    *st = z;
}
/* (1.0.29) the Treble Booster, before the shaper of the types 1 .. 7 and 12 .. 17 (the others: nothing). MEASURED (set tr: a dry
 * saw through a type at rest, 16 values, 400 lines, 0.00 to 0.02 dB): (1 + s / 82.3 Hz) / (1 + s / pole), an eighth of a dB a
 * step down at the bottom and as much up at the top */
SY_DISTR void ti_dpre(sy_synth *s, float *l, float *r)
{
    const int t = s->patch[PB + 100], v = s->patch[6] & 127;
    if (!v || t < 1 || t > 17 || (t > 7 && t < 12)) return;
    {
        const float up = FDB2LIN(0.1255f * (float)v), g = ti_dg(s, 82.35f * up * up);
        ti_d1(l, &TI_DT(s)[0][6], g, 1.f / up, up); ti_d1(r, &TI_DT(s)[1][6], g, 1.f / up, up);
    }
}
SY_DISTR void ti_dpost(sy_synth *s, float *l, float *r)
{
    static const float TP[2][5] = {{438.f, 619.f, 780.f, 1103.f, 3501.f}, {414.f, 697.f, 2660.f, 3584.f, 11081.f}};   /* 20, 24: the poles, the zero */
    static const float TB[2][3] = {{298.8f, 1003.4f, 1.271f}, {519.8f, 1304.3f, 1.366f}};   /* 22, 23: the low pass, the high pass, its gain */
    const int t = s->patch[PB + 100], hc = s->patch[3] & 127, tn = (s->patch[4] ^ 64) & 127;
    int c, i;
    for (c = 0; c < 2; c++) {
        float *x = c ? r : l, *z = TI_DT(s)[c];
        if ((t == 20 || t == 24) && tn < 64) {
            const float *q = TP[t == 24], w = (float)(tn & 15) * (1.f / 16.f);
            const float f = q[tn >> 4] * sy_exp2(w * sy_log2(q[(tn >> 4) + 1] / q[tn >> 4])), g = ti_dg(s, f);
            ti_d1(x, z, g, 1.f, g / ti_dg(s, q[4]));
        } else if (t == 22 || t == 23) {
            const float *q = TB[t - 22], w = (float)tn * (1.f / 127.f), ga = ti_dg(s, q[0]), gb = ti_dg(s, q[1]);
            const float ka = ga / (1.f + ga), kb = gb / (1.f + gb), a = 1.75f - 1.4883f * w, b = q[2] * 0.50394f * sy_maxf(0.f, (float)(tn - 23) * (1.f / 41.f));   /* (at 64: 1 and the gain there) */
            float za = z[0], zb = z[1];
            for (i = 0; i < SY_BLOCK; i++) {
                const float v = (x[i] - za) * ka, lo = za + v, u = (x[i] - zb) * kb, lb = zb + u;
                za = lo + v; zb = lb + u; x[i] = a * lo + b * (x[i] - lb);
            }
            z[0] = za; z[1] = zb;
        }
        if (t == 25) ti_d1(x, z + 2, ti_dg(s, 4300.f), 1.f, 0.f);
        if (hc && !(t >= 8 && t <= 11) && t != 18 && t != 19) {
            const float g = ti_dg(s, 845.f * sy_exp2((127.f - (float)hc) * (1.f / 24.1f))), a = 1.f / (1.f + g * (g + 1.41421356f));
            float p = z[4], q = z[5];
            for (i = 0; i < SY_BLOCK; i++) {
                const float b = a * (p + g * (x[i] - q)), y = q + g * b;
                p = 2.f * b - p; q = 2.f * y - q; x[i] = y;
            }
            z[4] = p; z[5] = q;
        }
    }
}
#endif
#ifdef SY_TI_DMIX
#define TI_POST_NEW 1
#else
#define TI_POST_NEW 0
#endif
SY_DISTR void distortion(sy_synth *s, float *l, float *r)
{
    int t = s->patch[PB + 100], i, c;
    float it = s->fxv[FB_DIST], q = it * (1.f / 127.f);   /* (B 101 with the matrix's offset: fx_vals) */
#ifdef SY_TI_DS
    if (t == 25) t = 12;                            /* (MEASURED, ds1: 25 is 12 again) */
    if (!DIST_HAS(t)) return;
#else
    if (t < 1 || t > 11) return;
#endif
    for (c = 0; c < 2; c++) {
        float *x = c ? r : l;
        switch (t) {
#ifdef SY_TI_DS
        /* The bigger model's clip and folds (MEASURED, ds1: a sine through each at six intensities): the signal
         * times a drive g, through the type's curve, whose limit is a plain oscillator's peak (TI_DS_K here), times
         * an output scale: the drive 0.52 at 24, 2.05 at 48, 11.6 at 72, 60 at 96 (between them along its logarithm),
         * the scale such that a small signal comes out as it went in at 0, 1.1 times at 24, and the limit at a half
         * from 96. 12: a soft clip; 13: a sine fold that holds
         * after one and a half turns; 14: the same of a triangle; 15, 16, 17: a sine, triangle and saw folding on. */
        case 12: case 13: case 14: case 15: case 16: case 17: {
            static const float LG[6] = {-3.32f, -0.94f, 1.04f, 3.54f, 5.91f, 7.64f};   /* log2 of the drive at 0, 24, .., 96, 127 */
            static const float LL[6] = {0.f, 0.13f, 1.02f, 2.67f, 4.91f, 6.64f};       /* and of the gain of a small signal */
            const int k = it >= 96.f ? 4 : (int)(it * (1.f / 24.f));
            const float w = k == 4 ? (it - 96.f) * (1.f / 31.f) : it * (1.f / 24.f) - (float)k;
            const float g = sy_exp2(LG[k] + w * (LG[k + 1] - LG[k])), cs = sy_exp2(LL[k] + w * (LL[k + 1] - LL[k])) / g;
            const float gi = g * (1.f / TI_DS_K), go = cs * TI_DS_K;
            for (i = 0; i < SY_BLOCK; i++) {
                float v = gi * x[i], y, p;
                switch (t) {
                case 12: y = sy_tanh(v); break;
                case 13: if (sy_absf(v) >= 4.712389f) { y = v < 0.f ? 1.f : -1.f; break; }   /* fall through */
                case 15: p = v * 0.15915494f; p -= (float)(int)p; if (p < 0.f) p += 1.f; y = sy_sin2pi(p); break;
                case 14: if (sy_absf(v) >= 3.f) { y = v < 0.f ? 1.f : -1.f; break; }   /* fall through */
                case 16: p = (v + 1.f) * 0.25f; p -= (float)(int)p; if (p < 0.f) p += 1.f; y = 1.f - 2.f * sy_absf(2.f * p - 1.f); break;
                default: p = (v + 1.f) * 0.5f; p -= (float)(int)p; if (p < 0.f) p += 1.f; y = 2.f * p - 1.f; break;
                }
                x[i] = go * y;
            }
            break;
        }
        /* 20, 21, 24: a shelf before a soft clip (MEASURED, ds2 and ds3: a sine at seven notes and nine intensities;
         * docs/s3-port.md): the zero, the pole, the gain and the output's scale per intensity (TI_OD), between the
         * measured ones along a line. The shelf: the gain times (x - (1 - zero / pole) x the low pass at the pole). */
        case 19: {                                  /* a quantiser: the signal to the nearest step. MEASURED (ds3: the odd
                                                     * harmonics of a sine at eight intensities, the same at every note,
                                                     * fitted by the step alone, 0.0 to 1.6 dB rms but 3 dB at 64): the
                                                     * step, in a plain oscillator's peaks, 0.005, 0.019, 0.065, 0.18,
                                                     * 0.38, 0.62, 0.94 at 16, 32, 48, 80, 96, 112, 127 */
            static const float LQ[9] = {-12.f, -7.6f, -5.72f, -3.94f, -3.2f, -2.47f, -1.39f, -0.68f, -0.083f};
            const int k = it >= 112.f ? 7 : (int)(it * (1.f / 16.f));
            const float w = k == 7 ? (it - 112.f) * (1.f / 15.f) : it * (1.f / 16.f) - (float)k;
            const float q = TI_DS_K * sy_exp2(LQ[k] + w * (LQ[k + 1] - LQ[k])), iq = 1.f / q;
            for (i = 0; i < SY_BLOCK; i++) {
                const float v = x[i] * iq;
                x[i] = q * (float)(int)(v + (v < 0.f ? -0.5f : 0.5f));
            }
            break;
        }
        case 20: case 21: case 24: case 22: case 23: {   /* (1.0.29, MEASURED anew, sets od, vs: a quiet saw at nine intensities, a sine
                                                     * at thirteen notes and at twelve levels, all fitted at once, 0.1 to 1 dB: a shelf
                                                     * and a low pass, a curve, a low pass (and 22's and 23's Tone, ti_dpost); the
                                                     * intensity moves the drive and the output alone, in 21 and 24 the shelf's zero too.
                                                     * The curves: 20 .. 22 1 - e^-|v|, 23 and 24 a parabola, 2 v - v |v|, held from 1 on.
                                                     * Before: tanh, 2 to 9 dB off) */
            const float (*T)[3] = TI_OD[t - 20], *F = TI_ODF[t - 20];
            const int k = it >= 112.f ? 7 : (int)(it * (1.f / 16.f));
            const float w = k == 7 ? (it - 112.f) * (1.f / 15.f) : it * (1.f / 16.f) - (float)k;
            const float gi = sy_exp2(T[k][0] + w * (T[k + 1][0] - T[k][0])), go = sy_exp2(T[k][1] + w * (T[k + 1][1] - T[k][1]));
            const float pz = F[0] * sy_exp2(-(T[k][2] + w * (T[k + 1][2] - T[k][2])));   /* (pole / zero: the top's gain) */
            ti_d1(x, &TI_DT(s)[c][7], ti_dg(s, F[0]), gi, gi * pz);
            if (F[1] > 0.f) ti_d1(x, &TI_DT(s)[c][8], ti_dg(s, F[1]), 1.f, 0.f);
            if (t <= 22) for (i = 0; i < SY_BLOCK; i++) { const float v = x[i], e = go * (1.f - sy_exp2(-1.442695f * sy_absf(v))); x[i] = v < 0.f ? -e : e; }
            else for (i = 0; i < SY_BLOCK; i++) { const float v = x[i], a = sy_absf(v); x[i] = a >= 1.f ? (v < 0.f ? -go : go) : go * v * (2.f - a); }
            if (F[2] > 0.f) ti_d1(x, &TI_DT(s)[c][9], ti_dg(s, F[2]), 1.f, 0.f);
            break;
        }
#endif
        case 5: {                                   /* an exact hard clip, its slope and limit per intensity */
            int k = (int)sy_clampf(it + 0.5f, 0.f, 127.f);
            float g = SY_DIST5_G[k], lim = SY_DIST5_L[k];
            for (i = 0; i < SY_BLOCK; i++) x[i] = sy_clampf(g * x[i], -lim, lim);
            break;
        }
        case 1: case 2: case 3: case 4: {           /* the curves between the intensities 0, 16, .., 112, 127,
                                                     * blended linearly (sy_cln_d14.h, sy_d14_s) */
            int k = it >= 112.f ? 7 : (int)(it * (1.f / 16.f)), h;
            float w = k == 7 ? (it - 112.f) * (1.f / 15.f) : it * (1.f / 16.f) - (float)k;
            float ca[2], cb[2], ka[2], kb[2];
            const float *Sp[2];
            for (h = 0; h < 2; h++) {               /* (per half: the two nodes' scales, the blend folded in) */
                Sp[h] = CLN_D14_S[t - 1][h];
                ca[h] = (1.f - w) * CLN_D14_A[t - 1][h][k]; cb[h] = w * CLN_D14_A[t - 1][h][k + 1];
                ka[h] = CLN_D14_K[t - 1][h][k]; kb[h] = CLN_D14_K[t - 1][h][k + 1];
            }
            for (i = 0; i < SY_BLOCK; i++) {
                float v = sy_clampf(x[i], -1.f, 1.f), z = sy_absf(v);
                h = v < 0.f;
                x[i] = ca[h] * sy_d14_s(Sp[h], ka[h] * z) + cb[h] * sy_d14_s(Sp[h], kb[h] * z);
            }
            break;
        }
        case 6: {                                   /* a sine folder: D = A sin(2 pi k x), k 4 at 0 and x1.68 per 32 */
            static const float A[9] = {0.06248f, 0.06054f, 0.05858f, 0.05663f, 0.05466f,
                                       0.05278f, 0.05071f, 0.04879f, 0.04689f};   /* per 16, 127 last */
            int k = it >= 112.f ? 7 : (int)(it * (1.f / 16.f));
            float w = k == 7 ? (it - 112.f) * (1.f / 15.f) : it * (1.f / 16.f) - (float)k;
            float amp = A[k] + w * (A[k + 1] - A[k]), kk = 4.f * sy_exp2(0.748f * it * (1.f / 32.f));
            for (i = 0; i < SY_BLOCK; i++) x[i] = amp * sy_sin2pi(kk * sy_clampf(x[i], -1.f, 1.f));
            break;
        }
        case 7: {                                   /* a rectifier faded in: the input's share 1 - q^2, the rectified
                                                     * x2.0 times q^1.4 (the sine's lines per intensity), then a high
                                                     * pass at 20.9 Hz (the response at 0) */
            float dry = 1.f - q * q, rect = 2.f * sy_exp2(1.4f * sy_log2(sy_maxf(q, 1e-6f))), a = DIST_FAR(onepole)(s->fs, 20.9f);
            float z = s->ds_hp[c];
            for (i = 0; i < SY_BLOCK; i++) {
                float v = dry * x[i] + rect * sy_absf(x[i]);
                z += a * (v - z);
                x[i] = v - z;
            }
            s->ds_hp[c] = z;
            break;
        }
        case 8: {                                   /* CLEANER: a quantiser, rounded to the nearest step; it
                                                     * quantises at 0 too. The step per intensity (measured on the
                                                     * development engine as a black box, tools/measure/meas_dist89.py, a ramp in;
                                                     * fit_dist89.py): 1 / step is linear between the intensities 0,
                                                     * 16, .., 128, where the step is Q8_NODE / 512 */
            static const float Q8_INV[9] = {512.f, 256.f, 128.f, 64.f, 512.f / 12.f, 32.f, 512.f / 24.f, 16.f, 8.f};
            float q = sy_clampf(it, 0.f, 127.f) * (1.f / 16.f), w, ist, st;
            int k = (int)q;
            w = q - (float)k;
            ist = Q8_INV[k] + w * (Q8_INV[k + 1] - Q8_INV[k]);
            st = 1.f / ist;
            for (i = 0; i < SY_BLOCK; i++) x[i] = st * (float)sy_floori(x[i] * ist + 0.5f);
            break;
        }
        case 18:
        case 9: {                                   /* CLEANER: a rate reducer: a new sample whenever its phase
                                                     * passes 1, the output the hold of the frame before; the phase
                                                     * step per intensity (measured on the development engine as a black box,
                                                     * meas_dist89.py, fit_dist89.py: the mean hold over a ramp):
                                                     * 1 up to 1, then linear between nodes: 0.48109 at 2, then at
                                                     * 1 + k 127 / 22 the value 2^(-1.5 - k / 4) (k 1: 2^-1.5, k 8:
                                                     * 0.088725) */
            float inc = ds_r9_inc(s, it);
            float ph = s->ds_ph[c], h = s->ds_hold[c];
#ifdef SY_TI_DS
            if (t == 18) {              /* the bigger model's type 18 holds samples too, at its own rate: MEASURED (ds4: the
                                         * images of a 523 Hz sine): 17.5, 10.5, 4.19, 1.66 kHz, 660, 262, 102, 43 Hz at
                                         * the intensities 16, 32, .., 112, 127 (x 0.4 for every 16 from 32 on) */
                static const float LR[9] = {15.43f, 14.10f, 13.36f, 12.03f, 10.70f, 9.37f, 8.03f, 6.67f, 5.43f};
                const int k = it >= 112.f ? 7 : (int)(it * (1.f / 16.f));
                const float w = k == 7 ? (it - 112.f) * (1.f / 15.f) : it * (1.f / 16.f) - (float)k;
                inc = sy_minf(sy_exp2(LR[k] + w * (LR[k + 1] - LR[k])) * s->ifs, 1.f);
            }
#endif
            for (i = 0; i < SY_BLOCK; i++) {
                float o = h;
                ph += inc;
                if (ph >= 1.f) { ph -= (float)(int)ph; h = x[i]; }   /* (a step above 1 below 46,875 Hz: 1 taken off
                                         * per sample) */
                x[i] = o;
            }
            s->ds_ph[c] = ph;
            s->ds_hold[c] = h;
            break;
        }
        case 10: case 11: {                         /* a one-pole low pass (10: 632 Hz at 64, 19.7 at 127) or high pass
                                                     * (11: 20.9 Hz at 0, 707 at 64, 22.7 kHz at 127), bilinear (MEASURED,
                                                     * the development notes: 11 at 127 leaves a 441 Hz sine at -58 dB, 96 2
                                                     * dB above the impulse-invariant pole it was; tpt_g, the colour's
                                                     * section) */
            const float g = SY_FAR(tpt_g)(s, t == 10 ? 632.f * sy_exp2((64.f - it) * 0.0794f) : 20.9f * sy_exp2(it * 0.0794f));
            float z = t == 10 ? s->ds_lp[c] : s->ds_hp[c];
            for (i = 0; i < SY_BLOCK; i++) {
                const float v = g * (x[i] - z), y = v + z;
                z = y + v;
                x[i] = t == 10 ? y : x[i] - y;
            }
            if (t == 10) s->ds_lp[c] = z; else s->ds_hp[c] = z;
            break;
        }
        }
#ifdef SY_TI_DMIX
        /* (1.0.29) no DC past the shaper: the reference's high pass, 12.6 Hz, lies behind it (a clipped saw read 0.3 to 5 dB high
         * here for its DC alone); 20, 21 and 24 have one of their own higher up */
        ti_d1(x, &TI_DT(s)[c][10], ti_dg(s, t >= 20 && t <= 24 ? TI_ODF[t - 20][3] : 12.6f), 0.f, 1.f);
#endif
    }
}

/* the part's gain over the block, from il / ir (the buffers themselves, or the sum: the copy folded in); out of
 * line: inlined, the pointers spill around the effects */
SY_FXCOLD void gain_ramp(float *l, float *r, const float *il, const float *ir, float g0, float dg)
{
    int i;
    if (dg == 0.f) { if (g0 != 1.f) for (i = 0; i < SY_BLOCK; i++) { l[i] = il[i] * g0; r[i] = ir[i] * g0; } }   /* (g0 + 0 (i + 1)
                                         * is g0; x 1 is x: copied already) */
    else
    for (i = 0; i < SY_BLOCK; i++) { float g = g0 + dg * (float)(i + 1); l[i] = il[i] * g; r[i] = ir[i] * g; }
}

#ifdef HYB_MULTI
SY_MX_ATTR
#else
SY_WORK_ATTR
#endif
static float mx_t[2][SY_BLOCK];         /* (part A's signal while the space takes B's or the drums' send too) */
#if defined(HYB_MULTI) && defined(SY_TI_TD16) && defined(SY_TI_RV)
/* SY_TI_MXB (InfeKTIr 1.0.30): part B into the tape delay and the bigger model's reverb. There is one of each (their
 * loops are part A's memory): with A's own on, its settings count and B only sends; with A's off, B's settings are
 * taken. Each part its own send (the send law). B's taps are after its Character, where A's tape and reverb stand, its
 * dry by the same law; the echoes of a tape shared with A go through A's reverb with A's own signal. Where the classic delay / reverb (A 112)
 * of part A holds the memory, B's tape / reverb send goes into that, and a classic delay send of B's into A's tape */
#define SY_TI_MXB
SY_MX_ATTR static float ti_mxt[SY_BLOCK], ti_mxr[2][SY_BLOCK];   /* B's signals to the tape (both sides' mean), the reverb */
SY_WORK_ATTR static float ti_mxe[2][SY_BLOCK];   /* the echoes of a tape delay that is part B's alone: into the reverb by B's
                                         * send, past A's (as one part's chain: the tape, then the reverb) */
static struct {
    const sy_synth *a, *b;
    float tw, rw, rd;                   /* the two sends' wet, 0 none (held while B rests, its signals at 0); the reverb's dry */
    uint8_t e;                          /* ti_mxe has echoes */
    uint8_t live;                       /* B's signals are not 0 (A's chain may not rest) */
} ti_mx;
int sy_ti_mx_live(void) { return ti_mx.live; }
SY_COLD void sy_ti_mx_init(const sy_synth *a, const sy_synth *b) { ti_mx.a = a; ti_mx.b = b; ti_mx.tw = ti_mx.rw = 0.f; ti_mx.live = 0; }
void sy_ti_mx_off(void) { ti_mx.tw = ti_mx.rw = 0.f; ti_mx.live = 0; }   /* (SINGLE) */
#define TI_TP_ON(p) (((p)[PB + 62] & 64) && ((p)[PB + 20] & 3) && (p)[116])
#define TI_RV_ON(p) (((p)[PB + 62] & 6) && (p)[PB + 28])
#define CM_RV(m) ((m) >= 2 && (m) <= 4)
/* part B's three sends (0 .. 127): q[0] A's classic delay / reverb, q[1] the tape, q[2] the reverb */
static __attribute__((noinline)) void ti_mx_sends(const sy_synth *s, float *q)
{
    const uint8_t *p = s->patch, *a = ti_mx.a->patch;
    const int am = a[112], bm = p[112];
    const float cs = s->send < 0 ? FXV(s, 113) : (float)s->send;
    float ts = TI_TP_ON(p) && !bm ? (s->send < 0 ? (float)p[116] : (float)s->send) : 0.f, rs = TI_RV_ON(p) ? (float)p[PB + 28] : 0.f;
    q[0] = q[1] = q[2] = 0.f;
    if (am) {                           /* (A's classic delay or reverb has the memory) */
        q[0] = cs;
        if (!CM_RV(am)) q[0] = sy_maxf(q[0], ts);
        else { q[0] = sy_maxf(q[0], rs); rs = 0.f; }
    } else {
        if (!ts && TI_TP_ON(a) && !CM_RV(bm)) ts = cs;
        if (!rs && CM_RV(bm) && ((a[PB + 62] >> 1) & 3)) rs = cs;
        q[1] = ts;
    }
    if (((a[PB + 62] >> 1) & 3) || TI_RV_ON(p)) q[2] = rs;
}
/* B's signal at the end of its chain: to the tape and the reverb, its dry left in l, r */
static __attribute__((noinline)) void ti_mx_put(const sy_synth *s, float *l, float *r, const float *q)
{
    float dry, wet;
    int i;
    ti_mx.tw = ti_mx.rw = 0.f; ti_mx.live = 0;
    if (q[1] > 0.f) {
        SY_FAR(send_law)(q[1], &dry, &wet);
        ti_mx.tw = wet; ti_mx.live = 1;
        for (i = 0; i < SY_BLOCK; i++) { ti_mxt[i] = 0.5f * (l[i] + r[i]); l[i] *= dry; r[i] *= dry; }
    }
    if (q[2] > 0.f) {
        SY_FAR(send_law)(q[2], &dry, &wet);
        ti_mx.rw = wet; ti_mx.rd = dry; ti_mx.live = 1;
        for (i = 0; i < SY_BLOCK; i++) { ti_mxr[0][i] = l[i]; ti_mxr[1][i] = r[i]; l[i] *= dry; r[i] *= dry; }
    }
    (void)s;
}
static __attribute__((noinline)) void ti_mx_rest(void)   /* (B rests: silence, the sends held, so the tails keep their level) */
{
    int i;
    if (ti_mx.tw <= 0.f && ti_mx.rw <= 0.f) return;
    for (i = 0; i < SY_BLOCK; i++) ti_mxt[i] = ti_mxr[0][i] = ti_mxr[1][i] = 0.f;
    ti_mx.live = 0;
}
/* A's signal and B's for one loop: A's kept in mx_t, both scaled by their wet over the larger (returned) */
static __attribute__((noinline)) float ti_mx_join(float *l, float *r, const float *bl, const float *br, float wa, float wb)
{
    const float W = wa > wb ? wa : wb, ka = wa / W, kb = wb / W;
    int i;
    for (i = 0; i < SY_BLOCK; i++) { mx_t[0][i] = l[i]; mx_t[1][i] = r[i]; l[i] = ka * l[i] + kb * bl[i]; r[i] = ka * r[i] + kb * br[i]; }
    return W;
}
static __attribute__((noinline)) void ti_mx_echo(float *l, float *r)   /* (l, r: the echoes alone; then A's signal) */
{
    const float w = ti_mx.rw > 0.f ? 1.f : 0.f, d = ti_mx.rw > 0.f ? ti_mx.rd : 1.f;
    int i;
    for (i = 0; i < SY_BLOCK; i++) {
        ti_mxr[0][i] += w * l[i]; ti_mxr[1][i] += w * r[i];
        ti_mxe[0][i] = d * l[i]; ti_mxe[1][i] = d * r[i];
        l[i] = mx_t[0][i]; r[i] = mx_t[1][i];
    }
    ti_mx.e = 1;
}
static __attribute__((noinline)) void ti_mx_dry(float *l, float *r, float dry)
{
    int i;
    for (i = 0; i < SY_BLOCK; i++) { l[i] += dry * mx_t[0][i]; r[i] += dry * mx_t[1][i]; }
}
#endif
#ifdef SY_TI_RV
/* SY_TI_RV (the S3 variant): the bigger model's reverb, which it has beside its delay. Measured on the reference
 * (docs/s3-port.md): it is the classic reverb of modes 2-4 with its own values, so this is that reverb once more, on
 * a ring of its own, at the end of the part's chain, the values as the classic bytes it reads (A 112-119). The patch
 * carries them in bytes the classic format leaves unused (the S3 page's loader puts them there):
 *   B 62 bits 1-2 the mode (0 off, 1 reverb, 2 / 3 with feedback), bits 3-4 the room; B 63 bits 1-5 the feedback / 4;
 *   B 28 the send, B 51 the time, B 52 the damping, B 53 the colour, B 122 the pre-delay.
 * The reverb's state is the one instance sy_cln_rv.c has: the classic slot must not be a reverb then (a TI single's
 * never is; if it is, that one plays and this one waits). Not carried: the reverb's clock, the matrix on its values. */
#ifdef SY_TI_RV_SH                      /* (the part's own ring, free beside the delay: synth.h; not in the RAM code) */
#define ti_rv_ring (s->rvx_ring)
#define TI_RV_WORDS (32768 / 32 * HYB_RV_BITS)
#define TI_RV_FN static __attribute__((noinline))
#define TI_RV_CALL(s, l, r) SY_FAR(ti_reverb)(s, l, r)
#else
static float ti_rv_ring[32768];
#define TI_RV_WORDS 32768
#define TI_RV_FN SY_FXR static
#define TI_RV_CALL(s, l, r) ti_reverb(s, l, r)
#endif
static uint8_t ti_rv_was;
TI_RV_FN void ti_reverb(sy_synth *s, float *l, float *r)
{
    const int cm = s->patch[112];
#ifdef SY_TI_MXB
    const int bo = ti_mx.rw > 0.f, own = ((s->patch[PB + 62] >> 1) & 3) || !bo;   /* (1.0.30: part B sends; A's settings) */
    const uint8_t *p = own ? s->patch : ti_mx.b->patch;
    float dk = 0.f;
#else
    const uint8_t *p = s->patch;
#endif
    const int mode = (p[PB + 62] >> 1) & 3;
    uint8_t q[120];
    float dry, wet;
    int i;
    if (!mode || (cm >= 2 && cm <= 4)) { ti_rv_was = 0; return; }
    if (!ti_rv_was) {                   /* (switched on: from silence) */
        SY_FAR(hyb_rv_reset)();         /* (it wipes the ring itself, a part a block; till 1.0.29 all of it here first) */
        ti_rv_was = 1;
    }
    for (i = 0; i < 120; i++) q[i] = p[i];
    q[112] = (uint8_t)(mode + 1); q[113] = p[PB + 28]; q[114] = p[PB + 122] < 96 ? p[PB + 122] : 0; q[115] = (uint8_t)(((p[PB + 63] >> 1) & 31) << 2);
    q[116] = p[PB + 51]; q[117] = (uint8_t)((p[PB + 62] >> 3) & 3); q[118] = p[PB + 52]; q[119] = p[PB + 53];
    {   /* The damping's top on the bigger model shortens the whole decay, which the classic room's does not.
         * MEASURED (docs/s3-port.md, the reverb's loose ends; rv3, hall, times 96 and 64): its decay against this
         * room's at the same bytes 0.91, 0.85, 0.87, 0.69 at damping 100, 110, 120, 127; the time byte is worth 0.78
         * per 8 steps here, so it is taken down by 3, 5, 6, 14 steps there (straight between; none up to 90) */
        static const uint8_t DX[5] = {90, 100, 110, 120, 127}, DT[5] = {0, 3, 5, 6, 14};
        const int d = q[118];
        if (d > 90) {
            int k = 0, cut;
            while (k < 3 && d > DX[k + 1]) k++;
            cut = DT[k] + ((d - DX[k]) * (DT[k + 1] - DT[k]) + (DX[k + 1] - DX[k]) / 2) / (DX[k + 1] - DX[k]);
            q[116] = (uint8_t)(q[116] > cut ? q[116] - cut : 0);
        }
    }
    SY_FAR(send_law)((float)q[113], &dry, &wet);
#ifdef SY_TI_MXB
    if (!own) { dry = 1.f; wet = 0.f; }
    if (bo) { dk = dry; dry = 0.f; wet = ti_mx_join(l, r, ti_mxr[0], ti_mxr[1], wet, ti_mx.rw); }
#endif
    {   /* the room's sound alone, then a shelf on it: the bigger model's is duller at the top than the classic room
         * at the same bytes (MEASURED, rv2: held noise, the wet level per octave at colour 64, 20 cases: level at
         * 250 Hz .. 1 kHz, 1.5 dB under at 2 kHz, 3.3 at 4 kHz, 2.0 at 8 kHz): one pole at 2.5 kHz, 2.8 dB */
        SY_WORK_ATTR static float tl[SY_BLOCK], tr[SY_BLOCK];
        static float zl, zr, yl, yr;
        const float k = 1.f - sy_exp2(-6.2831853f * 2500.f * s->ifs * 1.442695f), k2 = 1.f - sy_exp2(-6.2831853f * 8500.f * s->ifs * 1.442695f);
        /* (1.0.29, MEASURED, set rv: a dry saw, 74 settings: the wet 0.7 dB low everywhere, at a decay under 40 more, 2.7 dB bright at 8 kHz) */
        wet *= FDB2LIN(0.7f + (q[116] < 40 ? 0.045f * (float)(40 - q[116]) : 0.f));
        for (i = 0; i < SY_BLOCK; i++) { tl[i] = l[i]; tr[i] = r[i]; }
        SY_FAR(hyb_rv_kind)(1);
        SY_FAR(hyb_rv_run)(ti_rv_ring, q, mode + 1, tl, tr, 0.f, wet, 1.f);
        for (i = 0; i < SY_BLOCK; i++) {
            zl += k * (tl[i] - zl); zr += k * (tr[i] - zr);
            yl += k2 * (zl + 0.7244f * (tl[i] - zl) - yl); yr += k2 * (zr + 0.7244f * (tr[i] - zr) - yr);
            l[i] = dry * l[i] + yl;
            r[i] = dry * r[i] + yr;
        }
#ifdef SY_TI_MXB
        if (bo) ti_mx_dry(l, r, dk);
#endif
    }
}
#endif
#ifdef SY_TI_FB
#include "sy_ti_fbank.inc"
#endif
#ifdef SY_TI_TD
#include "sy_ti_tape.inc"
#endif
SY_FXR void sy_fx_render(sy_synth *s, float *l, float *r, const float *ml, const float *mr)
{
    int i, mode = s->patch[112], ch = FX_CH_ON(s), dl = mode && FX_SEND_ON(s), routed = 0;
    float mx_d = 0.f;
#ifdef SY_TI_MXB
    float mxq[3];
#endif
#ifdef HYB_MULTI
    /* two parts: part B has no delay or reverb of its own (its mode byte not read: nothing of A's cleared), its
     * send goes into part A's (s->mx_bl, mx_wb, sy_multi_render); A's runs while either sends */
    if (s->pidx) { mode = s->fx_mode_last; dl = 0; }
    else if (s->mx_on && mode) dl = 1;
#endif
    SY_FAR(fx_vals)(s);                 /* (this block's values of the parameters the matrix may move) */
    /* the sum into the part's buffers, unless the gain ramp below reads it from the sum itself (no distortion, a
     * gain to apply): the same test again there (nothing kept live across the distortion: the target has 16
     * registers) */
#define FX_COPY_DUE (DIST_HAS(s->patch[PB + 100]) || (dg == 0.f && g0 == 1.f))
    {
        float g0 = s->part_g_prev, dg = (s->part_g - g0) * (1.f / SY_BLOCK);
        if (FX_COPY_DUE) for (i = 0; i < SY_BLOCK; i++) { l[i] = ml[i]; r[i] = mr[i]; }
    }
    s->ch_w = FX_POS(s->ch_w);          /* (the positions in one binade, FX_POS_LO) */
    s->dl_w = FX_POS(s->dl_w);
    if (mode != s->fx_mode_last) {      /* the delay and the reverb share the memory */
        int c, k;
        for (k = 0; k < SY_DELAY_FRAMES; k++) s->dl_buf[k] = 0;
        (void)c;
        for (k = 0; k < 16; k++) s->rv_state[k] = 0.f;
        SY_FAR(hyb_rv_reset)();         /* (its ring is this memory) */
        s->fx_mode_last = (uint8_t)mode;
    }
#ifdef SY_TI_DMIX
    /* The bigger model's Distortion Mix (C72; the S3 variant): the part's distortion against its input, a straight
     * blend in level. MEASURED on the reference (docs/s3-port.md, levels): at 0 the input itself (the level to 0.0 dB),
     * the peak of a clipped saw at mix 16 / 32 / 64 / 96 of 127 within 0.3 dB of that blend. The loader keeps
     * 127 - mix in B 59 (unused by the classic model: 0 there is the full distortion, as every classic patch has it) */
    if ((s->patch[PB + 59] | s->patch[3] | s->patch[6] || s->patch[PB + 100] >= 20) && DIST_HAS(s->patch[PB + 100])) {
        static float dml[SY_BLOCK], dmr[SY_BLOCK];
        const float k = (float)(s->patch[PB + 59] > 127 ? 127 : s->patch[PB + 59]) * (1.f / 127.f);
        for (i = 0; i < SY_BLOCK; i++) { dml[i] = l[i]; dmr[i] = r[i]; }
        if (s->patch[6]) SY_FAR(ti_dpre)(s, l, r);
        DIST_CALL(s, l, r);
        if (s->patch[3] || s->patch[PB + 100] >= 20) SY_FAR(ti_dpost)(s, l, r);
        for (i = 0; i < SY_BLOCK; i++) { l[i] += k * (dml[i] - l[i]); r[i] += k * (dmr[i] - r[i]); }
    } else
#endif
    DIST_CALL(s, l, r);                 /* (no type: no call into the flash) */
    {   /* the patch and part volume after the distortion, ramped over the block */
        float g0 = s->part_g_prev, dg = (s->part_g - g0) * (1.f / SY_BLOCK);
        gain_ramp(l, r, FX_COPY_DUE ? l : ml, FX_COPY_DUE ? r : mr, g0, dg);
        s->part_g_prev = s->part_g;
    }
#undef FX_COPY_DUE
    if (ch) {                           /* (0.91: a block in which one of its parameters moved: the ramp, chorus_rmp) */
        if (s->fx_rmp & 1) SY_FAR(chorus_rmp)(s, l, r);
        else chorus(s, l, r);
    }
#ifdef HYB_MULTI
    if (s->pidx) {                      /* part B: its signal to A's space (by its send's wet), its dry by the send's law */
        float dry = s->dry_g, wet = 0.f, sv = s->send < 0 ? FXV(s, 113) : (float)s->send;
#ifdef SY_TI_MXB
        SY_FAR(ti_mx_sends)(s, mxq);
        sv = mxq[0];
#endif
        if (sv > 0.f) { send_law(sv, &dry, &wet); dry *= s->dry_g; }
        s->mx_wb = wet;
        if (wet > 0.f) for (i = 0; i < SY_BLOCK; i++) { s->mx_bl[i] = l[i]; s->mx_br[i] = r[i]; }
        for (i = 0; i < SY_BLOCK; i++) { l[i] = l[i] * dry * ROUTE_G; r[i] = r[i] * dry * ROUTE_G; }
        routed = 1;
    } else
#endif
    if (dl) {
        const float dw = s->dr_w;
#ifdef HYB_MULTI
        if (s->mx_on || dw > 0.f)
#else
        if (dw > 0.f)
#endif
        {                               /* B or the drums send: the space takes A's signal and theirs, each scaled by
                                         * its send's wet over the largest (W, the space's output gain); A's dry part
                                         * kept apart and added after (the space's own dry 0: mx_ovr). The drums'
                                         * signal comes with each instrument's wet in it (the app): 1 / W more */
            float wa, wb = 0.f, W, ka, kd, k2 = 0.f;
            const float *pl = l, *pr = r;   /* (the second signal into the loop: B's, else the drums', else none) */
            send_law(FXV(s, 113), &mx_d, &wa);
            mx_d *= s->dry_g;
#ifdef HYB_MULTI
            if (s->mx_on) wb = s->mx_wb;
#endif
            W = wa > wb ? wa : wb;
            if (dw > W) W = dw;
            ka = wa / W; kd = 1.f / W;
#ifdef HYB_MULTI
            if (s->mx_on) { pl = s->mx_bl; pr = s->mx_br; k2 = wb / W; } else
#endif
            if (s->dr_on) { pl = s->dr_b; pr = pl + SY_BLOCK; k2 = kd; }   /* (none this block: zeros) */
            for (i = 0; i < SY_BLOCK; i++) {
                mx_t[0][i] = l[i]; mx_t[1][i] = r[i];
                l[i] = l[i] * ka + pl[i] * k2;
                r[i] = r[i] * ka + pr[i] * k2;
            }
#ifdef HYB_MULTI
            if (s->mx_on && s->dr_on) { /* (both B and the drums) */
                pl = s->dr_b;
                for (i = 0; i < SY_BLOCK; i++) { l[i] += pl[i] * kd; r[i] += pl[SY_BLOCK + i] * kd; }
            }
#endif
            s->mx_ovr = 1; s->mx_w = W;
        }
        if (mode >= 2 && mode <= 4) reverb(s, l, r, mode);
        else {                          /* (the delay's loop applies ROUTE_G itself; 0.91: delay_rmp as the chorus's) */
            if (s->fx_rmp & 2) SY_FAR(delay_rmp)(s, l, r, mode);
            else delay(s, l, r, mode);
            routed = 1;
        }
        if (s->mx_ovr) {
            const float k = routed ? mx_d * ROUTE_G : mx_d;
            s->mx_ovr = 0;
            for (i = 0; i < SY_BLOCK; i++) { l[i] += k * mx_t[0][i]; r[i] += k * mx_t[1][i]; }
        }
    } else {
        float dry = s->dry_g;           /* B 58, no send */
#ifdef INFEKTIR                         /* (1.0.29, MEASURED on the bigger model: its delay off, the send does nothing (two
                                         * singles with it at 127 were silent here, sound there) */
        if (0) {
#else
        if (!mode && FX_SEND_ON(s)) {   /* mode 0: the send still takes the dry away (fx.json delay mode 0) */
#endif
            float wet;
            send_law(FXV(s, 113), &dry, &wet);
            dry *= s->dry_g;            /* B 58 */
        }
        /* the dry gain and the route in one pass (two multiplies, as before: not one product) */
        for (i = 0; i < SY_BLOCK; i++) { l[i] = l[i] * dry * ROUTE_G; r[i] = r[i] * dry * ROUTE_G; }
        routed = 1;
    }
    if (!routed) for (i = 0; i < SY_BLOCK; i++) { l[i] *= ROUTE_G; r[i] *= ROUTE_G; }   /* (after the reverb) */
    if (s->patch[PB + 85] || s->fxm[FB_PH] > 0.f) phaser(s, l, r);   /* (its mix or its offset) */
#ifdef SY_TI_FB
    SY_FAR(ti_fbank)(s, l, r);
#endif
    eq(s, l, r);
#ifdef SY_TI_CHR
    ti_chr(s, l, r);                    /* (1.0.30: part B too, as the filter bank) */
#endif
#ifdef SY_TI_MXB
    if (s->pidx) SY_FAR(ti_mx_put)(s, l, r, mxq);
#endif
#ifdef SY_TI_TD
#ifdef SY_TI_MXB
    ti_mx.e = 0;
#endif
    if (!s->pidx) TI_TD_CALL(s, l, r);
#endif
#ifdef SY_TI_RV
    if (!s->pidx) TI_RV_CALL(s, l, r);
#endif
#ifdef SY_TI_MXB
    if (ti_mx.e) for (i = 0; i < SY_BLOCK; i++) { l[i] += ti_mxe[0][i]; r[i] += ti_mxe[1][i]; }
#endif
#if RVF_GATE
    /* (the float ring's rest, sy_cln_rv.c RVF_GATE: the part's output peak, after every gain but the master volume) */
#ifdef SY_TI_RV
    if (hyb_rv_arm && ((dl && mode >= 2 && mode <= 4) || ti_rv_was)) SY_FAR(hyb_rv_post)(l, r);
#else
    if (hyb_rv_arm && dl && mode >= 2 && mode <= 4) SY_FAR(hyb_rv_post)(l, r);
#endif
#endif
}

/* (1.19.44) part A's rest as the screen shows it (app: the line HOME shows while held): sy_fx_why, the last thing that
 * kept its chain awake, or 'R' at rest (0 none seen yet): I its input (a voice, the input route, the drums' or part
 * B's send), P a patch byte set or a patch loaded, S a controller's or a parameter's glide, N the part sounding, M the
 * delay / reverb mode or B's send changed, O its output above 2^-30 (a tail sounding), X a state that moves (an LFO, a
 * filter's tail), C the chorus's buffer, D the delay's loop, the reverb (hyb_rv_why): G the shimmer running, F its
 * low-frequency bank, V its ring, Q its states; sy_fx_wakes: the times it left the rest since power-on. Written
 * there only: the sound is the same */
volatile uint8_t sy_fx_why;
volatile uint16_t sy_fx_wakes;
#if SY_FX_REST
/* ---- the effects at rest (synth.c sy_render, render2 for part A): while the chain takes blocks of exact zeros (no
 * voice, no input route), no patch byte, controller glide or effect mode changes, and the part is silent (the
 * chorus's and the phaser's LFOs hold), a block that left the chain's positions as they were (the chorus's LFO and
 * sample & hold, the phaser's LFO, the rate reducer's: bit for bit) and its decaying states (filters, allpasses,
 * feedback) as they were or below the smallest normal float (2^-126: a subnormal, a limit cycle of the float's own
 * rounding), with an output below that too, FXR_HOLD times in a row, and buffers below it (the chorus's if it runs;
 * the delay's 16-bit loop all 0, or the reverb's network, if it runs), rests: those subnormals are set to 0 (a
 * difference below 2^-126; an output sample or a sum of the next note absorbs it whole once it is above ~2^-102, so
 * the 24-bit output stays the same to the bit) and from there the chain is a fixed point: blocks of zeros give zeros
 * and change nothing but what moves by itself. Those blocks are skipped (sy_fx_rest_step: zeros out; the write
 * positions, the delay's LFO with its sample & hold draws, the reverb's pointers, phase and pre-delay glide advanced
 * as the chain would advance them; the gain ramp's start). A tail above 2^-126 (a delay's limit cycle in its 16-bit
 * loop) keeps the chain running as before. SY_FX_REST_TINY 0: exact zeros only (a subnormal limit cycle, which most
 * patches with the EQ or the phaser on end in after a note, then keeps the chain running); SY_FX_REST 0: never */
#ifndef SY_FX_REST_TINY
#define SY_FX_REST_TINY 1
#endif
/* (1.18C39) SY_FX_REST_LOW: "tiny" is below 2^-30 (-180 dB, part B's FXQ_T), not only a subnormal.
 * A state of the EQ, the boost or the phaser at the bass (a pole near 1, tens of dB of gain there) fell ~46 dB a second
 * from -100 dBFS to 2^-126: 13 s with the whole chain running after the reverb's rest (RVF_GATE, the tailtest case
 * eqmax). Set to 0 at the rest, the
 * states below 2^-30 change the output by less than 2^-30 x their gain, under the 24-bit output's last bit (2^-23);
 * the chain's output and the chorus's buffer are below 2^-30 too, the delay's loop and the reverb's ring 0 as before.
 * 0: a zero or a subnormal only (1.18C38) */
#ifndef SY_FX_REST_LOW
#define SY_FX_REST_LOW 1
#endif
#if SY_FX_REST_LOW && SY_FX_REST_TINY
#define FXR_TINY(u) (((u) & 0x7f800000u) < 0x30800000u)   /* (|x| < 2^-30: the exponent's bits below 97) */
#elif SY_FX_REST_TINY
#define FXR_TINY(u) (((u) & 0x7f800000u) == 0u)   /* (a zero or a subnormal: the exponent's bits 0) */
#else
#define FXR_TINY(u) (((u) << 1) == 0u)            /* (+0 or -0) */
#endif
#define FXR_HOLD 4                      /* still blocks before the buffers are looked at */
#define FXR_BACK 256                    /* after a look that found a sample: blocks before the next */
#define FXR_NP 10                       /* the positions (bit for bit; the last two ints) */
#define FXR_ND 54                       /* the decaying states */
SY_WORK_ATTR static uint32_t fxr_snap[2][FXR_NP + FXR_ND];   /* (per part) the states before a checked block */
#ifdef HYB_MULTI
#define FXR_P(s) ((s)->pidx)
#else
#define FXR_P(s) 0
#endif
typedef union { float f; uint32_t u; } fxr_w;
#define FXR_R9(s) ((s)->patch[PB + 100] == 9)   /* (1.19.36) the distortion is the rate reducer: its phase (positions 5,
                                         * 6) runs on through silence. Before, a patch with it at an intensity above 1
                                         * (a step below 1) never rested (A024, A025 of the factory bank A) */
static void fxr_route(const sy_synth *s, int *mode, int *dl)   /* sy_fx_render's choice of the delay / reverb */
{
    int m = s->patch[112], d = m && FX_SEND_ON(s);
#ifdef HYB_MULTI
    if (s->pidx) { m = s->fx_mode_last; d = 0; }
    else if (s->mx_on && m) d = 1;
#endif
    *mode = m;
    *dl = d;
}
static float *fxr_dec(sy_synth *s, int k)   /* the decaying state k */
{
    if (k < 2) return &s->ch_fb[k];
    if (k < 4) return &s->dl_lp[k - 2];
    if (k < 6) return &s->dl_hp[k - 4];
    if (k < 8) return &s->ds_hp[k - 6];
    if (k < 10) return &s->ds_lp[k - 8];
    if (k < 12) return &s->ds_hold[k - 10];
    if (k < 14) return &s->ph_fb[k - 12];
    if (k < 38) return &s->ph_ap[(k - 14) / 12][(k - 14) % 12];
    return &s->eq_z[(k - 38) / 8][(k - 38) / 2 % 4][(k - 38) % 2];
}
static uint32_t *fxr_cp(uint32_t *p, const float *x, int n)   /* n states' words to p (fxr_states) */
{
    const uint32_t *u = (const uint32_t *)(const void *)x;
    int i;
    for (i = 0; i < n; i++) p[i] = u[i];
    return p + n;
}
static void fxr_states(sy_synth *s, uint32_t *p)
{
    fxr_w w;
    int k;
    w.f = s->ch_ph; p[0] = w.u; w.f = s->ch_u; p[1] = w.u; w.f = s->ch_sh_from; p[2] = w.u; w.f = s->ch_sh_to; p[3] = w.u;
    w.f = s->ph_lfo; p[4] = w.u; w.f = s->ds_ph[0]; p[5] = w.u; w.f = s->ds_ph[1]; p[6] = w.u; w.f = s->ds_cnt; p[7] = w.u;
    p[8] = (uint32_t)s->ch_hold; p[9] = s->ch_rng;
    /* (1.19.53) the decaying states in fxr_dec's order, array by array (k 0-13 the pairs, 14-37 ph_ap, 38-53 eq_z, each
     * in its own order): the same words as fxr_dec's k by k, without its chain of tests per state (a call and up to
     * nine tests 54 times, twice a block in the effects' rest checks while the chain is quiet) */
    p += FXR_NP;
    p = fxr_cp(p, s->ch_fb, 2); p = fxr_cp(p, s->dl_lp, 2); p = fxr_cp(p, s->dl_hp, 2); p = fxr_cp(p, s->ds_hp, 2);
    p = fxr_cp(p, s->ds_lp, 2); p = fxr_cp(p, s->ds_hold, 2); p = fxr_cp(p, s->ph_fb, 2);
    p = fxr_cp(p, s->ph_ap[0], 24); (void)fxr_cp(p, s->eq_z[0][0], 16);
    (void)k;
}
static int fxr_same(sy_synth *s, const uint32_t *p0)   /* the positions as they were; each decaying state as it was,
                                         * or it and what it was both tiny */
{
    uint32_t p[FXR_NP + FXR_ND];
    int k;
    fxr_states(s, p);
    for (k = 0; k < FXR_NP; k++)
        if (p[k] != p0[k] && !(FXR_R9(s) && (k == 5 || k == 6))) return 0;   /* (1.19.36: the rate reducer's phase
                                         * moves by itself; sy_fx_rest_step advances it as distortion would) */
    for (k = FXR_NP; k < FXR_NP + FXR_ND; k++)
        if (p[k] != p0[k] && !(FXR_TINY(p[k]) && FXR_TINY(p0[k]))) return 0;
    return 1;
}
static int fxr_tiny(const float *x, int n, int clr)   /* every x tiny (clr: then set to 0) */
{
    const uint32_t *u = (const uint32_t *)(const void *)x;
    uint32_t o = 0u;
    int i;
    for (i = 0; i < n; i++) {
        if (!FXR_TINY(u[i])) return 0;
        o |= u[i];
    }
    if (clr && (o << 1) != 0u) for (i = 0; i < n; i++) ((float *)x)[i] = 0.f;   /* (only if one is not a zero) */
    return 1;
}
static int fxr_bufs(sy_synth *s)        /* the buffers the chain reads: tiny (then 0) */
{
    int mode, dl, i;
    fxr_route(s, &mode, &dl);
    if (FX_CH_ON(s) && !(fxr_tiny(s->ch_buf[0], SY_CH_N, 0) && fxr_tiny(s->ch_buf[1], SY_CH_N, 0))) {
        if (!FXR_P(s)) sy_fx_why = 'C';
        return 0;
    }
    if (dl) {
        if (mode >= 2 && mode <= 4) {
            if (!SY_FAR(hyb_rv_still)(s->rvx_ring, SY_FX_REST_TINY)) {   /* (and set to 0) */
                if (!FXR_P(s)) sy_fx_why = hyb_rv_why;
                return 0;
            }
        } else {
            const uint32_t *d = (const uint32_t *)(const void *)s->dl_buf;   /* (two frames a word: all 0) */
            uint32_t o = 0u;
            for (i = 0; i < SY_DELAY_FRAMES / 2; i += 4) o |= d[i] | d[i + 1] | d[i + 2] | d[i + 3];
            if (o) {
                if (!FXR_P(s)) sy_fx_why = 'D';
                return 0;
            }
        }
    }
#ifdef SY_TI_TD
    if (!ti_tape_still()) {             /* (the bigger model's tape delay still repeats) */
        if (!FXR_P(s)) sy_fx_why = 'D';
        return 0;
    }
#endif
#ifdef SY_TI_FB
    if (!ti_fbank_still()) {            /* (the bigger model's comb filter still rings) */
        if (!FXR_P(s)) sy_fx_why = 'F';
        return 0;
    }
#endif
#ifdef SY_TI_RV
    if (ti_rv_was && !SY_FAR(hyb_rv_still)(ti_rv_ring, SY_FX_REST_TINY)) {   /* (the bigger model's reverb still sounds) */
        if (!FXR_P(s)) sy_fx_why = hyb_rv_why;
        return 0;
    }
#endif
    if (FX_CH_ON(s)) { fxr_tiny(s->ch_buf[0], SY_CH_N, 1); fxr_tiny(s->ch_buf[1], SY_CH_N, 1); }
    for (i = 0; i < FXR_ND; i++) {      /* the decaying states: the tiny ones 0 */
        float *f = fxr_dec(s, i);
        fxr_tiny(f, 1, 1);
    }
    return 1;
}
/* the block's start (before the chain's job is handed out): zin 1 if the chain's input is all zeros. 1: the block is
 * at rest (sy_fx_rest_step instead of sy_fx_render); 0: sy_fx_render, then sy_fx_rest_end */
SY_COLD int sy_fx_rest_begin(sy_synth *s, int zin)
{
    int wake = s->fx_wake;
    s->fx_wake = 0;
    s->fx_rc = 0;
    if (!zin || wake || s->sm_dirty || s->part_snd || s->patch[112] != s->fx_mode_last || !PH_HOLD
#ifdef HYB_MULTI
        || (s->fx_rest && !s->pidx && (s->mx_on != s->fx_rmx || s->mx_wb != s->fx_rwb))
#endif
        ) {
        if (!FXR_P(s)) {                /* (1.19.44: what woke part A's chain, for the screen) */
            if (s->fx_rest && sy_fx_wakes < 0xFFFFu) sy_fx_wakes++;
            sy_fx_why = !zin ? 'I' : wake ? 'P' : s->sm_dirty ? 'S' : s->part_snd ? 'N' : 'M';
        }
        s->fx_rest = s->fx_rz = 0;
        s->fx_rn = 0;
        return 0;
    }
    if (s->fx_rest) return 1;
    s->fx_rc = 1;
    if (s->fx_rz) fxr_states(s, fxr_snap[FXR_P(s)]);   /* (the last block's output was tiny: this one may count) */
    return 0;
}
/* after sy_fx_render's block (l, r its output): counts the blocks that changed nothing, looks at the buffers */
SY_COLD void sy_fx_rest_end(sy_synth *s, const float *l, const float *r)
{
    int was = s->fx_rz;
    if (!s->fx_rc) return;
    s->fx_rc = 0;
    s->fx_rz = (uint8_t)(fxr_tiny(l, SY_BLOCK, 0) && fxr_tiny(r, SY_BLOCK, 0));
    if (!s->fx_rz || !was || !fxr_same(s, fxr_snap[FXR_P(s)])) {
        if (s->fx_rn > 0) s->fx_rn = 0;
        if (!FXR_P(s) && (!s->fx_rz || was)) sy_fx_why = !s->fx_rz ? 'O' : 'X';   /* (1.19.44: a tail sounding; a
                                         * state moving) */
        return;
    }
    if (s->fx_rn < 0) { s->fx_rn++; return; }   /* (waiting after a look) */
    if (++s->fx_rn < FXR_HOLD) return;
    if (fxr_bufs(s)) {
        s->fx_rest = 1;
        if (!FXR_P(s)) sy_fx_why = 'R';
#ifdef HYB_MULTI
        s->fx_rmx = s->mx_on;
        s->fx_rwb = s->mx_wb;
#endif
    } else s->fx_rn = -FXR_BACK;
}
/* a block at rest: what sy_fx_render would leave (zeros out; the positions that move by themselves) */
void sy_fx_rest_step(sy_synth *s, float *l, float *r)
{
    int i, mode, dl;
#ifdef FXR_DEBUG
    { extern unsigned fxr_dbg; fxr_dbg++; }   /* (a host test's count of the blocks at rest) */
#endif
    fxr_route(s, &mode, &dl);
    SY_FAR(fx_vals)(s);
    for (i = 0; i < SY_BLOCK; i++) l[i] = r[i] = 0.f;
    s->ch_w = FX_POS(s->ch_w);
    s->dl_w = FX_POS(s->dl_w);
    s->part_g_prev = s->part_g;
    if (FX_CH_ON(s)) s->ch_w += SY_BLOCK;   /* (the chorus's LFO holds: the part is silent) */
    if (FXR_R9(s)) {                    /* (1.19.36) the rate reducer's phase as distortion advances it (its hold is 0
                                         * at rest: zeros in, zeros out) */
        const float inc = ds_r9_inc(s, s->fxv[FB_DIST]);
        int c;
        for (c = 0; c < 2; c++) {
            float ph = s->ds_ph[c];
            for (i = 0; i < SY_BLOCK; i++) {
                ph += inc;
                if (ph >= 1.f) ph -= (float)(int)ph;
            }
            s->ds_ph[c] = ph;
        }
    }
    if (!dl) return;
    if (mode >= 2 && mode <= 4) {
#ifdef HYB_SHIMMER
        hyb_rv_shm[0] = s->shm[0]; hyb_rv_shm[1] = s->shm[1];   /* (1.19.45: as reverb() hands them over: the shimmer
                                         * rests too, its positions moved by hyb_rv_quiet) */
        hyb_rv_shm[2] = s->shm[2]; hyb_rv_shl3 = s->shx_rt[11] == 2;
#endif
        { uint8_t q[120]; SY_FAR(hyb_rv_quiet)(s->rvx_ring, SY_FAR(fx_bytes)(s, q), mode); }   /* (its pointers, phase word, pre-delay glide) */
        return;
    }
    {   /* the delay's LFO (it runs on), its sample & hold draws, as delay() */
        float ph = s->dl_ph, hz = dl_hz(s, FXV(s, 116)) * s->ifs, shf = s->ch_sh_from, sht = s->ch_sh_to;
        for (i = 0; i < SY_BLOCK; i++) {
            ph += hz;
            if (ph >= 1.f) { ph -= 1.f; shf = sht; sht = 0.5f + 0.5f * sy_randf(&s->ch_rng); }
        }
        s->ch_sh_from = shf; s->ch_sh_to = sht;
        s->dl_ph = ph;
        s->dl_w += SY_BLOCK;
    }
}
#endif

#ifdef HYB_MULTI
/* ---- part B at rest (synth.c render2): while part B has no voice and no input, its effects
 * take blocks of zeros. Once their output and every state they decay are below FXQ_T (2^-30, -180 dB) and the states
 * that move without a signal (the chorus's and phaser's LFOs, which hold while the part is silent; the rate reducer's
 * phase) stood still over a block, the next blocks of zeros would change nothing but the chorus's write position
 * (advanced as the chorus would) and the tails below FXQ_T: render2 skips them (sy_fx_quiet) until a voice, an input
 * route or a patch change comes. Not in the single engine. */
#ifndef FXQ_T
#define FXQ_T 9.31322575e-10f
#endif
#define FXQ_NP 10
#define FXQ_ND 50
SY_MX_ATTR static uint32_t fxq_p[FXQ_NP];   /* the positional states before the block (bits) */
SY_MX_ATTR static float fxq_d[FXQ_ND];      /* the decaying states before the block */
typedef union { float f; uint32_t u; int32_t i; } fxq_w;
static void fxq_pos(const sy_synth *s, uint32_t *p)
{
    fxq_w w;
    w.f = s->ch_ph; p[0] = w.u; w.f = s->ch_u; p[1] = w.u; w.f = s->ch_sh_from; p[2] = w.u; w.f = s->ch_sh_to; p[3] = w.u;
    w.f = s->ph_lfo; p[4] = w.u; w.f = s->ds_ph[0]; p[5] = w.u; w.f = s->ds_ph[1]; p[6] = w.u; w.f = s->ds_cnt; p[7] = w.u;
    p[8] = (uint32_t)s->ch_hold; p[9] = s->ch_rng;
}
static const float *fxq_dec(const sy_synth *s, int k)   /* the decaying state k (filters, allpasses, holds) */
{
    if (k < 2) return &s->ds_hp[k];
    if (k < 4) return &s->ds_lp[k - 2];
    if (k < 6) return &s->ds_hold[k - 4];
    if (k < 30) return &s->ph_ap[(k - 6) / 12][(k - 6) % 12];
    if (k < 32) return &s->ph_fb[k - 30];
    if (k < 48) return &s->eq_z[(k - 32) / 8][(k - 32) / 2 % 4][(k - 32) % 2];
    return &s->ch_fb[k - 48];
}
void sy_fx_snap(const sy_synth *s)      /* before the effects' block: what sy_fx_still compares with */
{
    int k;
    fxq_pos(s, fxq_p);
    for (k = 0; k < FXQ_ND; k++) fxq_d[k] = *fxq_dec(s, k);
}
static int fxq_small(const float *x, int n)
{
    int i;
    for (i = 0; i < n; i++) if (!(x[i] < FXQ_T && x[i] > -FXQ_T)) return 0;
    return 1;
}
/* after it (the block's output ol / or_, the send bl / br if it sends): 1 = at rest */
int sy_fx_still(const sy_synth *s, const float *ol, const float *or_, const float *bl, const float *br)
{
    uint32_t p[FXQ_NP];
    int k;
    fxq_pos(s, p);
    for (k = 0; k < FXQ_NP; k++) if (p[k] != fxq_p[k]) return 0;
    for (k = 0; k < FXQ_ND; k++) {      /* (below FXQ_T, or not moved: a state of an effect that is off) */
        fxq_w a, b;
        a.f = *fxq_dec(s, k); b.f = fxq_d[k];
        if (a.u != b.u && !fxq_small(&a.f, 1)) return 0;
    }
    if (!fxq_small(ol, SY_BLOCK) || !fxq_small(or_, SY_BLOCK)) return 0;
    if (s->mx_wb > 0.f && (!fxq_small(bl, SY_BLOCK) || !fxq_small(br, SY_BLOCK))) return 0;
#ifdef SY_TI_MXB
    if (ti_mx.tw > 0.f && !fxq_small(ti_mxt, SY_BLOCK)) return 0;
    if (ti_mx.rw > 0.f && (!fxq_small(ti_mxr[0], SY_BLOCK) || !fxq_small(ti_mxr[1], SY_BLOCK))) return 0;
#endif
    return 1;
}
int sy_fx_buf_still(const sy_synth *s)  /* the chorus's buffer below FXQ_T (or the chorus off: not read, not written),
                                         * and the distortion's output 0 for 0 (the measured curves 1-4 may give a
                                         * constant: the effects after it would then settle on a level of their own) */
{
    int t = s->patch[PB + 100];
    (void)t;                            /* (CLEANER: the curves 1-4 give 0 for 0: sy_d14_s) */
    return !FX_CH_ON(s) || (fxq_small(s->ch_buf[0], SY_CH_N) && fxq_small(s->ch_buf[1], SY_CH_N));
}
/* B's send at rest held at zeros (mx_bz) once B's path to the space keeps nothing above 2^-126 (the chorus's buffer,
 * the distortion's filter and hold states: zero or subnormal), so that its run on zeros could give the space nothing
 * but subnormals, which a sum with any sample of A above ~2^-102 absorbs whole: the space then gets what it got, to
 * the bit in practice (its 16-bit delay rounds the same). Looked at every FXQ_SUBN blocks while B rests and sends */
#define FXQ_SUB(u) (((u) & 0x7f800000u) == 0u)
#define FXQ_SUBN 32
static int fxq_sub(const float *x, int n)
{
    const uint32_t *u = (const uint32_t *)(const void *)x;
    int i;
    for (i = 0; i < n; i++) if (!FXQ_SUB(u[i])) return 0;
    return 1;
}
void sy_fx_quiet(sy_synth *s, int sp, float *l, float *r)   /* a block skipped: what sy_fx_render would leave
                                         * besides the effects' states (the gain ramp's start, the send's wet for part
                                         * A). sp: part A's space runs, so it takes B's send, if B sends: then B's path
                                         * to it runs as it would (from zeros: the distortion's curves 1-5 and 8 give
                                         * 0 for 0 and keep nothing; the others run), into l, r (scratch), so the space
                                         * gets the very same signal (it rounds to 16 bits: a different tail far below
                                         * hearing would round differently there), until that path holds subnormals
                                         * at most: then zeros (mx_bz, above; A's space may rest then too, sy_fx_rest_*);
                                         * the phaser, the EQ and B's output stay skipped */
{
    static uint8_t look;
    float dry = s->dry_g, wet = 0.f, sv;
    int i, t = s->patch[PB + 100];
    SY_FAR(fx_vals)(s);
    sv = s->send < 0 ? FXV(s, 113) : (float)s->send;
#ifdef SY_TI_MXB
    { float q[3]; SY_FAR(ti_mx_sends)(s, q); sv = q[0]; }
    SY_FAR(ti_mx_rest)();
#endif
    if (sv > 0.f) SY_FAR(send_law)(sv, &dry, &wet);
    s->mx_wb = wet;
    if (sp && wet > 0.f && !s->mx_bz && !(++look & (FXQ_SUBN - 1))
        && fxq_sub(s->ds_hp, 2) && fxq_sub(s->ds_lp, 2) && fxq_sub(s->ds_hold, 2)
        && (!FX_CH_ON(s) || (fxq_sub(s->ch_buf[0], SY_CH_N) && fxq_sub(s->ch_buf[1], SY_CH_N)))) {
        for (i = 0; i < SY_BLOCK; i++) s->mx_bl[i] = s->mx_br[i] = 0.f;
        s->mx_bz = 1;
    }
    if (sp && wet > 0.f && !s->mx_bz) {
        float g0 = s->part_g_prev;
        for (i = 0; i < SY_BLOCK; i++) l[i] = r[i] = 0.f;
        if (t == 6 || t == 7 || t >= 9) {
            SY_FAR(distortion)(s, l, r);
            SY_FAR(gain_ramp)(l, r, l, r, g0, (s->part_g - g0) * (1.f / SY_BLOCK));
        }
        if (FX_CH_ON(s)) {
            if (s->fx_rmp & 1) SY_FAR(chorus_rmp)(s, l, r);   /* (as sy_fx_render) */
            else SY_FAR(chorus)(s, l, r);
        }
        for (i = 0; i < SY_BLOCK; i++) { s->mx_bl[i] = l[i]; s->mx_br[i] = r[i]; }
    } else if (FX_CH_ON(s)) s->ch_w = FX_POS(s->ch_w + SY_BLOCK);   /* (the chorus's write position as it would be: its reads take
                                         * the position in float, their fraction's rounding depends on it) */
    s->part_g_prev = s->part_g;
}
#endif
