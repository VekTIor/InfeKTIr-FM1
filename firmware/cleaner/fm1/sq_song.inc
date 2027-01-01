/* SPDX-License-Identifier: GPL-3.0-only */
/* (InfeKTIr 1.0.27) the SONG page (V_SONG, SEQ after the pattern pages) and its playing: up to SG_ROWS rows, each a
 * pattern of part A, one of part B (two parts) and how many times it plays (its longer pattern's length counts, the
 * shorter one goes round); after the last row the first. The patterns change on the line: the main loop has the next
 * row's ready (sg_nx), the audio interrupt takes them (sg_line). While a song plays the patterns' HOLD does not count
 * and the keys play along (sq_povm). A song keeps the tempo, the parts' patches (by their slots) and volumes; SELECT
 * goes through the SG_N songs. K1 ROW, K2 PART A, K3 PART B, K4 TIMES (left of 1x: DEL, the row goes as it is left);
 * with SHIFT MOVE, VOL A, VOL B, TEMPO. REC a row, SHIFT + REC clears, SHIFT + HOME takes the last change back. The two
 * lowest white keys mute part A and part B. Stored behind the patches' links (patstore.inc pt_song) */
static struct {
    sg_song_t s, u;                      /* the song; before its last change (undo) */
    uint8_t no, sel, dirty, uok;         /* its number, the row chosen (n: the next new one), changed since saved */
    uint8_t row, nrow, pb, disc, lazy, on;      /* the row playing, the next; part B's patch to load; a change to be dropped: asked */
    uint16_t pbn;
    uint32_t disc_t;
    uint8_t pg, wait, ph;                /* (1.0.29) the page shown (0, 1); PLAY waits for a patch; the parts with a patch of the song's */
    uint16_t lp[2], hp[2];               /* a row's patch still to load; the parts' own from before PLAY: their number, */
    uint8_t hs[2][SH_LEN], hx[2], hd[2]; /* their bytes with the edits */
} sg PLAT_POOL;
#define SG_TWO (set.mx_mode != SY_M_SINGLE)
#define SG_TWO_V (SG_TWO || (sg.lazy && sg.s.two))       /* (as shown: a song not played yet has its own mode) */
static UI_LATE void sg_mark(void) { sg.u = sg.s; sg.uok = 1; sg.dirty = 1; }   /* a change is coming */
static UI_LATE int sg_ok(uint32_t r)     /* row r plays */
{
    return r < sg.s.n && sg.s.r[r].t && (sg.s.r[r].a || (SG_TWO && sg.s.r[r].b));
}
static UI_LATE int32_t sg_after(uint32_t r)      /* the first row that plays from r on, round; -1 none */
{
    uint32_t i;
    for (i = 0; i < sg.s.n; i++)
        if (sg_ok((r + i) % sg.s.n)) return (int32_t)((r + i) % sg.s.n);
    return -1;
}
static UI_LATE void sg_get(uint32_t p, sq_pat_t *q)      /* a row's pattern p (0 none) with its edits */
{
    if (p) sq_load_to(q, p - 1u);
    else { sq_defaults(q, 0); q->lc = 0x80u; }
}
static UI_LATE uint32_t sg_len(const sq_pat_t *a, const sq_pat_t *b)     /* a row's one round, the clock's ticks */
{
    const uint32_t x = sq_silent(a) ? 0u : SQ_STEPS(a->lc) * 8u << CK_SH(a->div),
                   y = sq_silent(b) ? 0u : SQ_STEPS(b->lc) * 8u << CK_SH(b->div), m = x > y ? x : y;
    return m ? m : 512u;                 /* (nothing in it: a bar of rest) */
}
static UI_LATE int sg_row(void);
enum { SG_ROWK = 20, SG_A, SG_B, SG_T, SG_MOVE, SG_VA, SG_VB, SG_SONG, SG_X, SG_SL = SG_X + 8 };   /* (SG_X: the four settings, then their types) */
#include "sq_song2.inc"
static UI_LATE void sg_next(void)        /* the next row's patterns ready for the line */
{
    const int32_t r = sg_after(sg.row + 1u);
    sg_rt.rdy = 0;
    if (r < 0) return;
    sg.nrow = (uint8_t)r;
    sg_get(sg.s.r[r].a, &sg_nx[0]);
    sg_get(SG_TWO ? sg.s.r[r].b : 0u, &sg_nx[1]);
    sg_rt.nlen = sg_len(&sg_nx[0], &sg_nx[1]) * sg.s.r[r].t;
    sg_fxrow(1, (uint32_t)r, sg_rt.nlen);
    RING_PUBLISH();
    sg_rt.rdy = 1;
}
static UI_LATE void sg_took(uint32_t r)  /* row r's patterns are the parts' now: their numbers with them */
{
    const uint8_t a = sg.s.r[r].a, b = SG_TWO ? sg.s.r[r].b : 0u;
    if (a) { set.sq_pat = a - 1u; set.sq_pad &= (uint8_t)~SQ_DISARM; } else set.sq_pad |= SQ_DISARM;
    if (SG_TWO) { if (b) { set.sqb_pat = b - 1u; set.sqb_pad &= (uint8_t)~SQ_DISARM; } else set.sqb_pad |= SQ_DISARM; }
    if (a) un_load(1u);
    if (b) un_load(2u);
    sg.row = (uint8_t)r;
    seq_blk_fix();
}
static UI_LATE void sg_over(void)        /* the song has stopped: a part without a pattern in the last row has its own again */
{
    uint32_t i;
    const uint8_t m = sq_mi;
    sg_rt.run = sg_rt.rdy = 0;
    ln_mute = 0;
    sg_st.on = 0;
    sg.lp[0] = sg.lp[1] = SG_NOP;
    sg_fxnow(0);
    if (set.sq_pat == set.sqb_pat) {
        if (set.sqb_pad & SQ_DISARM) set.sqb_pat = (uint8_t)((set.sq_pat + 1u) % SQ_PATS);
        else set.sq_pat = (uint8_t)((set.sqb_pat + 1u) % SQ_PATS);
    }
    for (i = 0; i < SQ_NI; i++) {
        sq_mi = (uint8_t)i;
        if (SQ_PADV & SQ_DISARM) sq_load(SQ_PATV);
    }
    sq_mi = m;
    ui.d_lcd = 1;
}
static UI_LATE void sg_start(void);
static UI_LATE void sg_start2(void);
static UI_LATE void sg_poll(void)        /* app_frame, before the buttons: the line passed, the stop, part B's patch */
{
    if (sg.pb && patch_req < 0) { sg.pb = 0; ls_patch(1u, sg.pbn); }
    if (!sg_rt.run) {
        if (sg.wait) sg_start2();
        else (void)sg_back();
        return;
    }
    if (!SQ_RUNS) { sg_over(); return; }
    if (sg_rt.took) {
        uint32_t q;
        sg_rt.took = 0;
        sg_took(sg.nrow);
        for (q = 0; q < (SG_TWO ? 2u : 1u); q++) sg.lp[q] = (uint16_t)sg_pth(sg.nrow, q);   /* (as loaded: nothing to do) */
        sg_next();
    } else if (!sg_rt.rdy) sg_next();
    else sg_ahead();
    sg_late();
}
static UI_LATE void sg_purge(void)       /* the rows marked DEL out */
{
    uint32_t i, k = 0;
    if (sg_rt.run) return;
    for (i = 0; i < sg.s.n; i++) {
        if (sg.s.r[i].t) sg.s.r[k++] = sg.s.r[i];
        else if (i < sg.sel) sg.sel--;
    }
    sg.s.n = (uint8_t)k;
    if (sg.sel > k) sg.sel = (uint8_t)k;
}
static UI_LATE void sg_sound(void);
static UI_LATE void sg_start(void)       /* the song from the row chosen, once the parts have the patches of that row */
{
    int32_t r;
    uint32_t i;
    if (sg.wait < 2u && (sg_back() || sg.pb)) return;      /* (the patches of the play before, or part B's, on their way) */
    r = sg_after(sg.sel < sg.s.n ? sg.sel : 0u);
    if (r < 0) { sg.wait = 0; return; }
    if (sg.wait < 2u) {
        for (i = 0; i < 2u; i++) {
            sg.lp[i] = i && !SG_TWO ? SG_NOP : (uint16_t)sg_chase((uint32_t)r, i);
            if (sg.lp[i] == sg_cur(i)) sg.lp[i] = SG_NOP;
        }
        sg.wait = 2;
    }
    if (sg.lp[0] != SG_NOP || sg.lp[1] != SG_NOP) return;
    sg.wait = 0;
    sg_get(sg.s.r[r].a, &sqpa[0]);
    sg_get(SG_TWO ? sg.s.r[r].b : 0u, &sqpa[1]);
    sg_rt.len = sg_rt.end = sg_len(&sqpa[0], &sqpa[1]) * sg.s.r[r].t;
    sg_rt.done = sg_rt.took = 0;
    sg_rt.two = (uint8_t)SG_TWO;
    sg_took((uint32_t)r);
    sg_fxnow(2);
    sg_next();
    RING_PUBLISH();
    sg_rt.run = 1;
    for (i = 0; i < (SG_TWO ? 2u : 1u); i++) sq_on_i(i, 1);
}
static UI_LATE void sg_start2(void)      /* (sg_poll) */
{
    if (sg.wait == 2u) {
        sg_late();                       /* (the row's patches, one after the other, then the start) */
        if (sg.lp[0] != SG_NOP || sg.lp[1] != SG_NOP || patch_req >= 0) return;
    }
    sg_start();
}
static UI_LATE int sg_play(void)         /* PLAY on the page: the song from the row chosen; 0: nothing in it */
{
    sg_purge();
    if (sg.lazy) sg_sound();
    if (sg_after(sg.sel < sg.s.n ? sg.sel : 0u) < 0) return 0;
    sq_pv_cut();
    sg.wait = 1;
    sg_start();
    return 1;
}
static UI_LATE void sg_peek(uint32_t k)  /* song k onto the page, its sounds at the first PLAY (sg.lazy) */
{
    uint8_t r[SG_REC];
    sg.no = (uint8_t)k;
    sg.sel = sg.dirty = sg.uok = sg.disc = 0;
    sg.lazy = 1;
    if (!pt_song(k, r) || !sg_unpack(&sg.s, r)) sg.s.n = sg.lazy = 0;
    else sgx_get(k, &sg.s);
}
static UI_LATE void sg_sound(void)       /* the song's sounds: MULTI's mode, the volumes, the tempo, the patches */
{
    uint32_t i, a, b;
    sg.lazy = 0;
    if (!sg.s.n) return;
    if (sg.s.two && !SG_TWO) {
        all_off_both();
        set.mx_mode = sg.s.two < SY_M_N ? sg.s.two : SY_M_CHANNELS;
        mx_apply();
        glo_touch();
    }
    for (i = 0; i < 2u; i++) pv_vol[i] = sg.s.vol[i];
    if (sg.s.tempo && sg.s.tempo <= 128u && sg.s.tempo != tp_run) edit_set(TP_BYTE, sg.s.tempo - 1u, plat_ms());
    a = sg.s.pt[0]; b = sg.s.pt[1];
    all_notes_off();
    if (a < PATCH_N && patch_filled(a) && a != (ed_part ? patch_o : set.patch)) ls_patch(0u, a);
    if (sg.s.two && b < PATCH_N && patch_filled(b) && b != (ed_part ? set.patch : patch_o)) { sg.pbn = (uint16_t)b; sg.pb = 1; }
    ss_lp[0] = (uint16_t)(a + 1u);       /* (their own patterns not selected: the song's play) */
    if (sg.s.two) ss_lp[1] = (uint16_t)(b + 1u);
}
static UI_LATE void sg_save(void)        /* SAVE on the page: the song with the sounds as they are now; the patterns too */
{
    uint8_t r[SG_REC];
    char t[12];
    int e;
    if (sp_runs()) { app_say("Song", "STOP FIRST"); return; }
    sg_purge();
    if (!sg.lazy) {                      /* (not played since it was opened: its own sounds stay) */
        sg.s.tempo = tp_run;
        sg.s.vol[0] = pv_vol[0];
        sg.s.vol[1] = pv_vol[1];
        sg.s.pt[0] = ed_part ? patch_o : set.patch;
        sg.s.pt[1] = ed_part ? set.patch : patch_o;
        sg.s.two = SG_TWO ? set.mx_mode : 0u;
    }
    e = JR_ANY ? jr_store(jr_pats()) : 0;
    sg_pack(r, &sg.s);
    store_t = plat_ms() | 1u;
    e |= sgx_put(sg.no, &sg.s);
    e |= pt_song_put(sg.no, r);
    store_t = plat_ms() | 1u;
    if (!e) sg.dirty = 0;
    app_say(pat_text(t, "Song ", sg.no + 1), e ? "SAVE FAILED" : "SAVED");
}
static UI_LATE int sg_dirty(void) { return sg.dirty; }
static UI_LATE void sg_undo(void)
{
    const sg_song_t w = sg.s;
    if (!sg.uok) { app_say("Undo", "NOTHING"); return; }
    sg.s = sg.u;
    sg.u = w;                            /* (again: back) */
    sg.dirty = 1;
    if (sg.sel > sg.s.n) sg.sel = sg.s.n;
    sg_rt.rdy = 0;
    app_say("UNDO", "SONG");
}
static UI_LATE uint32_t sg_step(uint32_t p, int32_t e, uint32_t o)      /* pattern p (0 none) turned, the other part's o skipped */
{
    while (e) {
        const int32_t d = e > 0 ? 1 : -1;
        int32_t q = (int32_t)p + d;
        if (q && (uint32_t)q == o) q += d;
        if (q < 0 || q > (int32_t)SQ_PATS) break;
        p = (uint32_t)q;
        e -= d;
    }
    return p;
}
static UI_LATE int sg_row(void)          /* REC: a row after the one chosen, as it (the first: the pages' patterns) */
{
    sg_row_t w;
    uint32_t i, at;
    if (sg.s.n >= SG_ROWS) { app_say("Song", "16 ROWS"); return 0; }
    sg_mark();
    at = sg.s.n ? (sg.sel < sg.s.n ? sg.sel + 1u : sg.s.n) : 0u;
    if (at) w = sg.s.r[at - 1u];
    else {
        w.a = set.sq_pad & SQ_DISARM ? 0u : set.sq_pat + 1u;
        w.b = !SG_TWO || set.sqb_pad & SQ_DISARM || sq_silent(&sqpa[1]) ? 0u : set.sqb_pat + 1u;
        w.t = 1;
        for (i = 0; i < 4u; i++) w.x[i] = 0;
        w.g = 0;
    }
    if (!w.t) w.t = 1;
    for (i = sg.s.n; i > at; i--) sg.s.r[i] = sg.s.r[i - 1u];
    sg.s.r[at] = w;
    sg.s.n++;
    sg.sel = (uint8_t)at;
    sg_rt.rdy = 0;
    return 1;
}
static UI_LATE void sg_rec(void)
{
    if (SS_SH) {
        ui.shift_used = 1;
        if (!sg.s.n) { app_say("Song", "EMPTY"); return; }
        if (sp_runs()) { app_say("Song", "STOP FIRST"); return; }
        sg_mark();
        sg.s.n = sg.sel = sg.lazy = 0;
        app_say("CLEARED", "SHIFT+HOME UNDO");
        return;
    }
    (void)sg_row();
}
static UI_LATE void sg_knob(uint32_t c, int32_t e)
{
    const uint32_t sh = c < 4u && SS_SH;
    sg_row_t *r;
    if (sh) ui.shift_used = 1;
    if (sg.lazy && (sh || c == 2u) && c && c < 4u && !sp_runs()) sg_sound();   /* (its sounds first) */
    if (sg.pg && c == 4u && SS_SH) {     /* (SHIFT + SELECT there: the row's slide) */
        ui.shift_used = 1;
        if (sg.sel >= sg.s.n && !sg_row()) return;
        if (sq_tt_on() && sqv.tt == SG_SL && sg.uok) sg.dirty = 1;
        else sg_mark();
        r = &sg.s.r[sg.sel];
        r->g = (uint8_t)clamp((int32_t)r->g + e, 0, 7);
        sg_rt.rdy = 0;
        ui.msg_until = 0;
        ui.d_lcd = 1;
        sq_title(SG_SL);
        return;
    }
    if (sg.pg && c == 4u) {              /* (the second page: SELECT the row) */
        sg.sel = (uint8_t)clamp((int32_t)sg.sel + e, 0, sg.s.n < SG_ROWS ? sg.s.n : SG_ROWS - 1);
        sg_purge();
        sq_title(SG_ROWK);
        return;
    }
    if (sg.pg) { sg2_knob(c, e, sh); return; }
    if (c == 4u) {                       /* SELECT: the song */
        const uint32_t k = (uint32_t)clamp((int32_t)sg.no + e, 0, (int32_t)SG_N - 1);
        if (k == sg.no) return;
        if (sp_runs()) { app_say("Song", "STOP FIRST"); return; }
        if (sg.dirty && !(sg.disc && plat_ms() - sg.disc_t < 4000u)) {
            sg.disc = 1;
            sg.disc_t = plat_ms();
            app_say("NOT SAVED", "SAVE OR TURN");
            return;
        }
        if (sg.disc && plat_ms() - sg.disc_t < 400u) return;   /* (the turn that asked still going) */
        sg_peek(k);
        sg_sound();
        sq_title(SG_SONG);
        return;
    }
    if (sh && c == 3u) { param_turn(&U_ROW[ROW_GROOVE].p[3], 4u, e, -1); ui.d_rows = 0; ui.edit_t = 0; sg.dirty = 1; sq_title(SQ_TT_TEMPO); return; }
    if (sh && c) {
        pv_vol[c - 1u] = (uint8_t)clamp((int32_t)pv_vol[c - 1u] + e, 0, 127);
        sg.dirty = 1;
        sq_title(c == 1u ? SG_VA : SG_VB);
        return;
    }
    if (!sh && c == 0u) {
        sg.sel = (uint8_t)clamp((int32_t)sg.sel + e, 0, sg.s.n < SG_ROWS ? sg.s.n : SG_ROWS - 1);
        sg_purge();
        sq_title(SG_ROWK);
        return;
    }
    if (c == 2u && !SG_TWO) { app_say("Part B", "MULTI IS SINGLE"); return; }
    if (sg.sel >= sg.s.n && (sh || !sg_row())) return;
    r = &sg.s.r[sg.sel];
    if (sh) {                            /* MOVE: the row down / up */
        const int32_t to = (int32_t)sg.sel + (e > 0 ? 1 : -1);
        sg_row_t w;
        if (to < 0 || to >= (int32_t)sg.s.n) return;
        sg_mark();
        w = sg.s.r[to]; sg.s.r[to] = *r; *r = w;
        sg.sel = (uint8_t)to;
        sq_title(SG_MOVE);
    } else {
        sg_mark();
        if (c == 1u) r->a = (uint8_t)sg_step(r->a, e, SG_TWO ? r->b : 0u);
        else if (c == 2u) r->b = (uint8_t)sg_step(r->b, e, r->a);
        else r->t = (uint8_t)clamp((int32_t)r->t + e, 0, 8);
        sq_title(c + SG_ROWK);
    }
    sg_rt.rdy = 0;
}
static UI_LATE void sg_mute(uint32_t q)  /* a mute key: part q silent, heard again */
{
    if (q && !SG_TWO) return;
    ln_mute ^= (uint8_t)(1u << q);
    app_say(q ? "PART B" : "PART A", ln_mute >> q & 1u ? "MUTED" : "ON");
}
static UI_LATE int sg_mkey(uint32_t k) { return ui.view == V_SONG && sg_rt.run && (k == SQ_KEY[0] || k == SQ_KEY[1]) ? (k == SQ_KEY[1]) + 1 : 0; }
static UI_LATE uint32_t sg_lights(uint32_t *lb, uint32_t *mid)
{
    const sq_rt_t *q = sqr[0].run ? &sqr[0] : &sqr[1];
    uint32_t m = 0;
    if (!q->run || (q->step & 3u)) *lb |= 1u << B_SEQ;
    *mid = 0;
    if (!sg_rt.run) return (1u << NKEYS) - 1u;   /* (stopped: the keys play) */
    if (!(ln_mute & 1u)) m |= 1u << SQ_KEY[0];
    if (SG_TWO && !(ln_mute & 2u)) m |= 1u << SQ_KEY[1];
    *mid = ((1u << NKEYS) - 1u) & ~(1u << SQ_KEY[0]) & ~(1u << SQ_KEY[1]);
    return m;
}
static UI_LATE void sg_ptx(uint32_t p, char *s) { if (p) { text_cat(s, "P"); put_sint(s + text_len(s), (int32_t)p, 0); } else text_cat(s, "-"); }
static UI_LATE void sg_lcd(char *a, char *v)
{
    const uint32_t t = sqv.tt;
    const sg_row_t *r = sg.sel < sg.s.n ? &sg.s.r[sg.sel] : 0;
    if (sq_tt_on() && t != SG_SONG) {
        if (t == SQ_TT_TEMPO) { text_cat(a, "TEMPO"); put_sint(v, (int32_t)tp_show(), 0); return; }
        if (t == SG_SL) { text_cat(a, "SLIDE"); text_cat(v, SG_GL[r ? r->g : 0u]); return; }
        if (t >= SG_X && t < SG_X + 8u) { sg2_lcd(t, a, v); return; }
        if (t == SG_VA || t == SG_VB) { text_cat(a, t == SG_VA ? "VOL A" : "VOL B"); put_sint(v, pv_vol[t == SG_VB], 0); return; }
        if (t >= SG_ROWK && t <= SG_MOVE) {
            text_cat(a, t == SG_A ? "PART A" : t == SG_B ? "PART B" : t == SG_T ? "TIMES" : "ROW");
            if (!r) { text_cat(v, "NEW"); return; }
            if (t == SG_A || t == SG_B) { if (t == SG_A ? r->a : r->b) { sg_ptx(t == SG_A ? r->a : r->b, v); } else text_cat(v, "NONE"); }
            else if (t == SG_T) { if (r->t) { put_sint(v, r->t, 0); text_cat(v, "x"); } else text_cat(v, "DELETE"); }
            else { put_sint(v, sg.sel + 1, 0); text_cat(v, "/"); put_sint(v + text_len(v), sg.s.n, 0); }
            return;
        }
    }
    text_cat(a, "SONG ");
    put_sint(a + 5, sg.no + 1, 0);
    text_cat(v, sg_rt.run ? "PLAY" : !sg.s.n ? "EMPTY" : "STOP");
}
static UI_LATE uint32_t sg_look(void)    /* what the strip shows */
{
    const uint32_t t = sq_tt_on() ? sqv.tt : 0u;
    return (fnv(&sg.s, sizeof sg.s) ^ t << 24 ^ (uint32_t)sg.sel << 16 ^ (uint32_t)sg.no << 8 ^ sg_rt.run
            ^ (t == SQ_TT_TEMPO ? tp_show() << 4 : t == SG_VA ? pv_vol[0] * 5u : t == SG_VB ? pv_vol[1] * 7u : 0u)) | 1u;
}
static UI_LATE uint32_t sg_sig(void)
{
    return (fnv(&sg.s, sizeof sg.s) ^ ((uint32_t)sg.sel | (uint32_t)sg.no << 8 | (uint32_t)(sg_rt.run ? sg.row + 1u : 0u) << 16
                                       | (uint32_t)SG_TWO_V << 24 | (uint32_t)sg.pg << 25)) | 1u;
}
static UI_LATE void sg_body(int32_t h)   /* the rows (part 0), the knobs' words (part 1) */
{
    const uint32_t two = SG_TWO_V, sh = SS_SH;
    static const char *const L[2][4] = {{"ROW", "PART A", "PART B", "TIMES"}, {"MOVE", "VOL A", "VOL B", "TEMPO"}};
    const int32_t X[4] = {0, 58, 116, 174};
    uint32_t i, k, top;
    char s[12];
    if (sg.pg) { sg2_body(h); return; }
    if (sqv.what) {
        for (i = 0; i < 4u; i++) {
            const int off = i == 2u && !two;
            cv_rect(X[i] + 1, 0, 56, h, U_TRACK);
            ss_mid(X[i], 58, (h - FONT_B.h) / 2, &FONT_B, L[sh][i], off ? U_DIMTXT : sh ? u_acc : U_TEXT);
        }
        return;
    }
    if (!sg.s.n) {
        ss_mid(0, 232, 34, &FONT_L, "NO ROWS", U_DIMTXT);
        ss_mid(0, 232, 72, &FONT_B, "REC ADDS A ROW", U_DIMTXT);
        return;
    }
    top = sg_rt.run ? sg.row : sg.sel;   /* (five of them, the row playing or chosen among them) */
    top = top < 2u ? 0u : top - 2u;
    k = sg.s.n + (sg.s.n < SG_ROWS);
    if (top + 5u > k) top = k > 5u ? k - 5u : 0u;
    for (i = 0; i < 5u && top + i < k; i++) {
        const uint32_t n = top + i, pl = sg_rt.run && n == sg.row, se = n == sg.sel;
        const int32_t y = (int32_t)i * 29, ty = y + (28 - FONT_M.h) / 2;
        const uint16_t c = pl ? U_ONACC : n < sg.s.n && sg.s.r[n].t ? U_TEXT : U_DIMTXT;
        cv_rect(0, y, 232, 28, pl ? u_acc : se ? U_TRACK : U_ROWOFF);
        if (se) cv_rect(0, y, 4, 28, pl ? U_ONACC : u_acc);
        s[0] = 0;
        if (n >= sg.s.n) { ss_mid(0, 232, ty, &FONT_M, "+", U_DIMTXT); continue; }
        put_sint(s, (int32_t)n + 1, 0);
        ss_mid(X[0], 58, ty, &FONT_M, s, c);
        s[0] = 0; sg_ptx(sg.s.r[n].a, s);
        ss_mid(X[1], 58, ty, &FONT_M, s, c);
        if (two) { s[0] = 0; sg_ptx(sg.s.r[n].b, s); ss_mid(X[2], 58, ty, &FONT_M, s, c); }
        s[0] = 0;
        if (sg.s.r[n].t) { put_sint(s, sg.s.r[n].t, 0); text_cat(s, "x"); } else text_cat(s, "DEL");
        ss_mid(X[3], 58, ty, &FONT_M, s, c);
    }
}
static UI_LATE void sg_draw(int all)
{
    uint32_t g;
    if (all) {
        lcd_fill(4, UI_ROW0_Y, 232, UI_BODY_H, U_BG);
        SQ_PART[0] = SQ_PART[1] = 0;
    }
    if ((g = sg_sig()) != SQ_PART[0]) { SQ_PART[0] = g; sqv.what = 0; part_bands(0, 0, 232, 146, sg_body); }
    if ((g = 1u | SS_SH << 1 | (uint32_t)SG_TWO_V << 2 | (uint32_t)sg.pg << 3) != SQ_PART[1]) { SQ_PART[1] = g; sqv.what = 1; part_bands(0, 151, 232, 18, sg_body); }
}
static UI_LATE void sg_new(uint32_t k)   /* (the web page wrote song k: remote.c 0D) */
{
    if (sg.on && sg.no == k && !sg.dirty) sg_peek(k);
}
static UI_LATE void sg_page(void)
{
    if (!sg.on) { sg.on = 1; sg_peek(sg.no); }
    sg.pg = 0;
    sqv.key = sqv.clr = sqv.tt = 0;
    ui.view = V_SONG;
    sqv.last = 3;
    view_reset();
}
static UI_LATE int sg_pg2(void)          /* SEQ on the first page: the second; 0 on the second (to HOME) */
{
    if (sg.pg) return 0;
    sg.pg = 1;
    sqv.tt = 0;
    view_reset();
    return 1;
}
