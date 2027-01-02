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

#ifdef SY_ROM_WAVES
/* (1.0.29) the waves 2 .. 63 and the 100 tables' frames in the image: harmonics MEASURED on the reference's audio output, one
 * dry oscillator at a time (sets dw, or, ow; tools/waves). The designed waves they replace: below, not compiled */
#include "sy_rom_waves.h"
#define SY_ROM_0 1024                   /* (the first table frame's wave id) */
int sy_rom_table(int t, int *n)         /* table t's first frame's wave id and how many it has: 0 no such table */
{
    if ((uint32_t)t >= SY_ROM_TABLES) return 0;
    *n = ROM_NUM[t];
    return SY_ROM_0 + ROM_FIRST[t];
}
SY_COLD static int rom_harm(int id, float *amp, float *phs)   /* wave id's harmonics, amp as it plays: how many, 0 no such wave */
{
    const int k = id >= SY_ROM_0 && id < SY_ROM_0 + SY_ROM_FRAMES ? id - SY_ROM_0 + 62 : id >= 2 && id <= 63 ? id - 2 : -1;
    const uint8_t *u;
    uint32_t acc, nb = 0;
    float top, c2, c3;
    int n, last;
    if (k < 0) return 0;
    u = ROM_REC + 2u * ROM_OFF[k];
    last = u[0]; top = -0.25f * (float)u[1]; c2 = top - 0.5f * (float)u[2]; c3 = top - 0.5f * (float)u[3];
    acc = 0; u += 4;
    for (n = 1; n <= 127; n++) amp[n] = phs[n] = 0.f;
    for (n = 1; n <= last; n++) {
        const uint32_t lb = n <= 32 ? 7 : n <= 64 ? 6 : 5, pb = n <= 32 ? 5 : n <= 64 ? 4 : 2;
        uint32_t l;
        while (nb < 13u) { acc |= (uint32_t)*u++ << nb; nb += 8; }
        if (!(acc & 1u)) { acc >>= 1; nb--; continue; }
        acc >>= 1; l = acc & ((1u << lb) - 1u); acc >>= lb;
        phs[n] = (float)(acc & ((1u << pb) - 1u)) / (float)(1u << pb); acc >>= pb; nb -= 1u + lb + pb;
        amp[n] = FDB2LIN(n <= 32 ? top - 0.5f * (float)(127u - l) : n <= 64 ? c2 - (float)(63u - l) : c3 - 2.f * (float)(31u - l));
    }
    return last > 64 ? 127 : 64;
}
#ifdef SY_TI_WTL
/* a table's constant, all its frames alike, 1 / 1024 of a sine's peak (MEASURED, dc: the pitch a sine under FM mode 2 goes up by); heard where a
 * grain reads the wave slowly. The other tables: none */
static const int8_t ROM_DC[65] = {0, 0, 0, 0, 0, 0, 0, 39, 0, 0, 12, 0, -7, 0, 0, 0, 0, 16, 0, -33, -29, -12, 10, -8, 0, 0, 14, -9, 0, 10, 61, 0, 27, 12, 93, 0, -8, 0, -20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10};
SY_COLD float sy_wave_dc(int t) { return t >= 0 && t < 65 ? (float)ROM_DC[t] * (1.f / 1024.f) : 0.f; }
SY_COLD int sy_rom_which(int id)         /* the table a frame's wave id lies in, -1 none */
{
    int t = 0;
    if (id < SY_ROM_0 || id >= SY_ROM_0 + SY_ROM_FRAMES) return -1;
    while (t < SY_ROM_TABLES - 1 && ROM_FIRST[t + 1] <= id - SY_ROM_0) t++;
    return t;
}
#define rom_dc(id) (0.147062f * sy_wave_dc(sy_rom_which(id)))
SY_COLD static int rom_edges(int id, float *p, float *h)   /* a table frame's jumps, 6 at most: where (turns) and how high */
{
    const int k = id - SY_ROM_0;
    const uint8_t *u = ROM_ED;
    int i, n;
    if (k < 0 || k >= SY_ROM_FRAMES) return 0;
    for (i = 0; i < k; i++) u += 3u * ROM_EN[i];
    n = ROM_EN[k];
    for (i = 0; i < n; i++, u += 3) {
        p[i] = (float)(u[0] | (u[1] & 15) << 8) * (1.f / 4096.f);
        h[i] = ROM_EH * FDB2LIN(-0.5f * (float)u[2]) * (u[1] & 128 ? -1.f : 1.f);
    }
    return n;
}
#endif
void sy_waves_harm(int id, float *amp, float *phs)   /* (the app's: 64 harmonics) */
{
    static float a[128] SY_WORK_ATTR, p[128] SY_WORK_ATTR;
    int n;
    rom_harm(id, a, p);
    for (n = 0; n <= 64; n++) { amp[n] = n ? a[n] : 0.f; phs[n] = n ? p[n] : 0.f; }
}
#else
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

#endif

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
/* (1.0.29) what a harmonic n of a table loses by being read along a straight line (sinc^2(n / pts)), given back */
static float wv_gain(int n, int pts)
{
    const float x = (float)n / (float)(2 * pts), q = FSIN2PI(x) / (SY_2PI * x);   /* sin(pi n / pts) / (pi n / pts) */
    return 1.f / (q * q);
}
static void wv_sum(float *o, float a, float b, int n, int pts)   /* o += a sin(n t) + b cos(n t), t over pts points and the one after */
{
    const float ds = FSIN2PI((float)n / (float)pts), dc = FSIN2PI((float)n / (float)pts + 0.25f);
    float s = 0.f, c = 1.f;
    int i;
    if (a == 0.f && b == 0.f) return;
    for (i = 0; i <= pts; i++) {
        const float s1 = s * dc + c * ds;
        o[i] += a * s + b * c;
        c = c * dc - s * ds; s = s1;
    }
}
static int wv_harm(int id, float *amp, float *phs, float *trim)   /* a wave's harmonics (how many are read); *trim > 0: its peak
                                         * is to be made this, 0: amp is as it plays */
{
    const uint8_t *u = sy_user_wave && id < 1024 ? sy_user_wave(id) : 0;
    int n;
    *trim = 0.f;
    if (u) { n = uw_harm(u, amp, phs); *trim = FDB2LIN(UW_TRIM_DB(u)); return n; }
#ifdef SY_ROM_WAVES
    n = rom_harm(id, amp, phs);
    if (n) return n;
#else
    if (id <= 63) { sy_waves_harm(id, amp, phs); return 64; }
#endif
    for (n = 1; n <= 64; n++) amp[n] = phs[n] = 0.f;   /* (a table's frame not there: a sine) */
    amp[1] = 1.f;
    return 64;
}
void sy_waves_build(sy_wtab_t *w, int id)   /* a classic wave, 2 .. 63 (a table's frames: sy_waves_job) */
{
    float *const amp = uh.amp, *const phs = uh.phs;
    float trim;
    int n, lvl, i;
    const int src = wv_harm(id, amp, phs, &trim);
#ifdef SY_TI_WTL
    w->fr[0] = w->fr[1] = -1;
#endif
    w->hi = 1;
    for (lvl = 0; lvl < SY_WAVE_LEVELS; lvl++) {
        const int pts = SY_WC_N(lvl), top = SY_WT_LVL(lvl) < src ? SY_WT_LVL(lvl) : src;
        float *o = w->tab + SY_WC_AT(lvl);
        for (i = 0; i <= pts; i++) o[i] = 0.f;
        for (n = 1; n <= top; n++) { const float a = amp[n] * wv_gain(n, pts); wv_sum(o, a * FSIN2PI(phs[n] + 0.25f), a * FSIN2PI(phs[n]), n, pts); }
    }
    if (trim > 0.f) {                   /* (the user wave's peak: level 0's, all levels by the same) */
        float pk = 1e-9f;
        for (i = 0; i <= SY_WC_N(0); i++) if (sy_absf(w->tab[i]) > pk) pk = sy_absf(w->tab[i]);
        for (i = 0; i < SY_WT_FL; i++) w->tab[i] *= trim / pk;
    }
}

#ifdef SY_TI_WTL
/* A table's frame made in slices (InfeKTIr 1.0.12: in one go it cost a block its time): one job at a time; a call of
 * sy_waves_job_step does about WJ_P points' worth of sums and returns; the table keeps its old levels until one is whole.
 * (1.0.11 .. 1.0.28 made the grain and formant models' sound here as one wave for the newest note, 96 harmonics at most; now
 * every voice plays its grains itself, sy_voice.c gr_run. 1.0.29: an oscillator's two frames in its own table, so that both may
 * play one, and osc 3 keeps its wave) */
#ifndef WJ_P
#define WJ_P 8192
#endif
SY_WORK_ATTR static struct {
    float y[SY_WC_N(0) + 1], A[128], B[128];
    float trim, pk[4];                  /* (the last waves' peaks, by id: the whole wave is summed for its peak once) */
    int16_t pkid[4];
    sy_wtab_t *w;
    const void *owner;
    int16_t id;
    uint8_t ph, n, lvl, src, pkn, q, ne;
    float ep[6], eh[6], dc;             /* the frame's jumps, its constant */
} wj;
void sy_waves_job_forget(void) { int k; for (k = 0; k < 4; k++) wj.pkid[k] = 0; }   /* (a wave's record changed) */
int sy_waves_job_owner(const void *owner) { return wj.ph != 0 && wj.owner == owner; }
int sy_waves_job_busy(void) { return wj.ph != 0; }
void sy_waves_job_cancel(const void *owner) { if (wj.owner == owner) wj.ph = 0; }
void sy_waves_job(sy_wtab_t *w, int q, const void *owner, int id)
{
    int i;
    if (w->hi != 2) { w->hi = 2; w->id = w->fr[0] = w->fr[1] = -1; for (i = 0; i < SY_WT_FL; i++) w->tab[i] = 0.f; }
    for (i = 0; i <= SY_WAVE_N; i++) wj.y[i] = 0.f;
    wj.w = w; wj.owner = owner; wj.id = (int16_t)id; wj.q = (uint8_t)q;
    wj.n = 1; wj.lvl = 0; wj.src = 0;
    wj.ph = 1;
}
void sy_waves_job_c(sy_wtab_t *w, const void *owner, int id)   /* (1.0.30) a classic wave, sy_waves_build's, in slices */
{
    float trim;
    int i;
    wj.src = (uint8_t)wv_harm(id, uh.amp, uh.phs, &trim);
    if (trim > 0.f) { sy_waves_build(w, id); w->id = (int16_t)id; return; }   /* (a user's wave, its level by its peak: at once) */
    for (i = 0; i <= SY_WC_N(0); i++) wj.y[i] = 0.f;
    for (i = 1; i <= wj.src; i++) { wj.A[i] = uh.amp[i] * FSIN2PI(uh.phs[i] + 0.25f); wj.B[i] = uh.amp[i] * FSIN2PI(uh.phs[i]); }
    wj.w = w; wj.owner = owner; wj.id = (int16_t)id;
    wj.n = 1; wj.lvl = 0; wj.ph = 3;
}
int sy_wj_pts = WJ_P;                   /* (1.0.29) what a step may take: app.c goes by the room its block has left */
#ifdef SY_ROM_WAVES
SY_COLD static void wj_edges(float s)    /* the jumps' own harmonics, as far as the frame's go, s times into the sums' factors */
{
    int k, i;
    for (k = 0; k < wj.ne; k++) {
        const float y = wj.ep[k] - (float)(int)wj.ep[k], c1 = FSIN2PI(y + 0.25f), s1 = FSIN2PI(y);
        float c = c1, t = s1;
        for (i = 1; i <= wj.src; i++) { /* (turned on a step at a time: two sines a harmonic cost half a block on the FM-1) */
            const float a = s * wj.eh[k] * (1.f / 3.14159265f) * wv_gain(i, SY_WAVE_N) / (float)i, u = c * c1 - t * s1;
            wj.A[i] += a * c; wj.B[i] -= a * t;
            t = t * c1 + c * s1; c = u;
        }
    }
}
#endif
/* (1.0.30) the grains' frames an octave and two up, as the reference loses there (MEASURED, lv, within 0.3 dB): a sample's own width,
 * and two octaves up a pair's mean too; from three on the straight lines over 64 points, as they are */
SY_COLD static float wg_gain(int n, int l)
{
    const float x = (float)n * (l == 1 ? 250.f / 44100.f : 500.f / 44100.f), y = 3.14159265f * x;
    float g = FSIN2PI(0.5f * x) / y * wv_gain(n, SY_WG_N(l)) / wv_gain(n, SY_WAVE_N);
    if (l == 2) g *= FSIN2PI(0.25f + (float)n * (1.f / 256.f));
    return g;
}
int sy_waves_job_step(void)             /* 1: more to do; 0: none running, or this call ended it */
{
    float *const amp = uh.amp, *const phs = uh.phs, t2;
    int i, k, budget = sy_wj_pts;
    if (!wj.ph) return 0;
    if (wj.ph == 1) {                   /* a custom frame's level goes by its peak: first the wave summed whole for it, unless known */
        const int src = wv_harm(wj.id, amp, phs, &t2);
        float g = 1.f;
        for (k = 0; k < 4 && wj.pkid[k] != wj.id; k++) {}
        if (t2 > 0.f && k == 4) {
            const int n1 = wj.n + WJ_P / SY_WAVE_N - 1 > src ? src : wj.n + WJ_P / SY_WAVE_N - 1;
            for (i = wj.n; i <= n1; i++) wv_sum(wj.y, amp[i] * FSIN2PI(phs[i] + 0.25f), amp[i] * FSIN2PI(phs[i]), i, SY_WAVE_N);
            wj.n = (uint8_t)(n1 + 1);
            if (wj.n > src) {
                float pk = 1e-9f;
                for (i = 0; i <= SY_WAVE_N; i++) { if (sy_absf(wj.y[i]) > pk) pk = sy_absf(wj.y[i]); wj.y[i] = 0.f; }
                wj.pkn = (uint8_t)((wj.pkn + 1) & 3);
                wj.pk[wj.pkn] = pk; wj.pkid[wj.pkn] = wj.id; wj.n = 1;
            }
            return 1;
        }
        if (t2 > 0.f) g = t2 / wj.pk[k];
        for (i = 1; i <= src; i++) {
            const float a = g * amp[i] * wv_gain(i, SY_WAVE_N);   /* (the harmonics were read on 256 points) */
            wj.A[i] = a * FSIN2PI(phs[i] + 0.25f); wj.B[i] = a * FSIN2PI(phs[i]);
        }
        wj.src = (uint8_t)src;
#ifdef SY_ROM_WAVES
        wj.ne = wj.w->shp ? (uint8_t)rom_edges(wj.id, wj.ep, wj.eh) : 0;
        wj.dc = wj.w->shp == 1 ? rom_dc(wj.id) : 0.f;   /* (1.0.30: none under the grains, MEASURED, fsh) */
        wj_edges(-1.f);                 /* (the whole level: the wave without its jumps, then the jumps themselves) */
#endif
        wj.n = 1; wj.ph = 2;
        return 1;
    }
    if (wj.ph == 3) {
        while (budget > 0 && wj.lvl < SY_WAVE_LEVELS) {
            const int pts = SY_WC_N(wj.lvl), top = SY_WT_LVL(wj.lvl) < wj.src ? SY_WT_LVL(wj.lvl) : wj.src;
            for (; wj.n <= top && budget > 0; wj.n++, budget -= pts) { const float g = wv_gain(wj.n, pts); wv_sum(wj.y, g * wj.A[wj.n], g * wj.B[wj.n], wj.n, pts); }
            if (wj.n > top) {
                float *const o = wj.w->tab + SY_WC_AT(wj.lvl);
                for (i = 0; i <= pts; i++) { o[i] = wj.y[i]; wj.y[i] = 0.f; }
                wj.lvl++; wj.n = 1;
            }
        }
        if (wj.lvl < SY_WAVE_LEVELS) return 1;
        wj.w->id = wj.id; wj.w->hi = 1; wj.w->stale = 0;
        wj.ph = 0;
        return 0;
    }
    while (budget > 0 && wj.lvl < SY_WAVE_LEVELS) {   /* the levels: summed aside, a whole level into the table at once */
        const int g2 = wj.w->shp == 2, pts = g2 ? SY_WG_N(wj.lvl) : SY_WF_N(wj.lvl), full = SY_WF_N(wj.lvl) / 2 - !(g2 && wj.lvl && wj.lvl < 6), top = full > wj.src ? wj.src : full;
        for (; wj.n <= top && budget > 0; wj.n++, budget -= pts) {
            const float g = g2 && (wj.lvl == 1 || wj.lvl == 2) ? wg_gain(wj.n, wj.lvl) : 1.f;
            wv_sum(wj.y, g * wj.A[wj.n], g * wj.B[wj.n], wj.n, pts);
        }
        if (wj.n > top) {
            float *o = wj.w->tab + (wj.q ? SY_WT_FS(wj.w->shp) : 0) + (g2 ? SY_WG_AT(wj.lvl) : SY_WF_AT(wj.lvl));
#ifdef SY_ROM_WAVES
            if (wj.lvl == 0) {          /* (1.0.29) the jumps, sharp: a grain that reads its wave slowly has its highs from them
                                         * (MEASURED, hk: a table's harmonics go on far past the 127 held here) */
                uint8_t *const e = SY_WF_ED(wj.w->tab, wj.q, wj.w->shp);
                for (i = 0; i < 256; i++) e[i] = 0;
                for (k = 0; k < wj.ne; k++) {
                    const float x = wj.ep[k] * 256.f;
                    const int j = (int)x & 255, m = e[j] ? e[j] : k + 1;   /* (two in one step: as one) */
                    float *const q = (float *)(void *)(e + 256 + 8 * m);
                    if (!e[j]) { e[j] = (uint8_t)m; q[0] = x - (float)(int)x; q[1] = 0.f; }
                    q[1] += wj.eh[k];
                    for (i = 0; i <= pts; i++) {
                        const float d = (float)(i & 255) * (1.f / 256.f) - wj.ep[k];
                        wj.y[i] += wj.eh[k] * (0.5f - (d < 0.f ? d + 1.f : d));
                    }
                }
                wj_edges(1.f);
            }
#endif
            for (i = 0; i <= pts; i++) { o[i] = wj.y[i] + wj.dc; wj.y[i] = 0.f; }
#ifdef SY_ROM_WAVES
            if (wj.lvl == 0) budget -= wj.ne * 512;   /* (the jumps' share) */
#endif
            wj.lvl++; wj.n = 1;
        }
    }
    if (wj.lvl < SY_WAVE_LEVELS) return 1;
    wj.w->fr[wj.q] = wj.id; wj.w->stale = 0;
    wj.ph = 0;
    return 0;
}
#endif

/* the sub oscillator's two shapes: odd harmonics 1-11, 1/n and 1/n^2 (osc.json sub: the reference's lines match
 * these up to the 11th; the lab's analysis itself rolls them off); unit fundamental */
