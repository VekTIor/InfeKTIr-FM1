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
 *   0.70, 0.92 at resonance 0, 32, 64, 96, 127). Its stereo phase is NOT played. */
#ifndef FBK_N
#define FBK_N 4096                      /* the comb's frames a side (a power of two): its lowest note fs / FBK_N. A firmware
                                         * short of memory gives fewer (InfeKTIr on the FM-1: 1024, 43 Hz) */
#endif
SY_WORK_ATTR static struct {
    float ap[2][8][4];                  /* the all-pass sections' x1, x2, y1, y2: [side][section] */
    float i1[2];                        /* the first chain's one-frame delay */
    float ph;                           /* the oscillator's phase, turns */
    float sv[2][2][2];                  /* the vowel's resonators' two states: [side][resonator] */
    float lp[2];
    float fs[2][3][2];                  /* types 5 to 11: the filter sections' two states: [side][section] */
    float cb[2][FBK_N];
    uint16_t cw;
    uint8_t was;
} fbk;
static const float FBK_AP[2][4] = {{0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f},
                                   {0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f}};
static const float VW_F[17][2] = {{296.f, 642.f}, {438.f, 760.f}, {590.f, 891.f}, {764.f, 1082.f}, {997.f, 1398.f}, {762.f, 1695.f},
    {588.f, 2044.f}, {442.f, 2519.f}, {316.f, 3240.f}, {321.f, 2505.f}, {319.f, 1953.f}, {355.f, 1610.f}, {496.f, 1498.f},
    {567.f, 1433.f}, {546.f, 1060.f}, {434.f, 766.f}, {313.f, 662.f}};
static const float VW_G[5] = {1.45f, 0.71f, 0.64f, 0.57f, 0.52f};   /* at resonance 0, 32, 64, 96, 127 */

static int ti_fbank_still(void)         /* nothing left in the comb's delay */
{
    const uint32_t *u = (const uint32_t *)(const void *)fbk.cb;
    int i;
    if (!fbk.was) return 1;
    for (i = 0; i < 2 * FBK_N; i++) if ((u[i] & 0x7f800000u) > 0x30000000u) return 0;   /* (above ~2^-31) */
    return 1;
}
/* (not in the firmware's RAM code: there is no room for it; called as a far function, sy_fx.c) */
#ifdef SY_TI_FBR                        /* (1.0.17: in the RAM code after all, with the room of the reverb's unused loop) */
SY_FXR
#endif
static __attribute__((noinline)) void ti_fbank(sy_synth *s, float *l, float *r)
{
    const uint8_t *p = s->patch;
    const int type = p[PB + 29] & 15, v = p[PB + 38] > 127 ? 127 : p[PB + 38];
    const float m = (float)(p[PB + 37] > 127 ? 127 : p[PB + 37]) * (1.f / 127.f);
    const float dry = sy_cos2pi(0.25f * m), wet = sy_sin2pi(0.25f * m);
    const float pt = ((float)p[PB + 39] - 64.f) * (1.f / 128.f);   /* the stereo phase, turns: -0.5 .. 0.5 */
    int i, c, k;
    if (type < 1 || type > 11 || !p[PB + 37]) {
        if (fbk.was) { fbk.was = 0; }
        return;
    }
    if (fbk.was != type) {              /* (switched on or to another type: from silence) */
        float keep = fbk.ph;
        for (i = 0; i < (int)(sizeof fbk / sizeof(float)); i++) ((float *)(void *)&fbk)[i] = 0.f;
        fbk.ph = keep; fbk.cw = 0; fbk.was = (uint8_t)type;
    }
    if (type >= 5) {
        /* Types 5 to 11, the filters (MEASURED, fb3: a saw through each over the frequency, the resonance and the two
         * shape bytes; docs/s3-port.md). 6, 7, 8: one, two, three equal two-pole sections, each a state-variable
         * filter whose output goes from low pass through band pass to high pass with the type byte (B29's bits 4-6,
         * seven steps, the band pass in the middle); 5 is played as 6. The corner 20.6 Hz x 2^(frequency / 12). The resonance: the peak of the
         * whole chain 0.48 x 10^(0.0191 r) (0.48 at 0, 2.75 at 40, 16.3 at 80), shared out evenly (each section's Q
         * its n-th root), and the level -(0.000466 r^2 + 0.0338 r) dB (-2.1 at 40, -6.1 at 80). 9, 10, 11: a low, high and band pass whose steepness is set
         * by two bytes: 1 + 2 x (poles byte) sections, times 1 - 0.67 x (slope byte: B39); a part of a section as a
         * blend of the chain's outputs. The mix switches these on and nothing more (a mix of 31 is the same as 127
         * to the dB); the stereo phase does nothing to one voice in the middle. */
        const float x23 = sy_minf((float)((p[PB + 29] >> 4) & 7) * (1.f / 6.f), 1.f), res = (float)(p[PB + 40] > 127 ? 127 : p[PB + 40]);
        const float fc = sy_minf(20.6f * sy_exp2((float)v * (1.f / 12.f)), 0.45f * s->fs), g = FTANPI(fc * s->ifs);
        const float P = sy_minf(0.48f * sy_exp2(3.321928f * 0.0191f * res), 100.f), lv = sy_exp2(-0.166096f * (0.000466f * res * res + 0.0338f * res));
        float wl, wb, wh, ne;
        int N, fl;
        if (type <= 8) { ne = type <= 6 ? 1.f : type == 7 ? 2.f : 3.f; if (x23 <= 0.5f) { wl = 1.f - 2.f * x23; wb = 2.f * x23; wh = 0.f; } else { wl = 0.f; wb = 2.f - 2.f * x23; wh = 2.f * x23 - 1.f; } }
        else { ne = (1.f + 2.f * x23) * (1.f - 0.67f * (float)(p[PB + 39] > 127 ? 127 : p[PB + 39]) * (1.f / 127.f)); wl = type == 9; wh = type == 10; wb = type == 11; }
        N = ne > 2.f ? 3 : ne > 1.f ? 2 : 1; fl = (int)ne; if (fl > N) fl = N;
        {
            const float kq = sy_exp2(-sy_log2(P) / (float)N), a1 = 1.f / (1.f + g * (g + kq));   /* (1 / Q of a section) */
            const float kb = wb * sy_exp2(sy_log2(0.65f) / (float)N), fr = ne - (float)fl;
            for (c = 0; c < 2; c++) {
                float *x = c ? r : l;
                for (i = 0; i < SY_BLOCK; i++) {
                    float y[4];
                    y[0] = x[i];
                    for (k = 0; k < N; k++) {
                        float *z = fbk.fs[c][k];
                        const float v1 = a1 * (z[0] + g * (y[k] - z[1])), v2 = z[1] + g * v1;
                        z[0] = 2.f * v1 - z[0]; z[1] = 2.f * v2 - z[1];
                        y[k + 1] = wl * v2 + kb * v1 + wh * (y[k] - kq * v1 - v2);
                    }
                    x[i] = lv * (fl >= N ? y[N] : y[fl] + fr * (y[fl + 1] - y[fl]));
                }
                for (k = 0; k < 3; k++) { if (sy_absf(fbk.fs[c][k][0]) < 1e-20f) fbk.fs[c][k][0] = 0.f; if (sy_absf(fbk.fs[c][k][1]) < 1e-20f) fbk.fs[c][k][1] = 0.f; }
            }
        }
        (void)m; (void)dry; (void)wet; (void)pt;
        return;
    }
    if (type <= 2) {
        const int d = v - 64, a = d < 0 ? -d : d;
        /* (within 8 steps of the middle straight to 0: +1, +4, +8 Hz read at 1, 4, 8 steps) */
        const float fa = a > 8 ? 12000.f * sy_exp2(-(float)(64 - a) * 0.1875f) : (float)a * (8.2892f / 8.f), dph = (d < 0 ? -fa : fa) * s->ifs;
        /* each side's two gains: the first path x cos, the second x sin (shape +1: the upper side band alone) */
        float gi[2], gq[2];
        for (c = 0; c < 2; c++) {
            const int sb = type == 1 ? 64 : c ? ((p[PB + 29] >> 4) & 7) : (p[PB + 40] > 127 ? 127 : p[PB + 40]);
            const float sh = type == 1 ? 0.f : c ? (sb == 7 ? 1.f : sb == 0 ? -1.f : ((float)(sb * 16 + 8) - 64.f) * (1.f / 64.f))
                                                 : (sb >= 127 ? 1.f : ((float)sb - 64.f) * (1.f / 64.f));
            const float th = (1.f - sh) * 0.125f;                    /* turns */
            gi[c] = sy_cos2pi(th) + sy_sin2pi(th); gq[c] = sy_cos2pi(th) - sy_sin2pi(th);
        }
        for (i = 0; i < SY_BLOCK; i++) {
            float ph = d ? fbk.ph + dph : 0.f;   /* (at 0 Hz the oscillator stands at its start: the reference's level there is the same every time) */
            ph -= (float)(int)ph; if (ph < 0.f) ph += 1.f;
            fbk.ph = ph;
            for (c = 0; c < 2; c++) {
                float *x = c ? r : l, a1 = x[i], b1 = x[i], I, Q, pc = ph + 0.125f - (c ? 0.5f * pt : 0.f);
                for (k = 0; k < 4; k++) {
                    float *q = fbk.ap[c][k], y = FBK_AP[0][k] * (a1 + q[3]) - q[1];
                    q[1] = q[0]; q[0] = a1; q[3] = q[2]; q[2] = y; a1 = y;
                    q = fbk.ap[c][4 + k]; y = FBK_AP[1][k] * (b1 + q[3]) - q[1];
                    q[1] = q[0]; q[0] = b1; q[3] = q[2]; q[2] = y; b1 = y;
                }
                I = fbk.i1[c]; fbk.i1[c] = a1; Q = b1;
                x[i] = dry * x[i] + wet * (gi[c] * I * sy_cos2pi(pc) + gq[c] * Q * sy_sin2pi(pc));
            }
        }
    } else if (type == 3) {
        const int res = p[PB + 40] > 127 ? 127 : p[PB + 40], j = v >> 3, rj = res >> 5;
        const float u = j >= 16 ? 0.f : (float)(v - 8 * j) * (v >= 120 ? 1.f / 7.f : 0.125f), ru = rj >= 3 ? (float)(res - 96) * (1.f / 31.f) : (float)(res & 31) * (1.f / 32.f);
        const float Q = 0.46f * sy_exp2(0.0293f * 1.442695f * (float)res), kq = 1.f / Q;
        const float g = (VW_G[rj > 3 ? 3 : rj] + ru * (VW_G[(rj > 3 ? 3 : rj) + 1] - VW_G[rj > 3 ? 3 : rj])) * wet;
        const float lpk = 1.f - sy_exp2(-6.2831853f * 13500.f * s->ifs * 1.442695f);
        float gg[2][2];
        for (k = 0; k < 2; k++) {
            const float f0 = j >= 16 ? VW_F[16][k] : VW_F[j][k] * sy_exp2(u * sy_log2(VW_F[j + 1][k] / VW_F[j][k]));
            const float sp = sy_exp2((k ? -0.34f : 0.34f) * pt);      /* (x 0.89 / 1.125 at half a turn) */
            gg[0][k] = sy_tanpi(sy_minf(f0 * sp * s->ifs, 0.45f)); gg[1][k] = sy_tanpi(sy_minf(f0 / sp * s->ifs, 0.45f));
        }
        for (c = 0; c < 2; c++) {
            float *x = c ? r : l;
            for (i = 0; i < SY_BLOCK; i++) {
                float in = x[i], y = 0.f;
                for (k = 0; k < 2; k++) {       /* a state-variable resonator (trapezoidal), its band output: peak Q */
                    float *z = fbk.sv[c][k];
                    const float gk = gg[c][k], a1 = 1.f / (1.f + gk * (gk + kq)), v3 = in - z[1], v1 = a1 * (z[0] + gk * v3), v2 = z[1] + gk * v1;
                    z[0] = 2.f * v1 - z[0]; z[1] = 2.f * v2 - z[1];
                    y += v1;
                }
                fbk.lp[c] += lpk * (g * y - fbk.lp[c]);
                x[i] = dry * in + fbk.lp[c];
            }
        }
    } else {
        const int res = p[PB + 40] > 127 ? 127 : p[PB + 40];
        const float fb = 0.92f * (float)res * (1.f / 127.f), ca = 1.f - 0.2929f * m, cbm = 0.7071f * m;
        const float n = sy_minf(s->fs / (440.f * sy_exp2(((float)(v > 96 ? 96 : v) - 57.f) * (1.f / 12.f))) - 0.18f, (float)(FBK_N - 4));   /* (the line's length: a lower note stays at its lowest) */
        const int ni = (int)n < 2 ? 2 : (int)n;
        const float nf = n - (float)ni;     /* the delay read by four points (Lagrange): flat enough inside the feedback */
        const float w0 = -nf * (nf - 1.f) * (nf - 2.f) * (1.f / 6.f), w1 = (nf + 1.f) * (nf - 1.f) * (nf - 2.f) * 0.5f,
                    w2 = -(nf + 1.f) * nf * (nf - 2.f) * 0.5f, w3 = (nf + 1.f) * nf * (nf - 1.f) * (1.f / 6.f);
        for (i = 0; i < SY_BLOCK; i++) {
            const int w = fbk.cw, r0 = (w - ni) & (FBK_N - 1), r1 = (w - ni - 1) & (FBK_N - 1), rm = (w - ni + 1) & (FBK_N - 1), r2 = (w - ni - 2) & (FBK_N - 1);
            for (c = 0; c < 2; c++) {
                float *x = c ? r : l;
                const float d = w0 * fbk.cb[c][rm] + w1 * fbk.cb[c][r0] + w2 * fbk.cb[c][r1] + w3 * fbk.cb[c][r2];
                fbk.cb[c][w] = x[i] + fb * d;
                x[i] = ca * x[i] + cbm * d;
            }
            fbk.cw = (uint16_t)((w + 1) & (FBK_N - 1));
        }
    }
}
