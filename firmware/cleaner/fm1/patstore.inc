/* SPDX-License-Identifier: GPL-3.0-only */
/* (InfeKTIr 1.0.27) the sequencer's 64 patterns and the patches' links to them: a second store of bankstore.c's kind (a log
 * of sectors with a spare; its power cuts: tools/perf/host/pt_test.c) in the six sectors the drum patterns had
 * (0x9F000..0xA4FFF), apart from the banks', so an FM-1 going back to 1.0.26 keeps its patches. Five logical sectors:
 * PT_PER patterns each of PT_REC bytes, in the last one behind its four PT_LOFF: "PTL1" and two bytes a patch slot (the
 * pattern + 1, a check of the patch's name: ss_link). "PTL1" written last also says that the 32 patterns before 1.0.27
 * (OBJ_SEQ, OBJ_SEQX) were taken over (pt_boot): without it they are taken again, so a power cut there loses nothing.
 * Those objects are left as they are */
#undef BK_LO
#undef BK_HI
#undef BK_SEC
#undef BK_NPH
#undef BK_POFF
#undef BK_PAY
#undef BK_NPG
#undef BK_MAGIC
#undef BK_TYPE_X
#undef BK_ROT
#undef BK_NLOG
#undef BK_NOLD
#undef BK_OBJ0
#define BK_LO 0x9F000u
#define BK_HI 0xA5000u
#define BK_NLOG 5u
#define BK_NOLD 0u
#define BK_OBJ0 0u
#define bk_hdr_t pt_hdr_t
#define bk_addr pt_addr_
#define bk_body pt_body_
#define bk_commit pt_commit_
#define bk_crc pt_crc_
#define bk_cur pt_cur_
#define bk_flush pt_flush_
#define bk_free pt_free_
#define bk_gen pt_gen_
#define bk_head pt_head_
#define bk_init pt_init_
#define bk_len pt_len_
#define bk_nw pt_nw_
#define bk_ocrc pt_ocrc_
#define bk_ok pt_ok_
#define bk_ol pt_ol_
#define bk_open pt_open_
#define bk_open1 pt_open1_
#define bk_opg pt_opg_
#define bk_oseq pt_oseq_
#define bk_ow pt_ow_
#define bk_page pt_page_
#define bk_pg pt_pg_
#define bk_ph pt_ph_
#define bk_prog pt_prog_
#define bk_read pt_read_
#define bk_stage pt_stage_
#define bk_type pt_type_
#define bk_used pt_used_
#include "bankstore.c"
#define PT_REC 244u                      /* mark, div, lc, pad; the chords; 64 steps of 3 bytes */
#define PT_PER (BK_PAY / PT_REC)         /* 15 */
#define PT_MARK 0x50u
#define PT_LL (BK_NLOG - 1u)
#define PT_LOFF 2048u
#define PT_SOFF (PT_LOFF + 4u + 2u * UB_N)   /* the songs behind them */
#define SG_REC 47u                       /* a song's bytes */
#define PT_LMARK 0x314C5450u             /* "PTL1" */
_Static_assert(SQ_PATS <= PT_PER * BK_NLOG && (SQ_PATS - PT_PER * PT_LL) * PT_REC <= PT_LOFF
               && PT_SOFF + SG_N * SG_REC <= BK_PAY && PT_REC == 4u + SQ_CHB + 3u * SQ_NMAX, "the patterns' store");
static UI_LATE int pt_has(uint32_t n)    /* pattern n was ever written */
{
    uint8_t m;
    return bk_read(n / PT_PER, n % PT_PER * PT_REC, &m, 1u) == 0 && m == PT_MARK;
}
static UI_LATE int pt_get(uint32_t n, sq_pat_t *q)   /* pattern n into q: 1; never written, or not a pattern: 0, q untouched
                                          * or partly (the caller's defaults) */
{
    uint8_t r[PT_REC];
    uint32_t i;
    if (n >= SQ_PATS || bk_read(n / PT_PER, n % PT_PER * PT_REC, r, PT_REC) != 0 || r[0] != PT_MARK || !SQ_DIVOK(r[1])
        || !SQ_LCOK(r[2])) return 0;
    for (i = 0; i < SQ_NMAX; i++) {
        const uint8_t *b = r + 4u + SQ_CHB + 3u * i;
        sq_step_t *t = &q->st[i];
        t->ev = (uint8_t)((b[0] & 0x80u ? SQ_ON : 0u) | (b[1] & 0x80u ? SQ_CHORD : SQ_NOTE));
        t->off = (int8_t)((int32_t)(b[0] & 0x7Fu) - 64);
        t->vel = b[1] & 0x7Fu;
        t->la = b[2];
    }
    for (i = 0; i < SQ_CHB; i++) SQ_CH8(q)[i] = r[4u + i];
    q->mark = SQ_MARK;
    q->div = r[1];
    q->lc = r[2];
    q->pad = r[3] & SQ_PADX;
    return sq_valid(q, 0, SQ_NMAX);
}
static UI_LATE int pt_put(uint32_t n, const sq_pat_t *q)   /* q as pattern n, staged (pt_flush writes): 0 = done */
{
    uint8_t r[PT_REC];
    uint32_t i;
    r[0] = PT_MARK; r[1] = q->div; r[2] = q->lc; r[3] = q->pad & SQ_PADX;
    for (i = 0; i < SQ_CHB; i++) r[4u + i] = ((const uint8_t *)q->ch)[i];
    for (i = 0; i < SQ_NMAX; i++) {
        const sq_step_t *t = &q->st[i];
        uint8_t *b = r + 4u + SQ_CHB + 3u * i;
        b[0] = (uint8_t)((t->ev & SQ_ON) | (uint32_t)(t->off + 64));   /* (FING, FING POLY of the sequencer before: notes) */
        b[1] = (uint8_t)(t->vel | ((t->ev & 15u) == SQ_CHORD ? 0x80u : 0u));
        b[2] = t->la;
    }
    return bk_stage(n / PT_PER, n % PT_PER * PT_REC, r, PT_REC);
}
static UI_LATE int pt_link(uint32_t u, uint8_t *r)   /* slot u's link: 1 = read */
{
    return bk_read(PT_LL, PT_LOFF + 4u + 2u * u, r, 2u) == 0;
}
static UI_LATE int pt_link_put(uint32_t u, const uint8_t *r)
{
    const int e = bk_stage(PT_LL, PT_LOFF + 4u + 2u * u, r, 2u);
    return e ? e : bk_flush();
}
static UI_LATE int pt_song(uint32_t k, uint8_t *r) { return bk_read(PT_LL, PT_SOFF + k * SG_REC, r, SG_REC) == 0; }
static UI_LATE int pt_song_put(uint32_t k, const uint8_t *r)
{
    const int e = bk_stage(PT_LL, PT_SOFF + k * SG_REC, r, SG_REC);
    return e ? e : bk_flush();
}
static UI_LATE void sg_pack(uint8_t *r, const sg_song_t *q)      /* a song as stored: rows + 1 (0: never one), the tempo, the
                                          * mode, the volumes, the patches, then 17 bits a row */
{
    uint32_t i, k, at = 72u;
    for (i = 0; i < SG_REC; i++) r[i] = 0;
    r[0] = (uint8_t)(q->n + 1u); r[1] = q->tempo; r[2] = q->two; r[3] = q->vol[0]; r[4] = q->vol[1];
    for (i = 0; i < 2u; i++) { r[5u + 2u * i] = (uint8_t)q->pt[i]; r[6u + 2u * i] = (uint8_t)(q->pt[i] >> 8); }
    for (i = 0; i < q->n; i++) {
        const uint32_t v = q->r[i].a | (uint32_t)q->r[i].b << 7 | (uint32_t)((q->r[i].t - 1u) & 7u) << 14;
        for (k = 0; k < 17u; k++, at++) if (v >> k & 1u) r[at >> 3] |= (uint8_t)(1u << (at & 7u));
    }
}
static UI_LATE int sg_unpack(sg_song_t *q, const uint8_t *r)     /* 1: a song with rows */
{
    uint32_t i, k, at = 72u;
    if (r[0] < 2u || r[0] > SG_ROWS + 1u) return 0;
    q->n = r[0] - 1u; q->tempo = r[1]; q->two = r[2]; q->vol[0] = r[3] & 127u; q->vol[1] = r[4] & 127u;
    for (i = 0; i < 2u; i++) q->pt[i] = (uint16_t)(r[5u + 2u * i] | r[6u + 2u * i] << 8);
    for (i = 0; i < SG_ROWS; i++) {
        uint32_t v = 0;
        for (k = 0; k < 17u; k++, at++) v |= (uint32_t)(r[at >> 3] >> (at & 7u) & 1u) << k;
        q->r[i].a = (uint8_t)((v & 127u) <= SQ_PATS ? v & 127u : 0u);
        q->r[i].b = (uint8_t)((v >> 7 & 127u) <= SQ_PATS ? v >> 7 & 127u : 0u);
        q->r[i].t = (uint8_t)((v >> 14 & 7u) + 1u);
        for (k = 0; k < 4u; k++) q->r[i].x[k] = 0;
        q->r[i].g = 0;
    }
    return 1;
}
/* (InfeKTIr 1.0.29) a song's settings, A 1, A 2, B 1, B 2 a row: 0 none; 1 + (type - 1) * 127 + amount + 63 (the types SY_SG_*
 * up to DIST, amounts -63 .. 63); from SGX_P a patch slot (PTH). 12 bits each, a song's rows 1-8 and 9-16 two halves of
 * SGX_H bytes, in room the store had free: songs 1-11 before PT_LOFF, 12-15 behind the patterns of sectors 0-3, song 16's
 * halves behind those of 0 and 1. The songs' own records stay as 1.0.27 wrote them */
#define SGX_NT 15u
#define SGX_P (1u + SGX_NT * 127u)
#define SGX_NP 512u
#define SGX_H 48u
#define SGX_G (PT_PER * PT_REC + 3u * SGX_H)   /* the rows' slides, 4 bits each: song k's 8 bytes in sector k & 3, behind the halves */
_Static_assert((SQ_PATS - PT_PER * PT_LL) * PT_REC + 22u * SGX_H <= PT_LOFF && SGX_G + 4u * 8u <= BK_PAY
               && SGX_P + SGX_NP <= 4096u && SG_N == 16u && SG_ROWS == 16u && PT_LL == 4u, "the songs' settings");
static UI_LATE uint32_t sgx_at(uint32_t k, uint32_t h, uint32_t *off)   /* half h of song k: its sector */
{
    if (k < 11u) { *off = (SQ_PATS - PT_PER * PT_LL) * PT_REC + (2u * k + h) * SGX_H; return PT_LL; }
    if (k < 15u) { *off = PT_PER * PT_REC + h * SGX_H; return k - 11u; }
    *off = PT_PER * PT_REC + 2u * SGX_H;
    return h;
}
static UI_LATE void sgx_get(uint32_t k, sg_song_t *q)
{
    uint8_t r[SGX_H];
    uint32_t h, i, off;
    for (h = 0; h < 2u; h++) {
        const uint32_t l = sgx_at(k, h, &off);
        const int e = bk_read(l, off, r, SGX_H);
        for (i = 0; i < 32u; i++) {
            const uint32_t p = i * 3u / 2u, v = i & 1u ? (uint32_t)r[p] >> 4 | (uint32_t)r[p + 1u] << 4 : r[p] | (r[p + 1u] & 15u) << 8;
            q->r[8u * h + i / 4u].x[i & 3u] = (uint16_t)(!e && v < SGX_P + SGX_NP && 8u * h + i / 4u < q->n ? v : 0u);
        }
    }
    {
        const int e = bk_read(k & 3u, SGX_G + (k >> 2) * 8u, r, 8u);
        for (i = 0; i < SG_ROWS; i++) q->r[i].g = (uint8_t)(!e && i < q->n ? r[i / 2u] >> (i & 1u) * 4u & 7u : 0u);
    }
}
static UI_LATE int sgx_put(uint32_t k, const sg_song_t *q)   /* staged (the song's record after it, pt_song_put, writes): 0 = done */
{
    uint8_t r[SGX_H], o[SGX_H];
    uint32_t h, i, off, d;
    int e;
    for (h = 0; h < 2u; h++) {
        const uint32_t l = sgx_at(k, h, &off);
        for (i = 0; i < SGX_H; i++) r[i] = 0;
        for (i = 0; i < 32u; i++) {
            const uint32_t p = i * 3u / 2u, w = 8u * h + i / 4u, v = w < q->n ? q->r[w].x[i & 3u] : 0u;
            if (i & 1u) { r[p] |= (uint8_t)(v << 4); r[p + 1u] = (uint8_t)(v >> 4); }
            else { r[p] = (uint8_t)v; r[p + 1u] = (uint8_t)(v >> 8); }
        }
        d = bk_read(l, off, o, SGX_H) != 0;
        for (i = 0; i < SGX_H; i++) d |= (uint32_t)(r[i] ^ o[i]);
        if (d && (e = bk_stage(l, off, r, SGX_H)) != 0) return e;   /* (as stored: nothing written) */
    }
    for (i = 0; i < 8u; i++) r[i] = 0;
    for (i = 0; i < q->n && i < SG_ROWS; i++) r[i / 2u] |= (uint8_t)((q->r[i].g & 7u) << (i & 1u) * 4u);
    off = SGX_G + (k >> 2) * 8u;
    d = bk_read(k & 3u, off, o, 8u) != 0;
    for (i = 0; i < 8u; i++) d |= (uint32_t)(r[i] ^ o[i]);
    if (d && (e = bk_stage(k & 3u, off, r, 8u)) != 0) return e;
    return 0;
}
static UI_LATE int pt_flush(void) { return bk_flush(); }
static UI_LATE int pt_old(uint32_t n, sq_pat_t *q);   /* the pattern n of before 1.0.27: 1 = there */
static UI_LATE void pt_boot(void)        /* power-on: the store found; the first time: the patterns before it taken over */
{
    uint32_t m = 0, n;
    int e = 0;
    bk_init();
    if (bk_read(PT_LL, PT_LOFF, &m, 4u) == 0 && m == PT_LMARK) return;
    for (n = 0; n < SQ_PATS_O && !e; n++) {
        sq_pat_t q, w;
        uint32_t i, d = 0;
        if (!pt_old(n, &q) || pt_has(n)) continue;
        e = pt_put(n, &q);
        if (!e && !pt_get(n, &w)) e = -1;   /* (read back as staged) */
        for (i = 0; !e && i < SQ_NMAX; i++)
            d |= (uint32_t)((q.st[i].ev ^ w.st[i].ev) & SQ_ON) | (uint32_t)(q.st[i].off ^ w.st[i].off)
                 | (uint32_t)(q.st[i].vel ^ w.st[i].vel) | (uint32_t)(q.st[i].la ^ w.st[i].la);
        if (d) e = -1;
    }
    if (!e) e = bk_flush();
    m = PT_LMARK;
    if (!e && bk_stage(PT_LL, PT_LOFF, &m, 4u) == 0) (void)bk_flush();   /* (the mark last; not written: again at the next
                                          * power-on) */
}
#include "patstore_undef.inc"
