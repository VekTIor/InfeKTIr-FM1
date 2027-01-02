/* SPDX-License-Identifier: GPL-3.0-only */
/* SY_TI_FB (the S3 variant; included by sy_fx.c): the bigger model's filter bank, four of its types: 1 ring modulator,
 * 2 frequency shifter, 3 vowel filter, 4 comb filter (the others pass). In the part's chain after the phaser, before
 * the EQ; part A only (one state). All of it MEASURED on the reference (docs/s3-port.md, the filter bank; renders fb1,
 * fb2), structure and numbers from its output alone:
 *
 * the bytes (the loader's, unused by the classic model): B 29 bits 0-3 the type, bits 4-6 the shifter's right shape
 * (/ 16); B 37 the mix; B 38 the frequency; B 39 the stereo phase; B 40 the resonance (vowel, comb) or the shifter's
 * left shape.
 *
 * - the mix (ring, shifter, vowel): an equal-power blend, cos / sin of a quarter turn (a shifted sine at mix 64: the
 *   input and the shifted line 3.0 dB down each). The comb's is a straight blend (below).
 * - ring and shifter: one oscillator; its frequency 12 kHz x 2^(-3/16 per step off the ends), 0 at 64, negative
 *   below (0 / 16 / 32 / 48 of 64: 12000, 1500, 187.5, 23.4 Hz; 127: 10627 read, 10538 here), straight to 0 within
 *   8 steps of the middle. The shifter moves
 *   every frequency by it: the input split into two paths a quarter turn apart (two chains of four all-pass
 *   sections each: a DESIGN, the usual one), upper and lower side band blended by each side's Shape (+100 % the
 *   upper, 0 both, -100 % the lower: lines at +8, +-8, -8 Hz read). The ring modulator is the shifter with both side
 *   bands: each 3.0 dB under the input. The stereo phase turns the right side's oscillator by half of it (read at
 *   0 Hz: the right side silent at -90 degrees, 3 dB up at +90).
 * - the vowel filter: two resonators side by side (each with its peak at Q), a gain, a low pass at 13.5 kHz; fitted
 *   to the reference's response at 17 frequency values (0.4 .. 0.7 dB rms each) and 5 resonances: the two
 *   frequencies per 8 steps in VW_F, between them straight in the logarithm; Q = 0.46 x e^(0.0293 x resonance)
 *   (0.45, 1.2, 3.0, 7.4 read at 0, 32, 64, 96; 12 or more at 127), the gain in VW_G. The stereo phase spreads the
 *   sides: at -180 degrees the left's lower frequency x 0.89 and its upper x 1.125, the right's the other way.
 * - the comb: 0.707 x (the input + a delayed copy that feeds back into its own delay), blended straight with the
 *   input by the mix; the delay one period of the frequency's note (0 = C0 .. 96 = C8, above 96 the same) less 0.18
 *   of a frame; the feedback 0.92 x resonance / 127. Fitted to the reference's response (25 cases: the two gains
 *   0.70 .. 0.73 at full mix; 0.92 / 0.18, 0.85 / 0.36, 0.78 / 0.53 at mix 32, 64, 96; the feedback 0.02, 0.24, 0.47,
 *   0.70, 0.92 at resonance 0, 32, 64, 96, 127). Its stereo phase: half a
 *   semitone either way (1.0.30). */
#ifndef FBK_N
#define FBK_N 4096                      /* the comb's frames a side (a power of two): its lowest note fs / FBK_N. A firmware
                                         * short of memory gives fewer (InfeKTIr on the FM-1: 1024, 43 Hz) */
#endif
#ifdef HYB_MULTI
#define FBK_P 2
#else
#define FBK_P 1
#endif
SY_WORK_ATTR static struct fbk_st {
    float ap[2][8][4];                  /* the all-pass sections' x1, x2, y1, y2: [side][section] */
    float i1[2];                        /* the first chain's one-frame delay */
    float ph;                           /* the oscillator's phase, turns */
    float sv[2][2][2];                  /* the vowel's resonators' two states: [side][resonator] */
    float lp[2];
    float fs[2][3][2];                  /* types 5 to 11: the filter sections' two states: [side][section] */
    uint16_t cw;
    uint8_t was;
} fbk_s[FBK_P];
SY_WORK_ATTR static float fbk_cb[2][FBK_N];   /* the comb's line: part A's alone (1.0.30; with part B a comb passes) */
static const float FBK_AP[2][4] = {{0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f},
                                   {0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f}};
static const float VW_F[17][2] = {{296.f, 642.f}, {438.f, 760.f}, {590.f, 891.f}, {764.f, 1082.f}, {997.f, 1398.f}, {762.f, 1695.f},
    {588.f, 2044.f}, {442.f, 2519.f}, {316.f, 3240.f}, {321.f, 2505.f}, {319.f, 1953.f}, {355.f, 1610.f}, {496.f, 1498.f},
    {567.f, 1433.f}, {546.f, 1060.f}, {434.f, 766.f}, {313.f, 662.f}};
static const float VW_G[5] = {1.45f, 0.71f, 0.64f, 0.57f, 0.52f};   /* at resonance 0, 32, 64, 96, 127 */

static int ti_fbank_still(void)         /* nothing left in the comb's delay */
{
    const uint32_t *u = (const uint32_t *)(const void *)fbk_cb;
    int i;
    if (fbk_s[0].was != 4) return 1;
    for (i = 0; i < 2 * FBK_N; i++) if ((u[i] & 0x7f800000u) > 0x30000000u) return 0;   /* (above ~2^-31) */
    return 1;
}
/* (1.0.29) the loops alone in the RAM code (SY_TI_FBR), the numbers before them in the flash: once a block */
#ifdef SY_TI_FBR
#define FB_FN SY_FXR static __attribute__((noinline))
#else
#define FB_FN static __attribute__((noinline))
#endif
#define FB_SEG 16
/* a two-pole section over the block, its states in registers: x = q[0] x in + q[1] x v1 + q[2] x v2 */
FB_FN void fb_sect(float *x, float *z, const float *q, float g, float a1)
{
    const float ch = q[0], c1 = q[1], c2 = q[2];
    float z0 = z[0], z1 = z[1];
    int i;
    for (i = 0; i < SY_BLOCK; i++) {
        const float in = x[i], v1 = a1 * (z0 + g * (in - z1)), v2 = z1 + g * v1;
        z0 = 2.f * v1 - z0; z1 = 2.f * v2 - z1;
        x[i] = ch * in + c1 * v1 + c2 * v2;
    }
    z[0] = sy_absf(z0) < 1e-20f ? 0.f : z0; z[1] = sy_absf(z1) < 1e-20f ? 0.f : z1;
}
/* ring modulator and shifter, a side: the oscillator a pair turned by (tc, ts) a frame, set at each block; the all-pass
 * chains a section at a time over FB_SEG frames. u: dry, gi, gq, co, si, tc, ts */
FB_FN void fb_shift(float *x, float (*ap)[4], float *i1, const float *u)
{
    const float dry = u[0], gi = u[1], gq = u[2], tc = u[5], ts = u[6];
    float co = u[3], si = u[4], d1 = *i1, ab[2][FB_SEG];
    int n, h, k, i;
    for (n = 0; n < SY_BLOCK; n += FB_SEG, x += FB_SEG) {
        for (h = 0; h < 2; h++) {
            const float *in = x;
            float *o = ab[h];
            for (k = 0; k < 4; k++, in = o) {
                float *q = ap[4 * h + k], q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3];
                const float ka = FBK_AP[h][k];
                for (i = 0; i < FB_SEG; i += 2) {    /* (two frames: the states change places instead of moving) */
                    const float a = in[i], b = in[i + 1], ya = ka * (a + q3) - q1, yb = ka * (b + q2) - q0;
                    o[i] = ya; o[i + 1] = yb;
                    q1 = a; q0 = b; q3 = ya; q2 = yb;
                }
                q[0] = q0; q[1] = q1; q[2] = q2; q[3] = q3;
            }
        }
        for (i = 0; i < FB_SEG; i++) {
            const float I = d1, t = co;
            d1 = ab[0][i];
            x[i] = dry * x[i] + gi * I * co + gq * ab[1][i] * si;
            co = co * tc - si * ts; si = si * tc + t * ts;
        }
    }
    *i1 = d1;
}
/* the vowel, a side: two state-variable resonators (trapezoidal), their band outputs: peak Q. u: g0, a0, g1, a1, dry, g, lpk */
FB_FN void fb_vowel(float *x, float (*sv)[2], float *lp, const float *u)
{
    const float g0 = u[0], a0 = u[1], g1 = u[2], a1 = u[3], dry = u[4], g = u[5], lpk = u[6];
    float y0 = sv[0][0], y1 = sv[0][1], z0 = sv[1][0], z1 = sv[1][1], lo = *lp;
    int i;
    for (i = 0; i < SY_BLOCK; i++) {
        const float in = x[i], u1 = a0 * (y0 + g0 * (in - y1)), v1 = a1 * (z0 + g1 * (in - z1));
        y0 = 2.f * u1 - y0; y1 += 2.f * g0 * u1;
        z0 = 2.f * v1 - z0; z1 += 2.f * g1 * v1;
        lo += lpk * (g * (u1 + v1) - lo);
        x[i] = dry * in + lo;
    }
    sv[0][0] = y0; sv[0][1] = y1; sv[1][0] = z0; sv[1][1] = z1; *lp = lo;
}
/* the comb, a side (three of the four words read are the next frame's too). u: w0 .. w3, fb, ca, cbm */
FB_FN void fb_comb(float *x, float *cb, int w, int ni, const float *u)
{
    const float w0 = u[0], w1 = u[1], w2 = u[2], w3 = u[3], fb = u[4], ca = u[5], cbm = u[6];
    float dm = cb[(w - ni) & (FBK_N - 1)], d1 = cb[(w - ni - 1) & (FBK_N - 1)], d2 = cb[(w - ni - 2) & (FBK_N - 1)];
    int i;
    for (i = 0; i < SY_BLOCK; i++) {
        const float dn = cb[(w - ni + 1) & (FBK_N - 1)], dd = w0 * dn + w1 * dm + w2 * d1 + w3 * d2;
        d2 = d1; d1 = dm; dm = dn;
        cb[w] = x[i] + fb * dd;
        x[i] = ca * x[i] + cbm * dd;
        w = (w + 1) & (FBK_N - 1);
    }
}
/* (1.0.29) the types 6 .. 8 between low, band and high pass, MEASURED (tv: a saw, thirteen places, two resonances; 0.03 dB):
 * each section (l + b B s + h s s) / (s s + k s + 1), B = k, at least 1; with d the shape byte l = v(d), b = v(|d - 64|),
 * h = v(128 - d), v as here (0 from 64 on). The band pass alone (type 11) has the same B */
FB_FN float fb_v(float d)
{
    if (d >= 64.f) return 0.f;
    if (d >= 32.f) return 0.707f * (64.f - d) * (1.f / 32.f);
    if (d >= 21.f) return 0.885f - (d - 21.f) * (0.178f / 11.f);
    if (d >= 11.f) return 0.969f - (d - 11.f) * 0.0084f;
    return 1.f - d * (0.031f / 11.f);
}
static __attribute__((noinline)) void ti_fbank(sy_synth *s, float *l, float *r)
{
    const uint8_t *p = s->patch;
#ifdef HYB_MULTI
    struct fbk_st *const fk = &fbk_s[s->pidx ? 1 : 0];
#else
    struct fbk_st *const fk = &fbk_s[0];
#endif
    const int type = p[PB + 29] & 15;
    const float vf = s->fxv[FB_BANK], rf = s->fxv[FB_BANK + 1];   /* (1.0.29: with the matrix's offsets) */
    const int v = (int)vf;
    const float m = (float)(p[PB + 37] > 127 ? 127 : p[PB + 37]) * (1.f / 127.f);
    const float dry = FCOS2PI(0.25f * m), wet = FSIN2PI(0.25f * m);
    const float pt = ((float)p[PB + 39] - 64.f) * (1.f / 128.f);   /* the stereo phase, turns: -0.5 .. 0.5 */
    int i, c, k;
    if (type < 1 || type > 11 || !p[PB + 37] || (type == 4 && s->pidx)) {
        if (fk->was) { fk->was = 0; }
        return;
    }
    if (fk->was != type) {              /* (switched on or to another type: from silence) */
        float keep = fk->ph;
        for (i = 0; i < (int)(sizeof *fk / sizeof(float)); i++) ((float *)(void *)fk)[i] = 0.f;
        if (type == 4) for (i = 0; i < FBK_N; i++) fbk_cb[0][i] = fbk_cb[1][i] = 0.f;
        fk->ph = keep; fk->cw = 0; fk->was = (uint8_t)type;
    }
    if (type >= 5) {
        /* Types 5 to 11, the filters (MEASURED, fb3: a saw through each over the frequency, the resonance and the two
         * shape bytes; docs/s3-port.md). 6, 7, 8: one, two, three equal two-pole sections, each a state-variable
         * filter whose output goes from low pass through band pass to high pass with the type byte (B29's bits 4-6,
         * seven steps, the band pass in the middle); 5 its own (below). The corner 20.6 Hz x 2^(frequency / 12). The resonance: the peak of the
         * whole chain 0.48 x 10^(0.0191 r) (0.48 at 0, 2.75 at 40, 16.3 at 80), shared out evenly (each section's Q
         * its n-th root), and the level -(0.000466 r^2 + 0.0338 r) dB (-2.1 at 40, -6.1 at 80). 9, 10, 11: a low, high and band pass whose steepness is set
         * by two bytes: 1 + 2 x (poles byte) sections, times 1 - 0.67 x (slope byte: B39) (the band pass with
         * all its poles 1 - 0.2 x: MEASURED at both ends, t11; between, a few dB off); a part of a section as a
         * blend of the chain's outputs. The mix switches these on and nothing more (a mix of 31 is the same as 127
         * to the dB); the stereo phase does nothing to one voice in the middle. */
        const int s7 = (p[PB + 29] >> 4) & 7;   /* (1.0.29: 7 with types 5 .. 8: the shape byte whole, in B 39, which they do not use) */
        const float x23 = s7 == 7 && type <= 8 ? s->fxv[FB_BANK + 2] * (1.f / 127.f) : sy_clampf((float)s7 * (1.f / 6.f) + s->fxm[FB_BANK + 2] * (1.f / 127.f), 0.f, 1.f), res = rf;
        const float fc = sy_minf(20.6f * FEXP2(vf * (1.f / 12.f)), 0.45f * s->fs), g = FTANPI(fc * s->ifs);
        const float P = sy_minf(0.48f * FEXP2(3.321928f * 0.0191f * res), 128.f), lv = FEXP2(-0.166096f * (0.000466f * res * res + 0.0338f * res - (res > 88.f ? 0.034f * (res - 88.f) : 0.f)));   /* (1.0.29: 1.1 dB more at 120, MEASURED, vb) */
        float wl, wb, wh, ne;
        int N, fl;
        if (type <= 8) { ne = type <= 6 ? 1.f : type == 7 ? 2.f : 3.f; const float d = 127.f * x23, e = d > 64.f ? d - 64.f : 64.f - d; wl = d < 64.f ? fb_v(d) : 0.f; wb = fb_v(e); wh = d > 64.f ? fb_v(128.f - d) : 0.f; if (d > 126.f) { wb = 0.f; wh = 1.f; } }
        else { ne = (1.f + 2.f * x23) * (1.f - (type == 11 ? 0.67f - 0.47f * x23 : 0.67f) * (float)(p[PB + 39] > 127 ? 127 : p[PB + 39]) * (1.f / 127.f)); wl = type == 9; wh = type == 10; wb = type == 11; }
        N = ne > 2.f ? 3 : ne > 1.f ? 2 : 1; fl = (int)ne; if (fl > N) fl = N;
        {
            const float kq = FEXP2(-FLOG2(P) / (type >= 9 ? sy_maxf(ne, 1.f) : (float)N)), a1 = 1.f / (1.f + g * (g + kq));   /* (1 / Q of a section) */
            const float kb = wb * (kq > 1.f ? kq : 1.f), fr = ne - (float)fl;
            /* (1.0.29: a section at a time. A section is
             * wh x in + cb x v1 + cl x v2; the part of a section is a blend of its input and its output) */
            const float cb = kb - wh * kq, cl = wl - wh;
            if (type == 5) {            /* (1.0.29) one pole, with a resonance (MEASURED, f5): (lp (1 + a s) + hp (s s + a s)) /
                                         * (s s + s / P + 1), both parts whole in the middle of the type byte (flat with no
                                         * resonance); a 1 with none, a half from 36 on (between them: ASSUMPTION) */
                const float hh = sy_minf(1.f, 2.f * x23), ll = sy_minf(1.f, 2.f - 2.f * x23), a = sy_clampf(0.5f * kq, 0.5f, 1.f);
                const float q[3] = {lv * hh, lv * (a * (ll + hh) - hh * kq), lv * (ll - hh)};
                SY_FAR(fb_sect)(l, fk->fs[0][0], q, g, a1); SY_FAR(fb_sect)(r, fk->fs[1][0], q, g, a1);
                N = 0;
            }
            for (k = 0; k < N; k++) {
                const float w = (k == N - 1 ? lv : 1.f) * (k == fl ? fr : 1.f), th = k == N - 1 && k == fl ? lv * (1.f - fr) : 0.f;
                const float q[3] = {w * wh + th, w * cb, w * cl};
                SY_FAR(fb_sect)(l, fk->fs[0][k], q, g, a1); SY_FAR(fb_sect)(r, fk->fs[1][k], q, g, a1);
            }
        }
        (void)m; (void)dry; (void)wet; (void)pt;
        return;
    }
    if (type <= 2) {
        const float d = vf - 64.f, a = d < 0.f ? -d : d;
        /* (within 8 steps of the middle straight to 0: +1, +4, +8 Hz read at 1, 4, 8 steps) */
        const float fa = a > 8.f ? 12000.f * FEXP2(-(64.f - a) * 0.1875f) : a * (8.2892f / 8.f), dph = (d < 0.f ? -fa : fa) * s->ifs;
        /* each side's two gains: the first path x cos, the second x sin (shape +1: the upper side band alone) */
        float gi[2], gq[2];
        for (c = 0; c < 2; c++) {
            const int sb = type == 1 ? 64 : c ? ((p[PB + 29] >> 4) & 7) : (p[PB + 40] > 127 ? 127 : p[PB + 40]);
            const float sh = type == 1 ? 0.f : c ? (sb == 7 ? 1.f : sb == 0 ? -1.f : ((float)(sb * 16 + 8) - 64.f) * (1.f / 64.f))
                                                 : (sb >= 127 ? 1.f : ((float)sb - 64.f) * (1.f / 64.f));
            const float th = (1.f - sh) * 0.125f;                    /* turns */
            gi[c] = FCOS2PI(th) + FSIN2PI(th); gq[c] = FCOS2PI(th) - FSIN2PI(th);
        }
        float ph0 = d != 0.f ? fk->ph + dph : 0.f;
        const float tc = d != 0.f ? FCOS2PI(dph) : 1.f, ts = d != 0.f ? FSIN2PI(dph) : 0.f;
        ph0 -= (float)(int)ph0; if (ph0 < 0.f) ph0 += 1.f;
        for (c = 0; c < 2; c++) {
            float pc = ph0 + 0.125f - (c ? 0.5f * pt : 0.f), u[7];
            pc -= (float)(int)pc; if (pc < 0.f) pc += 1.f;
            u[0] = dry; u[1] = gi[c]; u[2] = gq[c]; u[3] = wet * FCOS2PI(pc); u[4] = wet * FSIN2PI(pc); u[5] = tc; u[6] = ts;
            if (type == 1) {            /* (1.0.29: the ring modulator is the plain product, no all-pass beside it: MEASURED, p8 at 0 Hz) */
                float *x = c ? r : l, co = 1.41421356f * u[3], si = 1.41421356f * u[4];
                for (i = 0; i < SY_BLOCK; i++) { const float t = co; x[i] *= dry + co; co = co * tc - si * ts; si = si * tc + t * ts; }
                continue;
            }
            SY_FAR(fb_shift)(c ? r : l, fk->ap[c], &fk->i1[c], u);
        }
        ph0 += d != 0.f ? dph * (float)(SY_BLOCK - 1) : 0.f; ph0 -= (float)(int)ph0; fk->ph = ph0 < 0.f ? ph0 + 1.f : ph0;
    } else if (type == 3) {
        const int res = (int)rf, j = v >> 3, rj = res >> 5;
        const float u = j >= 16 ? 0.f : (vf - (float)(8 * j)) * (v >= 120 ? 1.f / 7.f : 0.125f), ru = rj >= 3 ? (rf - 96.f) * (1.f / 31.f) : (rf - (float)(32 * rj)) * (1.f / 32.f);
        const float Q = 0.46f * FEXP2(0.0293f * 1.442695f * rf), kq = 1.f / Q;
        const float g = (VW_G[rj > 3 ? 3 : rj] + ru * (VW_G[(rj > 3 ? 3 : rj) + 1] - VW_G[rj > 3 ? 3 : rj])) * wet;
        const float lpk = 1.f - FEXP2(-6.2831853f * 13500.f * s->ifs * 1.442695f);
        float gg[2][2];
        for (k = 0; k < 2; k++) {
            const float f0 = j >= 16 ? VW_F[16][k] : VW_F[j][k] * FEXP2(u * FLOG2(VW_F[j + 1][k] / VW_F[j][k]));
            const float sp = FEXP2((k ? -0.34f : 0.34f) * pt);      /* (x 0.89 / 1.125 at half a turn) */
            gg[0][k] = FTANPI(sy_minf(f0 * sp * s->ifs, 0.45f)); gg[1][k] = FTANPI(sy_minf(f0 / sp * s->ifs, 0.45f));
        }
        for (c = 0; c < 2; c++) {
            const float g0 = gg[c][0], g1 = gg[c][1];
            const float u[7] = {g0, 1.f / (1.f + g0 * (g0 + kq)), g1, 1.f / (1.f + g1 * (g1 + kq)), dry, g, lpk};
            SY_FAR(fb_vowel)(c ? r : l, fk->sv[c], &fk->lp[c], u);
        }
    } else {
        const float fb = 0.92f * rf * (1.f / 127.f), ca = 1.f - 0.2929f * m, cbm = 0.7071f * m;
        for (c = 0; c < 2; c++) {       /* (1.0.30, MEASURED, cph, 50 cases: the stereo phase tunes the sides apart, the left up and the
                                         * right down by half a semitone at +180 degrees, the other way at -180) */
        const float n = sy_minf(s->fs / (440.f * FEXP2((sy_minf(vf, 96.f) - 57.f + (c ? -pt : pt)) * (1.f / 12.f))) - 0.18f, (float)(FBK_N - 4));   /* (the line's length: a lower note stays at its lowest) */
        const int ni = (int)n < 2 ? 2 : (int)n;
        const float nf = n - (float)ni;     /* the delay read by four points (Lagrange): flat enough inside the feedback */
        const float w0 = -nf * (nf - 1.f) * (nf - 2.f) * (1.f / 6.f), w1 = (nf + 1.f) * (nf - 1.f) * (nf - 2.f) * 0.5f,
                    w2 = -(nf + 1.f) * nf * (nf - 2.f) * 0.5f, w3 = (nf + 1.f) * nf * (nf - 1.f) * (1.f / 6.f);
        const float u[7] = {w0, w1, w2, w3, fb, ca, cbm};
        SY_FAR(fb_comb)(c ? r : l, fbk_cb[c], fk->cw, ni, u);
        }
        fk->cw = (uint16_t)((fk->cw + SY_BLOCK) & (FBK_N - 1));
    }
}
