/* SPDX-License-Identifier: GPL-3.0-only */
/* SY_TI_WT (the S3 variant; included by synth.c): the bigger model's wavetable oscillator's tables.
 *
 * A table is a row of single-cycle frames (the player's own files: none are part of this repository). sy_ti_wt_load
 * takes the frames at 2048 samples each and keeps them band-limited for every octave of pitch: level L holds the
 * harmonics up to 512 >> L in frames of 2048 >> L samples (four samples to the highest harmonic, for the oscillator's
 * straight-line read), L = 0 .. 9. The levels of all frames lie one after another in an arena of SY_TI_WT_ARENA floats
 * (4092 a frame): a board has it in its large memory, the browser module in its own. DESIGN, this project's. */
#ifndef SY_TI_WT_ARENA
#define SY_TI_WT_ARENA (4u << 20)       /* floats: about ten tables of 100 frames */
#endif
#define WT_N 2048
#define WT_LEVELS 10
sy_ti_wt_t sy_ti_wt_tab[SY_TI_WT_TABLES];
static float wt_arena[SY_TI_WT_ARENA];
static uint32_t wt_used;

static void wt_fft(float *re, float *im, int n, int inv)    /* in place, radix 2; inv: the inverse, not scaled */
{
    int i, j = 0, len;
    for (i = 1; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (len = 2; len <= n; len <<= 1) {
        const float a = (inv ? 1.f : -1.f) / (float)len;
        int k;
        for (k = 0; k < len / 2; k++) {
            const float wr = sy_cos2pi((float)k * (a < 0.f ? -a : a)), wi = (a < 0.f ? -1.f : 1.f) * sy_sin2pi((float)k * (a < 0.f ? -a : a));
            for (i = k; i < n; i += len) {
                const int q = i + len / 2;
                const float xr = re[q] * wr - im[q] * wi, xi = re[q] * wi + im[q] * wr;
                re[q] = re[i] - xr; im[q] = im[i] - xi;
                re[i] += xr; im[i] += xi;
            }
        }
    }
}

/* all tables forgotten (their room free again); oscillators that asked for one play as the classic one until it is
 * loaded again */
void sy_ti_wt_clear(void)
{
    int i;
    for (i = 0; i < SY_TI_WT_TABLES; i++) sy_ti_wt_tab[i].p = 0;
    wt_used = 0;
}

/* table 0 .. SY_TI_WT_TABLES - 1 from nframes frames of flen samples each (a power of two, 64 .. 2048). 0: kept;
 * -1: no room or a bad argument. A table loaded again takes its old room if it has the same number of frames, new
 * room otherwise. Not while the engine renders on another core. */
int sy_ti_wt_load(int table, const float *frames, int nframes, int flen)
{
    static float re[WT_N], im[WT_N], yr[WT_N], yi[WT_N];
    const uint32_t need = (uint32_t)nframes * 4092u;
    sy_ti_wt_t *t;
    float *base;
    int f, L, k;
    if (table < 0 || table >= SY_TI_WT_TABLES || nframes < 1 || nframes > 256) return -1;
    if (flen < 64 || flen > WT_N || (flen & (flen - 1))) return -1;
    t = &sy_ti_wt_tab[table];
    if (t->p && t->nf == nframes) base = (float *)t->p;
    else {
        if (wt_used + need > SY_TI_WT_ARENA) return -1;
        base = wt_arena + wt_used;
        wt_used += need;
    }
    t->p = 0;                           /* (not read while it is written) */
    for (f = 0; f < nframes; f++) {
        for (k = 0; k < flen; k++) { re[k] = frames[f * flen + k]; im[k] = 0.f; }
        wt_fft(re, im, flen, 0);
        for (L = 0; L < WT_LEVELS; L++) {
            const int len = WT_N >> L, hm = 512 >> L;
            float *o = base + (uint32_t)nframes * (4096u - (4096u >> L)) + (uint32_t)f * (uint32_t)len;
            for (k = 0; k < len; k++) yr[k] = yi[k] = 0.f;
            for (k = 1; k <= hm && k < len / 2 && k < flen / 2; k++) {
                yr[k] = re[k]; yi[k] = im[k];
                yr[len - k] = re[flen - k]; yi[len - k] = im[flen - k];
            }
            wt_fft(yr, yi, len, 1);
            for (k = 0; k < len; k++) o[k] = yr[k] / (float)flen;
        }
    }
    t->nf = (uint16_t)nframes;
    t->p = base;
    return 0;
}
