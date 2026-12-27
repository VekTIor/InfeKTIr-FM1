/* SPDX-License-Identifier: GPL-3.0-only */
/* The oscillator waves 2-63, designed for this engine from the coarse character sheet: only
 * the octave-band energies (3 dB steps) and the words are used, never harmonic amplitudes or phases of the
 * reference (there are none in this repository). The method is this project's own: within each octave band the
 * band's energy is spread over its harmonics with a tilt chosen by the words (smooth: steep, buzzy: flat with a
 * seeded jitter, else 1/n), weighted by the parity words (mostly odd / even dominate), with seeded phases. Each
 * wave is built as SY_WAVE_LEVELS band-limited tables (64, 32, ... 1 harmonics) at its measured level.
 * Since 0.90 these designed waves are the factory waves of the FM-1 builds (they replace the measured tables, which
 * are gone); a slot of the user wave bank (sy_user_wave, the app's) replaces one by the
 * player's own 64 harmonics. */
#include "sy_int.h"

const uint8_t *(*sy_user_wave)(int id);  /* the app's user wave bank: id's record (SY_UWAVE_LEN bytes) or 0 */

/* waves 2-63: octave-band energies (dB re the total; h1, h2-3, h4-7, h8-15, h16-31, h32-64), character flags
 * (1 mostly odd, 2 even dominate, 4 few/smooth, 8 dense/buzzy) and the brightness, from the development notes */
static const int8_t WAVE_BANDS[62][6] = {
    {0, -9, -18, -18, -24, -15},   /* 2 */
    {-3, -6, -9, -9, -15, -27},   /* 3 */
    {-3, -6, -12, -15, -18, -24},   /* 4 */
    {-6, -9, -3, -12, -15, -21},   /* 5 */
    {-9, -3, -6, -9, -18, -18},   /* 6 */
    {-6, -3, -12, -12, -9, -30},   /* 7 */
    {0, -9, -27, -18, -27, -30},   /* 8 */
    {-3, -3, -15, -12, -18, -51},   /* 9 */
    {-3, -3, -15, -18, -24, -27},   /* 10 */
    {-3, -3, -18, -15, -27, -27},   /* 11 */
    {-6, -15, -3, -15, -9, -12},   /* 12 */
    {-3, -45, -3, -18, -36, -27},   /* 13 */
    {-51, -33, 0, -9, -9, -24},   /* 14 */
    {-30, -6, -3, -6, -18, -30},   /* 15 */
    {-6, -15, -6, -9, -9, -12},   /* 16 */
    {-21, -3, -9, -9, -9, -18},   /* 17 */
    {-3, -6, -15, -6, -15, -42},   /* 18 */
    {-21, -9, -3, -9, -9, -18},   /* 19 */
    {-9, -6, -3, -12, -12, -15},   /* 20 */
    {-6, -6, -3, -9, -12, -24},   /* 21 */
    {-9, -3, -6, -12, -15, -24},   /* 22 */
    {-24, -15, -6, -6, -6, -6},   /* 23 */
    {-3, -6, -15, -15, -15, -12},   /* 24 */
    {-3, -6, -9, -18, -15, -27},   /* 25 */
    {-18, -6, -3, -9, -9, -9},   /* 26 */
    {-21, -9, -3, -9, -9, -12},   /* 27 */
    {-12, -6, -6, -6, -9, -18},   /* 28 */
    {-6, -3, -9, -9, -33, -66},   /* 29 */
    {-3, -12, -12, -6, -21, -39},   /* 30 */
    {0, -9, -12, -15, -36, -39},   /* 31 */
    {-3, -15, -6, -12, -21, -36},   /* 32 */
    {0, -9, -15, -12, -21, -36},   /* 33 */
    {0, -27, -12, -15, -18, -54},   /* 34 */
    {-9, -3, -15, -12, -15, -15},   /* 35 */
    {0, -12, -12, -21, -21, -27},   /* 36 */
    {-6, -6, -6, -6, -18, -36},   /* 37 */
    {-3, -6, -18, -18, -18, -33},   /* 38 */
    {-3, -6, -12, -12, -18, -33},   /* 39 */
    {-3, -9, -6, -12, -15, -18},   /* 40 */
    {-54, -3, -6, -6, -18, -39},   /* 41 */
    {-54, 0, -15, -9, -27, -33},   /* 42 */
    {-54, -3, -9, -9, -3, -21},   /* 43 */
    {-39, -6, -3, -39, -30, -39},   /* 44 */
    {-66, -6, -9, -6, -3, -15},   /* 45 */
    {-72, -9, -6, -12, -3, -21},   /* 46 */
    {-9, -6, -3, -12, -12, -18},   /* 47 */
    {-60, -3, -12, -6, -6, -18},   /* 48 */
    {-3, -15, -9, -6, -9, -18},   /* 49 */
    {-3, -36, -6, -6, -12, -12},   /* 50 */
    {-66, -42, 0, -21, -15, -9},   /* 51 */
    {-36, -3, -30, -3, -9, -33},   /* 52 */
    {-3, -9, -12, -6, -9, -15},   /* 53 */
    {-3, -9, -21, -12, -6, -6},   /* 54 */
    {-51, -9, -15, -3, -6, -6},   /* 55 */
    {-36, -18, -3, -9, -9, -15},   /* 56 */
    {-24, -12, -6, -9, -3, -18},   /* 57 */
    {-24, -3, -12, -6, -9, -9},   /* 58 */
    {-15, -3, -18, -3, -12, -15},   /* 59 */
    {0, -30, -27, -24, -18, -18},   /* 60 */
    {0, -30, -33, -27, -24, -15},   /* 61 */
    {-3, -21, -39, -33, -6, -6},   /* 62 */
    {-3, -24, -9, -9, -9, -21},   /* 63 */
};
static const uint8_t WAVE_FLAGS[62] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 4, 8, 10, 0, 10, 1, 10, 8, 8, 8, 8, 8, 1, 8, 8, 8, 4, 1, 5, 0, 1, 1, 0, 1, 0, 0, 0, 8, 10, 10, 10, 8, 10, 10, 0, 10, 0, 0, 8, 10, 0, 0, 10, 10, 0, 8, 8, 1, 1, 0, 0};

/* the waves' levels against the sine (dB; rest.json osc3, one RMS figure per wave) and their odd / even energy ratio
 * (dB, 3 dB steps; waves_coarse.json) */
static const int8_t WAVE_LEVEL_DB10[62] = {-41, -70, -39, -60, -54, -66, -16, -41, -38, -47, -59, -22, -56, -44, -73, -38, -47, -39, -69, -53, -55, -95, -71, -53, -63, -86, -78, -59, -48, -34, -48, -36, -17, -61, -36, -63, -22, -47, -28, -46, -25, -34, -25, -36, -37, -26, -36, -34, -41, -31, -45, -43, -44, -38, -31, -31, -32, -33, -21, -33, -61, -54};
static const int8_t WAVE_ODD_EVEN_DB[62] = {9, 6, 6, 6, 0, 0, 9, 3, 0, 3, 3, 0, -6, -18, 3, -9, 12, -9, 0, -3, 0, -3, 3, 9, -3, -6, 0, 3, 12, 12, 3, 9, 9, 0, 12, 3, 6, 3, 3, -27, -39, -42, -3, -45, -42, -6, -12, 0, 0, -3, -27, 0, 0, -39, -18, -3, -3, -3, 15, 21, 3, 6};

/* InfeKTIr 1.0.26: each wave's turn against the saw (1/256 cycle, one figure for all its harmonics). A wave alone
 * sounds the same whatever its phases, but half mixed with the saw (the shape under 64) it adds to the saw or takes from
 * it: with every fundamental in the saw's phase ours were 1.8 dB over the reference in the mean, up to 6. From ONE level
 * per wave (tools/titest wav_tests: the half mix's RMS; of the two turns that give it, the one nearer in level under
 * sync, sgn_tests; 24, alike there, by a patch that syncs it to
 * wave 49), as the levels above; no phase or
 * harmonic of the reference is known here. Left: 0.1 dB in the mean, 1.8 at most (13) */
#ifdef INFEKTIR
static const uint8_t WAVE_TURN[62] = {
    18, 84, 19, 34, 58, 14, 222, 137, 175, 157, 194, 115, 0, 90, 192, 0,
    60, 0, 220, 218, 57, 229, 85, 177, 181, 205, 223, 72, 115, 41, 117, 40,
    19, 253, 163, 55, 231, 182, 197, 41, 190, 219, 243, 239, 23, 203, 244, 113,
    17, 226, 3, 120, 0, 44, 210, 13, 29, 97, 217, 194, 115, 120};
#endif

static float hash01(uint32_t x)          /* a seeded value in [0, 1) */
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return (float)(x >> 8) * (1.f / 16777216.f);
}

void sy_waves_harm(int id, float *amp, float *phs)   /* the designed wave id's harmonics: amp[1..64] at the
                                         * wave's level (as its table holds it), phs[1..64] (cycles: sin 2 pi (n t + phs)) */
{
    int band, n;
    float tot = 0.f, scale;
    const int8_t *bd = WAVE_BANDS[id - 2];
    int fl = WAVE_FLAGS[id - 2];
    for (n = 0; n <= 64; n++) amp[n] = 0.f;
    for (band = 0; band < 6; band++) {
        int lo = 1 << band, hi = band == 5 ? 64 : (2 << band) - 1;
        float e = FDB2LIN((float)bd[band]), sum = 0.f;     /* energy 10^(dB/10) */
        e = e * e;
        for (n = lo; n <= hi; n++) {
            float t = (fl & 4) ? 2.f : (fl & 8) ? 0.f : 1.f, wgt;
            wgt = FEXP2(-t * FLOG2((float)n));                    /* n^-tilt (power) */
            if (fl & 8) wgt *= 0.5f + hash01((uint32_t)(id * 131 + n));
            if ((fl & 1) && !(n & 1)) wgt *= 0.1f;
            if ((fl & 2) && (n & 1)) wgt *= 0.1f;
            amp[n] = wgt;
            sum += wgt;
        }
        for (n = lo; n <= hi; n++) amp[n] = sy_sqrt(amp[n] / sum * e * 2.f);   /* a^2/2 = the share */
    }
    {                                   /* the odd / even energy ratio as measured */
        float eo = 0.f, ee = 0.f, r = FDB2LIN((float)WAVE_ODD_EVEN_DB[id - 2]), t, so, se;
        r *= r;
        for (n = 1; n <= 64; n++) { if (n & 1) eo += amp[n] * amp[n]; else ee += amp[n] * amp[n]; }
        t = eo + ee;
        so = eo > 0.f ? sy_sqrt(t * r / (1.f + r) / eo) : 1.f;
        se = ee > 0.f ? sy_sqrt(t / (1.f + r) / ee) : 1.f;
        for (n = 1; n <= 64; n++) amp[n] *= (n & 1) ? so : se;
    }
    amp[0] = phs[0] = 0.f;
    for (n = 1; n <= 64; n++) { tot += 0.5f * amp[n] * amp[n]; phs[n] = n == 1 ? 0.f : hash01((uint32_t)(id * 7919 + n * 104729)); }
    scale = sy_sqrt(0.5f / tot) * FDB2LIN((float)WAVE_LEVEL_DB10[id - 2] * 0.1f);   /* (its RMS: the measured level) */
    for (n = 1; n <= 64; n++) amp[n] *= scale;
#ifdef INFEKTIR
    for (n = 1; n <= 64; n++) phs[n] += (float)WAVE_TURN[id - 2] * (1.f / 256.f);
#endif
}

static float half2f(uint32_t h)          /* an IEEE half float (no infinities or NaNs expected: read as large) */
{
    const int e = (int)(h >> 10 & 31u);
    float v = (float)(e ? (h & 1023u) | 1024u : h & 1023u);
    int x = e ? e - 25 : -24;
    while (x > 0) { v *= 2.f; x--; }
    while (x < 0) { v *= 0.5f; x++; }
    return (h & 0x8000u) ? -v : v;
}

/* A table's frame (the short record, u[11] 0xC8): its level. MEASURED on the reference (the working folder's fo1, a rich
 * table and one of single harmonics, four notes, against a plain saw on both sides): a frame plays at its own peak x
 * -16.65 dB; the record's trim is the frame's peak in dB (the page's wtlTrim, 1.0.15). Until then every table was sent
 * at the same peak and played 8 to 21 dB over the reference */
#ifndef SY_WTL_DB
#define SY_WTL_DB -16.65f
#endif
/* (C9: a trim under -10 dB in steps of 2 dB, to -66: a quiet frame of a loud table; the older forms stop at -12.8) */
#define UW_TRIM_C9(v) ((v) < -100 ? -10.f + 2.f * (float)((v) + 100) : (float)(v) * 0.1f)
#define UW_TRIM_DB(u) ((u)[11] == 0xC9 ? UW_TRIM_C9((int8_t)(u)[SY_UW_TRIM]) + SY_WTL_DB : ((float)(int8_t)(u)[SY_UW_TRIM] * 0.1f + ((u)[11] == 0xC8 ? SY_WTL_DB : 0.f)))
/* A user wave's or a frame's record into amp and phs (1..127; the return: how many it holds). Three forms by byte 11:
 *   C9 (1.0.16)  127 harmonics in the short record's 140 bytes: bits, the low ones first, through bytes 0-9 and 12-139:
 *                8 and 8 the ceilings of harmonics 33-64 and 65-127, x -0.5 dB; then a harmonic at a time its level (0
 *                none) and its phase: 1-32 in 7 (0.6 dB a step under the top) and 5 bits, 33-64 in 5 (1.5 dB under the
 *                ceiling) and 5, 65-127 in 4 (2.5 dB) and 2. 0 dB is an amplitude of 2
 *   C8 (1.0.6)   64: a byte for the level (0 none, else 0.3 dB a step under the top), a byte for the phase
 *   else         64: a half float and a 16-bit phase each (the user wave bank's) */
SY_WORK_ATTR static struct { float amp[128], phs[128]; } uh;   /* (a wave's harmonics while it is built, by sy_waves_build and
                                         * sy_waves_job, both the audio's: a kilobyte off its stack) */
SY_COLD static int uw_harm(const uint8_t *u, float *amp, float *phs)
{
    const uint8_t *h = u + SY_UW_HARM;
    float tot = 0.f;
    int n, top = 64;
    if (u[11] == 0xC9) {
        uint32_t acc = 0, nb = 0, at = 0, k, f[2];
        float ceil2 = 0.f, ceil3 = 0.f;
        top = 127;
        for (n = -1; n <= 127; n++) {
            const uint32_t lb = n < 1 ? 4 : n <= 32 ? 7 : n <= 64 ? 5 : 4, pb = n < 1 ? 4 : n <= 64 ? 5 : 2;
            for (k = 0; k < 2; k++) {
                const uint32_t w = k ? pb : lb;
                if (nb < w) { acc |= (uint32_t)u[at] << nb; nb += 8; if (++at == 10) at = 12; }
                f[k] = acc & ((1u << w) - 1u); acc >>= w; nb -= w;
            }
            if (n < 1) { const float c = -0.5f * (float)(f[0] | f[1] << 4); if (n < 0) ceil2 = c; else ceil3 = c; continue; }
            amp[n] = !f[0] ? 0.f : 2.f * FDB2LIN(n <= 32 ? -0.6f * (float)(127u - f[0]) : n <= 64 ? ceil2 - 1.5f * (float)(31u - f[0]) : ceil3 - 2.5f * (float)(15u - f[0]));
            phs[n] = (float)f[1] / (float)(1u << pb);
            tot += amp[n];
        }
    } else if (u[11] == 0xC8) {
        for (n = 1; n <= 64; n++, h += 2) {
            amp[n] = h[0] ? 2.f * FDB2LIN(-0.3f * (float)(255 - h[0])) : 0.f;
            phs[n] = (float)h[1] * (1.f / 256.f);
            tot += amp[n];
        }
    } else
        for (n = 1; n <= 64; n++, h += 4) {
            amp[n] = half2f((uint32_t)h[0] | (uint32_t)h[1] << 8);
            if (!(amp[n] > 0.f) || amp[n] > 60000.f) amp[n] = 0.f;   /* (negative, NaN, infinite: none) */
            phs[n] = (float)((uint32_t)h[2] | (uint32_t)h[3] << 8) * (1.f / 65536.f);
            tot += amp[n];
        }
    if (!(tot > 0.f)) { amp[1] = 1.f; phs[1] = 0.f; }   /* (all silent: a sine) */
    return top;
}
void sy_waves_build(sy_wtab_t *w, int id)
{
    float *const amp = uh.amp, *const phs = uh.phs;
    float scale = 1.f, pk = 0.f;
    int n, lvl, i, src = 64;
    const uint8_t *u = sy_user_wave ? sy_user_wave(id) : 0;
    if (u) src = uw_harm(u, amp, phs);  /* a user wave: its harmonics; its level as the factory tables' (their peak at
                                         * full scale, as a sine's), then the record's trim */
    else if (id > 63) { for (n = 1; n <= 64; n++) amp[n] = phs[n] = 0.f; amp[1] = 1.f; }   /* (a table's frame not there: a sine) */
    else sy_waves_harm(id, amp, phs);
#ifdef SY_TI_WTL
    w->xk = 0;                          /* (the wave itself: sy_waves_model makes a model's of it) */
    w->hi = src > 64;                   /* (its levels hold SY_WT_LVL harmonics, not 64 >> level) */
#endif
    for (i = 0; i <= SY_WAVE_N; i++) {  /* (1.0.16: each point summed once, the smaller levels on the way) */
        const float t = (float)i / SY_WAVE_N;
        float y = 0.f;
        for (n = 1, lvl = SY_WAVE_LEVELS - 1; lvl >= 0; lvl--) {
            const int top = src > 64 ? SY_WT_LVL(lvl) : 64 >> lvl;
            for (; n <= top; n++) y += amp[n] * FSIN2PI((float)n * t + phs[n]);
            w->tab[lvl][i] = y * scale;
        }
        if (u && sy_absf(y) > pk) pk = sy_absf(y);
    }
    if (u) {                            /* (the user wave's peak: level 0's, all levels by the same) */
        scale = FDB2LIN(UW_TRIM_DB(u)) / (pk > 1e-9f ? pk : 1.f);
        for (lvl = 0; lvl < SY_WAVE_LEVELS; lvl++)
            for (i = 0; i <= SY_WAVE_N; i++) w->tab[lvl][i] *= scale;
    }
}

#ifdef SY_TI_WTL
/* The bigger model's other table models on the FM-1's small table oscillator (InfeKTIr 1.0.11; in slices from 1.0.12):
 * wave id made into the wave model xk >> 12 gives from it, in table w, so that the oscillator plays it as any wave. The
 * models as the S3 variant's oscillator runs them a sample at a time (sy_voice.c wt_run; MEASURED there,
 * docs/s3-port.md):
 *   3 Wave PWM          0.707 x (wave(t) - wave(t + d)), d = half a period x (1 - pulse width / 127)
 *   4, 6 simple         a raised cosine over the period x the wave run r times as fast about its middle
 *   5, 7 complex        two such grains of two periods, a period apart, each wave running from its grain's start
 * r = 2^(v / 12), v = (xk & 511) - 128 semitones: the Formant Shift for the grains; for the formants the caller has
 * taken the note out of it (the wave stands at C4 + the shift: synth.c WTL_XK), so their wave is one note's. The
 * wave has as many of its harmonics as r x them stays within SY_WM_TOP; the result's own harmonics (to that, its mean
 * dropped) are then laid into every level. (1.0.14: until then the wave was cut to a power of two of harmonics within
 * 64: with a table whose frame has only high ones a formant patch was silent on low notes, and the grains lost their
 * top octave. SY_WM_LVL: a model's levels hold 96, 64, 32 .. 2 harmonics, osc_setup picks them by the same.)
 * A job in slices (1.0.12: 1.0.11 made a wave in one go, the plain wave's 33 000 sines and this on top, in the audio's
 * block: a formant patch, which wants a wave for every new note, stuttered when played fast on the device). One job at
 * a time; a call of sy_waves_job_step does WJ_H harmonics' worth of sums (by rotation, no sine a point) and returns;
 * the table keeps its old wave until a level is whole, then takes it at once, level by level; its id and model are
 * set at the end. About thirteen calls a wave. */
#ifndef WJ_H
#define WJ_H 32
#endif
SY_WORK_ATTR static struct {
    float base[SY_WAVE_N + 1], y[SY_WAVE_N + 1], A[128], B[128];
    float trim, pk[4];                  /* (the last waves' peaks, by id: the whole wave is summed for its peak once) */
    int16_t pkid[4];
    sy_wtab_t *w;
    const void *owner;
    int16_t id, xk;
    uint8_t ph, n, lvl, user, top, pkn, pkk, src;
} wj;
void sy_waves_job_forget(void) { int k; for (k = 0; k < 4; k++) wj.pkid[k] = 0; }   /* (a wave's record changed) */
int sy_waves_job_owner(const void *owner) { return wj.ph != 0 && wj.owner == owner; }
int sy_waves_job_busy(void) { return wj.ph != 0; }
void sy_waves_job_cancel(const void *owner) { if (wj.owner == owner) wj.ph = 0; }
static void wj_sum(float *o, int n0, int n1, int pts)   /* o += the harmonics n0 .. n1 of A sin + B cos, at pts points */
{
    int n, i;
    for (n = n0; n <= n1; n++) {
        const float ds = FSIN2PI((float)n * (1.f / SY_WAVE_N)), dc = FSIN2PI((float)n * (1.f / SY_WAVE_N) + 0.25f), a = wj.A[n], b = wj.B[n];
        float s = 0.f, c = 1.f;
        if (a == 0.f && b == 0.f) continue;
        for (i = 0; i < pts; i++) {
            const float s1 = s * dc + c * ds;
            o[i] += a * s + b * c;
            c = c * dc - s * ds; s = s1;
        }
    }
}
void sy_waves_job(sy_wtab_t *w, const void *owner, int id, int xk)
{
    float *const amp = uh.amp, *const phs = uh.phs;
    float rho;
    const uint8_t *u = sy_user_wave ? sy_user_wave(id) : 0;
    const int model = xk >> 12;
    int n, i;
    wj.ph = 0;
    if (model < 3 || model > 7) { sy_waves_build(w, id); return; }
    wj.src = 64;
    if (u) {
        wj.src = (uint8_t)uw_harm(u, amp, phs);
        wj.trim = FDB2LIN(UW_TRIM_DB(u));
    } else if (id > 63) { for (n = 1; n <= 64; n++) amp[n] = phs[n] = 0.f; amp[1] = 1.f; }
    else sy_waves_harm(id, amp, phs);
    for (n = 1; n <= wj.src; n++) { wj.A[n] = amp[n] * FSIN2PI(phs[n] + 0.25f); wj.B[n] = amp[n] * FSIN2PI(phs[n]); }
    rho = model == 3 ? 1.f : sy_exp2((float)((xk & 511) - 128) * (1.f / 12.f));
    {   const float t = (float)SY_WM_TOP / rho; wj.top = (uint8_t)(t >= (float)wj.src ? wj.src : t < 1.f ? 1 : (int)t); }
    wj.pkk = 0; for (i = 0; i < 4; i++) if (u && wj.pkid[i] == id) wj.pkk = (uint8_t)(i + 1);
    for (i = 0; i <= SY_WAVE_N; i++) wj.base[i] = wj.y[i] = 0.f;
    wj.w = w; wj.owner = owner; wj.id = (int16_t)id; wj.xk = (int16_t)xk; wj.user = u != 0; wj.n = 1; wj.lvl = 0; wj.ph = 1;
}
int sy_waves_job_step(void)             /* 1: more to do; 0: none running, or this call ended it */
{
    const int model = wj.xk >> 12, v = (wj.xk & 511) - 128;
    int i, n1, budget = WJ_H;
    if (!wj.ph) return 0;
    if (wj.ph == 1) {                   /* the wave itself: its harmonics to top into base; whole into y for its peak
                                         * (its level), unless that is known */
        const int top = wj.top, whole = wj.user && !wj.pkk, end = whole ? wj.src : top, step = whole ? WJ_H / 2 : WJ_H;
        n1 = wj.n + step - 1 > end ? end : wj.n + step - 1;
        if (whole) wj_sum(wj.y, wj.n, n1, SY_WAVE_N + 1);
        if (wj.n <= top) wj_sum(wj.base, wj.n, n1 > top ? top : n1, SY_WAVE_N + 1);
        wj.n = (uint8_t)(n1 + 1);
        if (wj.n > end) {
            float pk = 0.f, sc = 1.f;
            if (whole) {
                for (i = 0; i <= SY_WAVE_N; i++) if (sy_absf(wj.y[i]) > pk) pk = sy_absf(wj.y[i]);
                wj.pkn = (uint8_t)((wj.pkn + 1) & 3); wj.pk[wj.pkn] = pk; wj.pkid[wj.pkn] = wj.id;
            } else if (wj.pkk) pk = wj.pk[wj.pkk - 1];
            if (wj.user) sc = wj.trim / (pk > 1e-9f ? pk : 1.f);
            for (i = 0; i <= SY_WAVE_N; i++) wj.base[i] *= sc;
            wj.ph = 2;
        }
        return 1;
    }
    if (wj.ph == 2) {                   /* the model's wave from it, a period at SY_WAVE_N points */
        const float *b = wj.base, rho = model == 3 ? 1.f : sy_exp2((float)v * (1.f / 12.f));
        const float d = 0.5f * (1.f - (float)((wj.xk & 511) > 127 ? 127 : (wj.xk & 511)) * (1.f / 127.f));
#define WM_AT(u, o) { float x_ = (u); int k_; x_ = (x_ - (float)(int)x_); if (x_ < 0.f) x_ += 1.f; x_ *= (float)SY_WAVE_N; k_ = (int)x_; \
                      if (k_ >= SY_WAVE_N) k_ = SY_WAVE_N - 1; (o) = b[k_] + (x_ - (float)k_) * (b[k_ + 1] - b[k_]); }
        for (i = 0; i < SY_WAVE_N; i++) {
            const float t = (float)i * (1.f / SY_WAVE_N);
            float p, q;
            if (model == 3) { WM_AT(t, p); WM_AT(t + d, q); wj.y[i] = 0.70710678f * (p - q); }
            else if (model == 4 || model == 6) { WM_AT(0.5f + (t - 0.5f) * rho, p); wj.y[i] = (0.5f - 0.5f * FSIN2PI(t + 0.25f)) * p; }
            else {
                WM_AT(t * rho, p); WM_AT((t + 1.f) * rho, q);
                wj.y[i] = (0.5f - 0.5f * FSIN2PI(0.5f * t + 0.25f)) * p + (0.5f - 0.5f * FSIN2PI(0.5f * (t + 1.f) + 0.25f)) * q;
            }
        }
#undef WM_AT
        wj.n = 1; wj.ph = 3;
        return 1;
    }
    if (wj.ph == 3) {                   /* its harmonics: A sin + B cos */
        int n;
        n1 = wj.n + WJ_H - 1 > SY_WM_TOP ? SY_WM_TOP : wj.n + WJ_H - 1;
        for (n = wj.n; n <= n1; n++) {
            const float ds = FSIN2PI((float)n * (1.f / SY_WAVE_N)), dc = FSIN2PI((float)n * (1.f / SY_WAVE_N) + 0.25f);
            float s = 0.f, c = 1.f, sa = 0.f, sb = 0.f;
            for (i = 0; i < SY_WAVE_N; i++) {
                const float s1 = s * dc + c * ds;
                sa += wj.y[i] * s; sb += wj.y[i] * c;
                c = c * dc - s * ds; s = s1;
            }
            wj.A[n] = sa * (2.f / SY_WAVE_N); wj.B[n] = sb * (2.f / SY_WAVE_N);
        }
        wj.n = (uint8_t)(n1 + 1);
        if (wj.n > SY_WM_TOP) { wj.n = 1; wj.lvl = 0; wj.ph = 4; for (i = 0; i <= SY_WAVE_N; i++) wj.base[i] = 0.f; }
        return 1;
    }
    while (budget > 0 && wj.lvl < SY_WAVE_LEVELS) {   /* the levels: summed aside, a whole level into the table at once */
        const int top = SY_WM_LVL(wj.lvl);
        n1 = wj.n + budget - 1 > top ? top : wj.n + budget - 1;
        wj_sum(wj.base, wj.n, n1, SY_WAVE_N + 1);
        budget -= n1 - wj.n + 1;
        wj.n = (uint8_t)(n1 + 1);
        if (wj.n > top) {
            float *o = wj.w->tab[wj.lvl];
            for (i = 0; i <= SY_WAVE_N; i++) { o[i] = wj.base[i]; wj.base[i] = 0.f; }
            wj.lvl++; wj.n = 1;
        }
    }
    if (wj.lvl < SY_WAVE_LEVELS) return 1;
    wj.w->id = wj.id; wj.w->xk = (uint16_t)wj.xk; wj.w->stale = 0;
    wj.ph = 0;
    return 0;
}
#endif

/* the sub oscillator's two shapes: odd harmonics 1-11, 1/n and 1/n^2 (osc.json sub: the reference's lines match
 * these up to the 11th; the lab's analysis itself rolls them off); unit fundamental */
