/* SPDX-License-Identifier: GPL-3.0-only */
/* pt_test.c (InfeKTIr 1.0.27): the patterns' store (cleaner/fm1/patstore.inc) on a simulated NOR flash. Build and run:
 *   cc -O2 -I../../../fm1 pt_test.c -o pt_test && ./pt_test
 *   move   the first power-on: the 32 patterns before 1.0.27 taken over; the power cut at every erase and program (torn
 *          as a cut one leaves it), several times over: after a whole power-on all 32 are there, the banks' area untouched
 *   save   patterns and links saved at random, the power cut at every erase and program of a save: each pattern and link
 *          is then as before or as saved, never anything else; the next save works
 *   wear   20000 saves of one pattern: the erases a sector */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#define PLAT_POOL
#define UI_LATE
#define UB_N 512u
#define UB_BANKS 4u
#define UB_OBJS 9u
#define UB_BANKS_OLD 3u
#define WF_SECS 14u
#define OBJ_UB0 3u
#define SQ_NMAX 64u
#define SQ_CHN 8u
#define SQ_CHV 6u
#define SQ_CHB 48u
#define SQ_PATS 64u
#define SQ_PATS_O 32u
#define SQ_ON 0x80u
enum { SQ_POLY, SQ_NOTE, SQ_FING, SQ_CHORD = SQ_FING + 8, SQ_NEV };
#define SQ_MARK 0x53u
#define SQ_PADX 0x37u
#define SQ_DIVOK(d) (((d) & 15u) < 5u)
#define SQ_LCOK(lc) ((lc) & 0x80u ? ((lc) & 0x7Fu) <= 64u : (lc) < 3u)
#define SQ_CH8(q) ((uint8_t *)(q)->ch)
typedef struct { uint8_t ev; int8_t off; uint8_t la, vel; } sq_step_t;
typedef struct { sq_step_t st[64]; uint8_t mark, div, lc, pad; uint8_t ch[8][6]; } sq_pat_t;
static int sq_valid(const sq_pat_t *q, uint32_t a, uint32_t b)
{
    for (; a < b; a++) if (q->st[a].off < -48 || q->st[a].off > 48 || q->st[a].vel > 127) return 0;
    return 1;
}
#define SG_ROWS 16u
#define SG_N 16u
typedef struct { uint8_t a, b, t, g; uint16_t x[4]; } sg_row_t;
typedef struct { uint8_t n, tempo, two, vol[2]; uint16_t pt[2]; sg_row_t r[SG_ROWS]; } sg_song_t;
static uint8_t nor[0x100000];
static int fail_at = -1, ops;
static uint32_t er[256];
static jmp_buf cut;
static uint32_t rs = 12345;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
static int plat_data_read(uint32_t o, void *d, uint32_t n) { memcpy(d, nor + o, n); return 0; }
static void area(uint32_t o, uint32_t n) { if (o < 0x9F000u || o + n > 0xA5000u) { printf("FAIL outside: %x\n", o); exit(1); } }
static int plat_data_erase(uint32_t o)
{
    uint32_t i, m = rnd() % 3u;
    area(o, 4096u);
    if (ops++ == fail_at) { for (i = 0; i < 4096u; i++) if (m == 1u ? rnd() & 1u : m == 2u) nor[o + i] |= (uint8_t)(m == 2u ? 0xFFu : rnd()); longjmp(cut, 1); }
    memset(nor + o, 0xFF, 4096u); er[o >> 12]++;
    return 0;
}
static int plat_data_write(uint32_t o, const void *s, uint32_t n)
{
    const uint8_t *b = s; uint32_t i, m = rnd() % 3u, c = rnd() % (n + 1u);
    area(o, n);
    if (ops++ == fail_at) { for (i = 0; i < n; i++) { if (m == 0u && i >= c) break; if (m == 1u && rnd() & 1u) continue; nor[o + i] &= m == 2u ? (uint8_t)(b[i] | rnd()) : b[i]; } longjmp(cut, 1); }
    for (i = 0; i < n; i++) nor[o + i] &= b[i];
    return 0;
}
#include "patstore.inc"
static sq_pat_t old[32], cur[64], nw;
static uint8_t has[64], lk[512][2], oh[32];
static int pt_old(uint32_t n, sq_pat_t *q) { if (oh[n]) *q = old[n]; return oh[n]; }
static void mk(sq_pat_t *q)
{
    uint32_t i;
    memset(q, 0, sizeof *q);
    for (i = 0; i < 64u; i++) { const int c = rnd() % 4u == 0u; q->st[i].ev = (uint8_t)((rnd() & 1u ? 0x80u : 0u) | (c ? SQ_CHORD : SQ_NOTE)); q->st[i].off = (int8_t)(c ? (int)(rnd() % 9u) - 1 : (int)(rnd() % 97u) - 48); q->st[i].la = (uint8_t)rnd(); q->st[i].vel = rnd() & 127u; }
    for (i = 0; i < 48u; i++) SQ_CH8(q)[i] = (uint8_t)(rnd() % 113u);
    q->mark = SQ_MARK; q->div = (uint8_t)(rnd() % 5u | rnd() % 16u << 4); q->lc = (uint8_t)(rnd() & 1u ? rnd() % 3u : 0x80u | rnd() % 65u); q->pad = rnd() & 0x37u;
}
static int is(uint32_t n, const sq_pat_t *w) { sq_pat_t q; memset(&q, 0, sizeof q); return pt_get(n, &q) && !memcmp(&q, w, sizeof q); }
static void junk(void) { uint32_t i; for (i = 0x9F000u; i < 0xA5000u; i++) nor[i] = (uint8_t)rnd(); }
int main(void)
{
    uint32_t i, r, k, cuts = 0, bad = 0;
    for (i = 0; i < 0x100000u; i++) nor[i] = (uint8_t)rnd();
    static uint8_t keep[0x100000]; memcpy(keep, nor, sizeof nor);
    for (r = 0; r < 60u; r++) {          /* move */
        junk();
        for (i = 0; i < 32u; i++) { mk(&old[i]); oh[i] = r % 3u == 0u || rnd() % 3u; }
        for (k = r % 5u;; k += 1u + rnd() % 7u) {
            ops = 0; fail_at = (int)k;
            if (setjmp(cut)) { cuts++; continue; }
            pt_boot();
            break;
        }
        fail_at = -1;
        pt_boot();
        for (i = 0; i < 64u; i++) if (i < 32u && oh[i] ? !is(i, &old[i]) : pt_has(i)) bad++;
    }
    {   /* songs: packed and back */
        for (r = 0; r < 20000u; r++) {
            sg_song_t q, w; uint8_t b[SG_REC];
            memset(&q, 0, sizeof q); memset(&w, 0, sizeof w);
            q.n = (uint8_t)(1u + rnd() % 16u); q.tempo = (uint8_t)rnd(); q.two = rnd() & 3u; q.vol[0] = rnd() & 127u; q.vol[1] = rnd() & 127u; q.pt[0] = rnd() % 769u; q.pt[1] = rnd() % 769u;
            for (i = 0; i < 16u; i++) { q.r[i].a = (uint8_t)(i < q.n ? rnd() % 65u : 0u); q.r[i].b = (uint8_t)(i < q.n ? rnd() % 65u : 0u); q.r[i].t = (uint8_t)(i < q.n ? 1u + rnd() % 8u : 1u); }
            sg_pack(b, &q);
            if (!sg_unpack(&w, b) || memcmp(&q, &w, sizeof q)) bad++;
        }
        printf("songs: 20000 packed, %u wrong\n", bad);
        {   /* (1.0.29) the songs' settings: 16 songs written over each other and among patterns, all read back */
            static sg_song_t m[16]; uint32_t k, b2 = 0; int e;
            for (r = 0; r < 3000u; r++) {
                k = rnd() % 16u;
                memset(&m[k], 0, sizeof m[k]); m[k].n = (uint8_t)(1u + rnd() % 16u);
                for (i = 0; i < m[k].n * 4u; i++) m[k].r[i / 4u].x[i % 4u] = (uint16_t)(rnd() & 1u ? rnd() % (SGX_P + SGX_NP) : 0u);
                for (i = 0; i < m[k].n; i++) m[k].r[i].g = (uint8_t)(rnd() % 8u);
                e = sgx_put(k, &m[k]) || pt_flush();
                if (e) b2++;
                for (k = 0; k < 16u; k++) { sg_song_t w; memset(&w, 0, sizeof w); w.n = m[k].n; sgx_get(k, &w); if (memcmp(w.r, m[k].r, sizeof w.r)) b2++; }
            }
            bad += b2;
            printf("songs' settings: 3000 written, %u wrong\n", b2);
        }
    }
    printf("move: %u cuts, %u wrong\n", cuts, bad);
    for (i = 0; i < 64u; i++) { has[i] = i < 32u && oh[i]; if (has[i]) cur[i] = old[i]; }
    for (cuts = r = 0; r < 60000u; r++) {   /* save */
        static volatile uint32_t n, u; static uint8_t l[2];
        n = rnd() % 64u; u = rnd() % 512u; mk(&nw); l[0] = (uint8_t)(1u + rnd() % 64u); l[1] = (uint8_t)rnd();
        const int lnk = rnd() % 4u == 0u;
        ops = 0; fail_at = (int)(rnd() % 40u);
        if (setjmp(cut)) {
            cuts++; fail_at = -1;
            pt_boot();
            if (lnk) { uint8_t g[2]; pt_link(u, g); if (!memcmp(g, l, 2)) memcpy(lk[u], l, 2); else if (memcmp(g, lk[u], 2)) bad++; }
            else if (is(n, &nw)) { cur[n] = nw; has[n] = 1; }
        } else {
            fail_at = fail_at;
            if (lnk) { if (pt_link_put(u, l)) bad++; memcpy(lk[u], l, 2); }
            else { if (pt_put(n, &nw) || pt_flush()) bad++; cur[n] = nw; has[n] = 1; }
        }
        fail_at = -1;
        if (r % 50u && has[n] && !is(n, &cur[n])) bad++;
        if (r % 50u == 0u) {
            pt_boot();
            for (i = 0; i < 64u; i++) if (has[i] ? !is(i, &cur[i]) : pt_has(i)) bad++;
            for (i = 0; i < 512u; i++) { uint8_t g[2]; pt_link(i, g); if (memcmp(g, lk[i], 2)) bad++; }
        }
    }
    printf("save: %u saves, %u cuts, %u wrong\n", r, cuts, bad);
    memset(er, 0, sizeof er);
    for (r = 0; r < 20000u; r++) { mk(&nw); if (pt_put(7, &nw) || pt_flush()) bad++; }
    printf("wear: 20000 saves of one pattern, erases a sector:"); for (i = 0x9F; i < 0xA5; i++) printf(" %u", er[i]);
    for (i = 0; i < 0x100000u; i++) if ((i < 0x9F000u || i >= 0xA5000u) && nor[i] != keep[i]) bad++;
    printf("\n%s\n", bad ? "FAIL" : "all passed");
    return bad != 0;
}
