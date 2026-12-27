/* SPDX-License-Identifier: GPL-3.0-only
 * (see test_wtl127.mjs) cc -DSY_TI_WTL -Iengine tools/web/test_wtl127.c engine/sy_waves.c engine/sy_tables.c -lm; run in OUTDIR: the harmonics of level
 * 0 as built, both records, against the frame's own */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "sy_int.h"
static uint8_t rec[2][268]; static int which;
static const uint8_t *uw(int id) { (void)id; return rec[which]; }
static sy_wtab_t w;
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
int main(void)
{
    FILE *f = fopen("frames.bin", "rb"), *t = fopen("truth.bin", "rb"); uint8_t h[2]; float tr[127];
    static double lvl[2][4000], band[2][4000]; int nf = 0, nb = 0, k, n, i; double errlow = 0; int nl = 0;
    sy_user_wave = uw;
    while (fread(h, 1, 2, f) == 2) {
        double e0 = 0, eh0 = 0;
        if (fread(rec[0], 1, 140, f) != 140 || fread(rec[1], 1, 140, f) != 140 || fread(tr, 4, 127, t) != 127) return 1;
        for (n = 1; n <= 127; n++) { e0 += tr[n - 1] * tr[n - 1]; if (n > 64) eh0 += tr[n - 1] * tr[n - 1]; }
        for (k = 0; k < 2; k++) {
            double e = 0, eh = 0, g = pow(10, SY_WTL_DB_T / 20);
            which = k; sy_waves_build(&w, 100);
            for (n = 1; n <= 127; n++) {
                double a = 0, b = 0, m;
                for (i = 0; i < 256; i++) { a += w.tab[0][i] * cos(2 * M_PI * n * i / 256); b += w.tab[0][i] * sin(2 * M_PI * n * i / 256); }
                m = hypot(a, b) / 128 / g; e += m * m; if (n > 64) eh += m * m;
                if (!k && n <= 32 && tr[n - 1] * tr[n - 1] > e0 * 1e-4) { double d = 20 * log10(m / tr[n - 1]); errlow += d * d; nl++; }
            }
            lvl[k][nf] = 10 * log10(e / e0);
            if (lvl[k][nf] > 1.5) printf("  %s table %d frame %d: %.1f dB over (its own level %.1f dB)\n", k ? "C8" : "C9", h[0], h[1], lvl[k][nf], 10 * log10(e0));
            if (eh0 > e0 * 1e-3) band[k][nb] = 10 * log10((eh + 1e-12) / eh0);
        }
        nf++; if (eh0 > e0 * 1e-3) nb++;
    }
    for (k = 0; k < 2; k++) {
        qsort(lvl[k], nf, 8, cmp); qsort(band[k], nb, 8, cmp);
        printf("%s: %d frames, level against the frame's own: min %.2f  5%% %.2f  median %.2f  max %.2f dB\n", k ? "C8 (1.0.15)" : "C9 (1.0.16)", nf, lvl[k][0], lvl[k][nf / 20], lvl[k][nf / 2], lvl[k][nf - 1]);
        printf("    harmonics 65-127 in %d bright frames: min %.2f  median %.2f  max %.2f dB\n", nb, band[k][0], band[k][nb / 2], band[k][nb - 1]);
    }
    printf("C9: harmonics 1-32 over -40 dB: %.2f dB rms off\n", sqrt(errlow / nl));
    return 0;
}
