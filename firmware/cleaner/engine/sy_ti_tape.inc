/* SPDX-License-Identifier: GPL-3.0-only */
/* SY_TI_TD (the S3 variant; included by sy_fx.c): the bigger model's tape delay (its Delay Type 1 Tape Clocked, 2 Tape
 * Free, 3 Tape Doppler), in place of the classic delay: part A, after the EQ, before the bigger model's reverb. All of
 * it MEASURED on the reference (docs/s3-port.md, the tape delay; renders dl1, dl2, dl3): a pluck's echoes, their
 * spectra, a held sine's pitch.
 *
 * the bytes (the loader's; B 62 bit 6 says tape, the classic delay's mode A 112 and send A 113 are 0 then): B 20 bits
 * 0-1 the type, bits 2-4 the ratio; A 116 the send; A 114 the time (types 2, 3) or the two clocks (type 1: bits 0-2
 * left, 3-5 right); A 115 the feedback; A 117 the modulation; A 119 the frequency; A 118 the bandwidth.
 *
 * - one loop as long as the left side's time; the left side hears the loop's end, the right side the same signal
 *   after its own time (echoes at left x 1, 2, 3 ...; at right + left x 0, 1, 2 ...: read with left 1/32 .. 5/16 and
 *   right 1/32 .. 5/16, within 4 ms).
 * - type 1: the two times are the clocks (1/32, 1/16, 2/16 .. 5/16 of a bar at the tempo: 500 and 375 ms for 4/16
 *   and 3/16 at 120); the ratio and the time byte do nothing, nor the classic delay's mode and clock.
 * - types 2 and 3: the time byte x 693.6 / 127 ms (87, 350, 694 ms at 16, 64, 127); the ratio (1/4 2/4 3/4 4/4 4/3
 *   4/2 4/1) shortens the left side below 4/4 and the right side above (2/4: 175 and 350 ms; 4/2: 350 and 175). Type 3
 *   differs from 2 only while the time moves: NOT played, it is type 2 here.
 * - the feedback: turned over (1.0.29: a held note's harmonics; short notes hide it), value / 64 up to 64 (echo to echo -10.1, -4.1, -0.05 dB at 20, 40, 64), 1 + ((value - 64) / 64)^2
 *   above (the reference's own figures: 106.3 % at 80, 125 % at 96). Above 1 the reference's loop grows and bends;
 *   here it is held by a soft limit of our own (no patch of the set is above 58).
 * - the send: the classic delay's law (first echo -22.6, -16.4, -8.1, -0.3 dB at 16, 32, 64, 96; no dry at 127).
 * - the loop's filter, once a round: none at bandwidth 0; else a band pass with its peak at 1, two poles: Q =
 *   e^(-3.575 + 0.0408 x bandwidth) (read again at 16 .. 127, te), its centre 20.7 Hz x 2^(frequency / 12) by the
 *   frequency byte (31.8 kHz at 127: by its slope).
 * - the modulation: a slow drift of the two sides' times against each other, about 0.6 ms either way, faster with
 *   the value (0.5 Hz at 64, 4.9 Hz at 127; 3.3 and 31.5 cents); the rate byte does nothing. Small values (12 in
 *   most patches: 0.4 cents) are taken on the same curve: ASSUMED. */
#ifdef SY_TI_TD16                       /* (InfeKTIr on the FM-1) the loop in the classic delay's memory (the classic delay
                                         * is off under a tape delay): 16-bit words as that delay's, DL_SCALE; its frames
                                         * (743 ms at 44.1 kHz: every free time fits; a clocked time is halved until it does);
                                         * not in the RAM code */
#define TD_N SY_DELAY_FRAMES
#define TD_BUF (td_s->dl_buf)
#define TD_GET(i) ((float)TD_BUF[i] * (1.f / DL_SCALE))
#define TD_T int16_t
#define TD_K (1.f / DL_SCALE)
#ifdef SY_TI_TDR                        /* (1.0.17: in the RAM code, as SY_TI_FBR) */
#define TD_FN SY_FXR static __attribute__((noinline))
#else
#define TD_FN static __attribute__((noinline))
#endif
#define TI_TD_CALL(s, l, r) SY_FAR(ti_tape)(s, l, r)
static sy_synth *td_s;                  /* (part A: set by ti_tape) */
#else
#define TD_N 65536
#define TD_BUF (td.buf)
#define TD_GET(i) (TD_BUF[i])
#define TD_T float
#define TD_K 1.f
#define TD_FN SY_FXR static
#define TI_TD_CALL(s, l, r) ti_tape(s, l, r)
#endif
static struct {
#ifndef SY_TI_TD16
    float buf[TD_N];
#endif
    float z[2];                         /* the loop filter's two states */
    float lfo;
    float cl, cr, ol, orr, fx;          /* the two times in use, the ones faded from, the fade's place (1: none) */
    uint32_t w;
    uint8_t was;
#ifdef SY_TI_TD16
    uint32_t dirty;                     /* (1.0.30) the loop's 32 stretches not yet wiped since it came on, td_wipe */
    uint8_t half;                       /* (1.0.30) the loop holds every second frame: 1 running, 2 a fade in due */
    float hx[6], hl[3], hr[3];          /* the two half band filters' past */
#endif
} td;
#define TI_TAPE_ON(s) (((s)->patch[PB + 62] & 64) && ((s)->patch[PB + 20] & 3) && (s)->patch[116])
static int ti_tape_still(void)
{
    int i;
    if (!td.was) return 1;
#ifdef SY_TI_TD16
    {
        const int16_t *b = TD_BUF;      /* (all 0, or the last bit) */
        for (i = 0; i < TD_N; i++) if ((uint16_t)(b[i] + 1) > 2u) return 0;
    }
#else
    {
        const uint32_t *u = (const uint32_t *)(const void *)td.buf;
        for (i = 0; i < TD_N; i += 2) if (((u[i] | u[i + 1]) & 0x7f800000u) > 0x30000000u) return 0;
    }
#endif
    return 1;
}
static inline float td_rd(float d)      /* the loop d frames ago, by four points (Lagrange); in the flash with ti_tape's own loop */
{
    const int di = (int)d;
    const float f = d - (float)di;
    const uint32_t k = td.w - (uint32_t)di;
    return -f * (f - 1.f) * (f - 2.f) * (1.f / 6.f) * TD_GET((k + 1u) & (TD_N - 1)) + (f + 1.f) * (f - 1.f) * (f - 2.f) * 0.5f * TD_GET(k & (TD_N - 1))
           - (f + 1.f) * f * (f - 2.f) * 0.5f * TD_GET((k - 1u) & (TD_N - 1)) + (f + 1.f) * f * (f - 1.f) * (1.f / 6.f) * TD_GET((k - 2u) & (TD_N - 1));
}
/* TD_SEG (InfeKTIr 1.0.29): the loop in steps of TD_SEG frames, each stage a short loop of its own with its states in
 * registers: the reads (always behind the writes: the shortest time is over TD_SEG + 2), the input and the feedback, the
 * filter, the hold, the write, the mix. The times' drift and glide: exact at each step's ends, a straight line between
 * (4e-4 of a frame off at most). Without them (whole frames) a read is one word: the same bits as four points at 0. The
 * loop before it (td_slow): a cross-fade of the times, times of a few frames */
#define TD_SEG 16
typedef struct { float fb, dry, wet, g, kq, a1, hk, hd, lk, ng, md, mr, tl, tr, ifs; int wide, bw, hold, dop, len; } td_par;
TD_FN void td_read(float *o, float d, float dd)          /* TD_SEG reads from d frames ago, d moving by dd a frame */
{
    float w[TD_SEG + 5];                 /* the words around the reads as numbers, frame td.w - d0 - 3 first */
    const int d0 = (int)d;
    const uint32_t k = td.w - (uint32_t)d0 - 3u;
    const float *x = w + 1;              /* (x[2] the frame at f 0, x[1] the one before it) */
    float f = d - (float)d0;
    int i;
    if ((k & (TD_N - 1)) + TD_SEG + 5u <= TD_N) { const TD_T *p = TD_BUF + (k & (TD_N - 1)); for (i = 0; i < TD_SEG + 5; i++) w[i] = (float)p[i] * TD_K; }
    else for (i = 0; i < TD_SEG + 5; i++) w[i] = TD_GET((k + (uint32_t)i) & (TD_N - 1));
    for (i = 0; i < TD_SEG; i++, x++) {  /* (over the four points' cubic, by its powers of f; dd is far below 1 / TD_SEG: a whole
                                          * frame is crossed once at most) */
        float c1, c2, c3;
        if (f >= 1.f) { f -= 1.f; x--; }
        else if (f < 0.f) { f += 1.f; x++; }
        c1 = x[1] - (1.f / 3.f) * x[3] - 0.5f * x[2] - (1.f / 6.f) * x[0];
        c2 = 0.5f * (x[3] + x[1]) - x[2];
        c3 = (1.f / 6.f) * (x[0] - x[3]) + 0.5f * (x[2] - x[1]);
        o[i] = ((c3 * f + c2) * f + c1) * f + x[2];
        f += dd;
    }
}
/* the glide over TD_SEG frames: the pole of 100 ms; the last of it at 0.004 of a frame a step, so that it arrives (as
 * steps a frame it stopped up to two frames before the time: a step under the number's last bit) */
static inline __attribute__((always_inline)) float td_glide(float c, float t, float ifs)
{
    const float kt = 10.f * ifs, e = t - c, st = e * (TD_SEG * kt * (1.f - 0.5f * (TD_SEG - 1) * kt));
    if (sy_absf(e) <= 0.004f) return t;
    return c + (sy_absf(st) >= 0.004f ? st : e < 0.f ? -0.004f : 0.004f);
}
TD_FN void td_run(const td_par *q, float *l, float *r)
{
    float el[TD_SEG], er[TD_SEG], x[TD_SEG];
    int n, i;
    for (n = 0; n < q->len; n += TD_SEG, l += TD_SEG, r += TD_SEG) {
        if (q->md == 0.f && !q->dop) {
            const uint32_t kl = td.w - (uint32_t)(int)td.cl, kr = td.w - (uint32_t)(int)td.cr;
            for (i = 0; i < TD_SEG; i++) { el[i] = TD_GET((kl + (uint32_t)i) & (TD_N - 1)); er[i] = TD_GET((kr + (uint32_t)i) & (TD_N - 1)); }
        } else {
            float m0 = 0.f, m1 = 0.f, c0 = td.cl, r0 = td.cr;
            if (q->md != 0.f) {
                m0 = q->md * sy_sin2pi(td.lfo);
#ifdef TD_TEST_LFO                      /* (a test: the rounding of the loop before it, a sum a frame) */
                for (i = 0; i < TD_SEG; i++) { td.lfo += q->mr; if (td.lfo >= 1.f) td.lfo -= 1.f; }
#else
                td.lfo += q->mr * (float)TD_SEG; if (td.lfo >= 1.f) td.lfo -= 1.f;
#endif
                m1 = q->md * sy_sin2pi(td.lfo);
            }
            if (q->dop) { td.cl = td_glide(td.cl, q->tl, q->ifs); td.cr = td_glide(td.cr, q->tr, q->ifs); }
            /* (the glide steps before a read, the drift after it) */
            td_read(el, c0 + m0 + (td.cl - c0) * (1.f / TD_SEG), (td.cl + m1 - c0 - m0) * (1.f / TD_SEG));
            td_read(er, r0 - m0 + (td.cr - r0) * (1.f / TD_SEG), (td.cr - m1 - r0 + m0) * (1.f / TD_SEG));
        }
        for (i = 0; i < TD_SEG; i++) x[i] = 0.5f * (l[i] + r[i]) + q->fb * el[i];
        if (q->wide) {
            float z0 = td.z[0], z1 = td.z[1];
            const float hd = q->hd, hk = q->hk, lk = q->lk, ng = q->ng;
            if (hd != 0.f) for (i = 0; i < TD_SEG; i++) { const float in = x[i]; x[i] = (in - z0) * hd; z0 = in; }
            else for (i = 0; i < TD_SEG; i++) { const float in = x[i], v = (in - z0) * hk, lo = v + z0; z0 = lo + v; x[i] = in - lo; }
            if (lk < 1.f) for (i = 0; i < TD_SEG; i++) { const float v = (x[i] - z1) * lk, lo = v + z1; z1 = lo + v; x[i] = lo; }
            for (i = 0; i < TD_SEG; i++) x[i] *= ng;
            td.z[0] = z0; td.z[1] = z1;
        } else if (q->bw) {
            float z0 = td.z[0], z1 = td.z[1];
            const float g = q->g, a1 = q->a1, kq = q->kq;
            for (i = 0; i < TD_SEG; i++) {
                const float v3 = x[i] - z1, v1 = a1 * (z0 + g * v3), v2 = z1 + g * v1;
                z0 = 2.f * v1 - z0; z1 = 2.f * v2 - z1;
                x[i] = kq * v1;
            }
            td.z[0] = z0; td.z[1] = z1;
        }
        if (q->hold) for (i = 0; i < TD_SEG; i++) { const float in = x[i]; x[i] = in > 1.f ? 1.f + sy_tanh(in - 1.f) : in < -1.f ? -1.f + sy_tanh(in + 1.f) : in; }
        for (i = 0; i < TD_SEG; i++) {
#ifdef SY_TI_TD16
            const float v = x[i] * DL_SCALE;
            TD_BUF[td.w & (TD_N - 1)] = (int16_t)(v > 32767.f ? 32767 : v < -32767.f ? -32767 : (int)(v + (v < 0.f ? -0.5f : 0.5f)));
#else
            td.buf[td.w & (TD_N - 1)] = x[i];
#endif
            td.w++;
        }
        for (i = 0; i < TD_SEG; i++) { l[i] = q->dry * l[i] + q->wet * el[i]; r[i] = q->dry * r[i] + q->wet * er[i]; }
    }
}
#ifdef SY_TI_TD16
/* (1.0.30) the loop comes on from silence: its 32 stretches of 1,024 frames wiped as they are needed, before the block that
 * writes into one or reads it (the times now and the ones they go to, 320 frames either side), and one more a block: done
 * within 32 blocks (93 ms), what is heard the same as wiped at once */
SY_COLD static __attribute__((noinline)) void td_wipe(float tl, float tr)
{
    const float t[5] = {0.f, td.cl, td.cr, tl, tr};
    uint32_t want = td.dirty & (0u - td.dirty), k, i;
    for (k = 0; k < 5u; k++) {
        const uint32_t a = td.w - (uint32_t)(int)t[k];
        if (!k) want |= 1u << (a >> 10 & 31u) | 1u << ((a + SY_BLOCK + 8u) >> 10 & 31u);
        else want |= 1u << ((a - 320u) >> 10 & 31u) | 1u << ((a + SY_BLOCK + 320u) >> 10 & 31u);
    }
    want &= td.dirty;
    for (k = 0; k < 32u; k++) if (want >> k & 1u) {
        uint32_t *u = (uint32_t *)(void *)(TD_BUF + k * (TD_N / 32));
        for (i = 0; i < TD_N / 64; i++) u[i] = 0u;
    }
    td.dirty &= ~want;
}
/* (1.0.30) a clocked time over the loop's 741 ms (5/16 under 101 BPM, 4/16 under 81, 3/16 under 61): the loop at half the
 * rate, so twice as long (till 1.0.29 both times were halved then). A half band filter before it (seven points:
 * -1 0 9 16 9 0 -1, / 32) and the same between its frames after it: the echoes' top from about 9 kHz on is less. A time
 * that changes: one block faded out, one faded in */
static __attribute__((noinline)) void td_half(td_par *q, float *l, float *r)
{
    SY_WORK_ATTR static float x[SY_BLOCK + 6], a[SY_BLOCK / 2], b[SY_BLOCK / 2];   /* (not on the stack) */
    const float dry = q->dry, wet = q->wet;
    const int out = sy_absf(td.cl - q->tl) + sy_absf(td.cr - q->tr) > 0.01f, in = td.half == 2;
    int i, c;
    for (i = 0; i < 6; i++) x[i] = td.hx[i];
    for (i = 0; i < SY_BLOCK; i++) x[6 + i] = 0.5f * (l[i] + r[i]);
    for (i = 0; i < 6; i++) td.hx[i] = x[SY_BLOCK + i];
    for (i = 0; i < SY_BLOCK / 2; i++) {
        const float *p = x + 2 * i + 1;
        a[i] = b[i] = (1.f / 32.f) * (16.f * p[3] + 9.f * (p[2] + p[4]) - p[0] - p[6]);
    }
    q->len = SY_BLOCK / 2; q->dry = 0.f; q->wet = 1.f; q->dop = 0;
    SY_FAR(td_run)(q, a, b);
    for (c = 0; c < 2; c++) {
        float *o = c ? r : l, *y = c ? b : a, *h = c ? td.hr : td.hl, g = in ? 0.f : 1.f;
        const float dg = in == out ? 0.f : (out ? -1.f : 1.f) * (1.f / SY_BLOCK);
        float h0 = h[0], h1 = h[1], h2 = h[2];
        for (i = 0; i < SY_BLOCK / 2; i++) {
            const float h3 = y[i];
            o[2 * i] = dry * o[2 * i] + wet * g * h1; g += dg;
            o[2 * i + 1] = dry * o[2 * i + 1] + wet * g * 0.0625f * (9.f * (h1 + h2) - h0 - h3); g += dg;
            h0 = h1; h1 = h2; h2 = h3;
        }
        h[0] = h0; h[1] = h1; h[2] = h2;
    }
    td.half = 1;
    if (out) { td.cl = q->tl; td.cr = q->tr; td.half = 2; }
}
#endif
/* (1.0.29: the numbers once a block and the seldom loop in the flash, td_run and td_read in the RAM code) */
static __attribute__((noinline)) void ti_tape(sy_synth *s, float *l, float *r)
{
    static const float RL[7] = {0.25f, 0.5f, 0.75f, 1.f, 1.f, 1.f, 1.f}, RR[7] = {1.f, 1.f, 1.f, 1.f, 0.75f, 0.5f, 0.25f};
    static const float CK[6] = {0.03125f, 0.0625f, 0.125f, 0.1875f, 0.25f, 0.3125f};   /* of a bar of four beats */
#ifdef SY_TI_MXB
    const int bo = ti_mx.tw > 0.f, own = TI_TAPE_ON(s) || !bo;   /* (1.0.30, sy_fx.c: part B sends; whose settings) */
    const uint8_t *p = own ? s->patch : ti_mx.b->patch;
    float dk = 0.f;
#else
    const uint8_t *p = s->patch;
#endif
    const int type = p[PB + 20] & 3, ratio = (p[PB + 20] >> 2) & 7, fv = p[115] > 127 ? 127 : p[115], bw = p[118] > 127 ? 127 : p[118];
    const int mv = p[117] > 127 ? 127 : p[117], qv = p[119] > 127 ? 127 : p[119];
    float tl, tr, fb, dry, wet, g = 0.f, kq = 0.f, a1 = 0.f, md, mr, lim = (float)(TD_N - 64);
    float hk = 0.f, hd = 0.f, lk = 1.f, ng = 1.f;    /* (the wide band pass: a high pass, a low pass, the peak's gain) */
    float ifs = s->ifs;
    int i, wide = 0, half = 0;
#ifdef SY_TI_TD16
    td_s = s;
#ifdef SY_TI_MXB
    if ((!bo && !TI_TAPE_ON(s)) || s->patch[112]) { td.was = 0; return; }
#else
    if (!TI_TAPE_ON(s) || p[112]) { td.was = 0; return; }   /* (a classic delay or reverb mode: that one has the memory) */
#endif
#else
    if (!TI_TAPE_ON(s)) { td.was = 0; return; }
#endif
#ifdef SY_TI_TD16
    if (type == 1) {
        const float bar = 240.f / (s->dl_bpm >= 1.f ? s->dl_bpm : 120.f) * s->fs;
        const int cl = p[114] & 7, cr = (p[114] >> 3) & 7;
        const float m = bar * CK[cl > cr ? (cl > 5 ? 5 : cl) : cr > 5 ? 5 : cr];
        half = m > (td.was && td.half ? 0.97f : 1.f) * lim;   /* (a tempo at the edge: no to and fro) */
        if (half) ifs *= 2.f;
    }
    if ((td.half != 0) != half) td.was = 0;   /* (from one to the other: from silence) */
#endif
    if (!td.was) {
#ifdef SY_TI_TD16
        td.dirty = 0xFFFFFFFFu;         /* (wiped in stretches, td_wipe: all at once was a dropout on the FM-1) */
#else
        for (i = 0; i < TD_N; i++) TD_BUF[i] = 0;
#endif
        td.z[0] = td.z[1] = 0.f; td.w = 0; td.was = 1;
        td.cl = 0.f;                    /* (the times: taken as they are, below) */
#ifdef SY_TI_TD16
        td.half = (uint8_t)half;
        for (i = 0; i < 6; i++) td.hx[i] = 0.f;
        for (i = 0; i < 3; i++) td.hl[i] = td.hr[i] = 0.f;
#endif
    }
    if (type == 1) {
        const float bar = 240.f / (s->dl_bpm >= 1.f ? s->dl_bpm : 120.f) * s->fs;
        const int cl = p[114] & 7, cr = (p[114] >> 3) & 7;
        tl = bar * CK[cl > 5 ? 5 : cl]; tr = bar * CK[cr > 5 ? 5 : cr];
#ifdef SY_TI_TD16
        if (half) { tl *= 0.5f; tr *= 0.5f; }
        while (tl > lim || tr > lim) { tl *= 0.5f; tr *= 0.5f; }   /* (the loop's length: both halved, the pattern kept) */
#endif
    } else {
        const float t = (float)(p[114] > 127 ? 127 : p[114]) * (0.6936f / 127.f) * s->fs;
        tl = t * RL[ratio > 6 ? 6 : ratio]; tr = t * RR[ratio > 6 ? 6 : ratio];
    }
    tl = sy_clampf(tl, 0.00504f * s->fs, lim); tr = sy_clampf(tr, 0.00504f * s->fs, lim);   /* (5.04 ms at time 0) */
    if (!mv) { tl = (float)(int)(tl + 0.5f); tr = (float)(int)(tr + 0.5f); }   /* (no drift: whole frames, the loop flat) */
    fb = -(fv <= 64 ? (float)fv * (1.f / 64.f) : 1.f + (float)((fv - 64) * (fv - 64)) * (1.f / 4096.f));   /* (each repeat turned over: +1.00 -0.50 +0.25 -0.125, te, st) */
    SY_FAR(send_law)((float)(p[116] > 127 ? 127 : p[116]), &dry, &wet);
    dry *= s->dry_g;
#ifdef SY_TI_MXB
    if (!own) { dry = 1.f; wet = 0.f; }
    if (bo) { dk = dry; dry = 0.f; wet = ti_mx_join(l, r, ti_mxt, ti_mxt, wet, ti_mx.tw); }
#endif
    if (bw) {                           /* the band pass: a state-variable filter, its band output x 1 / Q */
        const float fc = 20.7f * FEXP2((float)qv * (1.f / 12.f));   /* (1.0.29, te: 133, 336, 836, 2090, 5262, 13260 Hz at 32 .. 112) */
        const float q = FEXP2((-3.575f + 0.0408f * (float)bw) * 1.442695f);
        kq = 1.f / q;
        if (q < 0.5f) {                 /* two real corners, fc / rr and fc x rr (rr + 1 / rr = 1 / Q): one pole each, so
                                         * that a corner may lie above half the rate (the centre goes to 480 kHz) */
            const float rr = 0.5f * (kq + SY_FAR(sy_sqrt)(kq * kq - 4.f)), fh = fc / rr * ifs, fl = fc * rr * ifs;
            wide = 1; ng = 1.f + 1.f / (rr * rr);
            if (fh > 0.2f) hd = 1.f / (6.2831853f * fh);                      /* far above: the slope alone */
            else hk = FTANPI(fh) / (1.f + FTANPI(fh));
            lk = fl > 0.45f ? 1.f : FTANPI(fl) / (1.f + FTANPI(fl));
        } else { g = FTANPI(sy_minf(fc * ifs, 0.49f)); a1 = 1.f / (1.f + g * (g + kq)); }
    }
    /* the drift: +- 0.6 ms (less under 32), its rate rising with the value's 3.34th power to 4.93 Hz */
    md = (half ? 0.0003f : 0.0006f) * s->fs * (mv < 32 ? (float)mv * (1.f / 32.f) : 1.f);
    mr = mv ? 4.93f * FEXP2(3.34f * FLOG2((float)mv * (1.f / 127.f))) * ifs : 0.f;
    /* The times when they move (a controller, the matrix, the tempo). MEASURED on the reference (the working folder's
     * dp1: a held sine, wet only, the time byte stepped 64 -> 96 -> 64 and swept): Tape Doppler (type 3) lets the time
     * follow its target by one pole of 100 ms and reads the loop straight, so the pitch glides (the down step's speed
     * over 1: 0.97, 0.50, 0.18, 0.066 ... in windows of 0.1 s, x 0.37 each, their sum the whole change; the up step
     * starts backwards); Tape Free keeps the pitch and dips 2 to 4 dB for 0.1 to 0.4 s: a cross-fade from the old time
     * to the new one, here straight over 100 ms, a change inside one taken after it. Tape Clocked as Tape Free: not read */
    if (td.cl == 0.f) { td.cl = tl; td.cr = tr; td.fx = 1.f; }
#ifdef SY_TI_TD16
    if (td.dirty) SY_FAR(td_wipe)(tl, tr);
#endif
#ifdef SY_TI_TD16
    if (half) {
        td_par q;
        q.fb = fb; q.dry = dry; q.wet = wet; q.g = g; q.kq = kq; q.a1 = a1; q.hk = hk; q.hd = hd; q.lk = lk; q.ng = ng; q.md = md; q.mr = mr;
        q.tl = tl; q.tr = tr; q.ifs = ifs; q.wide = wide; q.bw = bw; q.hold = fv > 64;
        td_half(&q, l, r);
#ifdef SY_TI_MXB
        if (bo) { if (own) ti_mx_dry(l, r, dk); else ti_mx_echo(l, r); }
#endif
        return;
    }
#endif
    if (td.cl != 0.f && type != 3 && td.fx >= 1.f && (td.cl != tl || td.cr != tr)) { td.ol = td.cl; td.orr = td.cr; td.cl = tl; td.cr = tr; td.fx = 0.f; }
    if (td.fx >= 1.f || type == 3) {
        td.fx = 1.f;
        if (sy_minf(sy_minf(td.cl, td.cr), sy_minf(tl, tr)) - md > (float)(TD_SEG + 3)
            && sy_maxf(sy_maxf(td.cl, td.cr), sy_maxf(tl, tr)) + md < (float)(TD_N - 2 * TD_SEG)
            && sy_maxf(sy_absf(td.cl - tl), sy_absf(td.cr - tr)) * s->ifs < 0.005f) {   /* (a glide over 5 ms: td_slow, its speed) */
            td_par q;
            q.fb = fb; q.dry = dry; q.wet = wet; q.g = g; q.kq = kq; q.a1 = a1; q.hk = hk; q.hd = hd; q.lk = lk; q.ng = ng; q.md = md; q.mr = mr;
            q.tl = tl; q.tr = tr; q.ifs = s->ifs; q.wide = wide; q.bw = bw; q.hold = fv > 64; q.dop = td.cl != tl || td.cr != tr; q.len = SY_BLOCK;
            SY_FAR(td_run)(&q, l, r);
#ifdef SY_TI_MXB
            if (bo) { if (own) ti_mx_dry(l, r, dk); else ti_mx_echo(l, r); }
#endif
            return;
        }
    }
    {
    const float kt = 10.f * s->ifs;     /* (1 / 100 ms a frame: the pole's step and the fade's) */
    for (i = 0; i < SY_BLOCK; i++) {
        const float m = md ? md * sy_sin2pi(td.lfo) : 0.f;
        float el, er, in;
        if (type == 3) { td.cl += kt * (tl - td.cl); td.cr += kt * (tr - td.cr); td.fx = 1.f; }
        el = td_rd(td.cl + m); er = td_rd(td.cr - m);
        if (td.fx < 1.f) {
            el = td.fx * el + (1.f - td.fx) * td_rd(td.ol + m); er = td.fx * er + (1.f - td.fx) * td_rd(td.orr - m);
            td.fx += kt;
        }
        in = 0.5f * (l[i] + r[i]) + fb * el;
        if (wide) {
            float y;
            if (hd != 0.f) { y = (in - td.z[0]) * hd; td.z[0] = in; }
            else { const float v = (in - td.z[0]) * hk, lo = v + td.z[0]; td.z[0] = lo + v; y = in - lo; }
            if (lk < 1.f) { const float v = (y - td.z[1]) * lk, lo = v + td.z[1]; td.z[1] = lo + v; y = lo; }
            in = ng * y;
        } else if (bw) {
            const float v3 = in - td.z[1], v1 = a1 * (td.z[0] + g * v3), v2 = td.z[1] + g * v1;
            td.z[0] = 2.f * v1 - td.z[0]; td.z[1] = 2.f * v2 - td.z[1];
            in = kq * v1;
        }
        if (fv > 64) in = in > 1.f ? 1.f + sy_tanh(in - 1.f) : in < -1.f ? -1.f + sy_tanh(in + 1.f) : in;   /* (ours: the loop held) */
#ifdef SY_TI_TD16
        { const float x = in * DL_SCALE; TD_BUF[td.w & (TD_N - 1)] = (int16_t)(x > 32767.f ? 32767 : x < -32767.f ? -32767 : (int)(x + (x < 0.f ? -0.5f : 0.5f))); }
#else
        td.buf[td.w & (TD_N - 1)] = in;
#endif
        td.w++;
        td.lfo += mr; if (td.lfo >= 1.f) td.lfo -= 1.f;
        l[i] = dry * l[i] + wet * el;
        r[i] = dry * r[i] + wet * er;
    }
    }
#ifdef SY_TI_MXB
    if (bo) { if (own) ti_mx_dry(l, r, dk); else ti_mx_echo(l, r); }
#endif
}
