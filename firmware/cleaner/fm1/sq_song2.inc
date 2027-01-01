/* SPDX-License-Identifier: GPL-3.0-only */
/* (InfeKTIr 1.0.29) the song's second page (SEQ after its first) and what it holds: a row's settings, two a part, an
 * amount added to the patch's value while the row plays (synth.c sy_song_off; SEMI: the pattern's notes, sq_simple_a.inc
 * ss_fire), or PTH: a patch from this row on, until another row has one. K1 .. K4 the amounts (A 1, A 2, B 1, B 2), with
 * SHIFT their types; SELECT the row; REC, SAVE, undo as on the first page. The patches from before PLAY, with their
 * edits, come back at the stop */
#define SGX_V(x) ((int32_t)(((x) - 1u) % 127u) - 63)
#define SGX_T(x) (!(x) ? 0u : (x) >= SGX_P ? (uint32_t)SY_SG_PTH : ((x) - 1u) / 127u + 1u)
#define SGX_X(t, v) ((uint16_t)(1u + ((t) - 1u) * 127u + (uint32_t)((v) + 63)))
#define SG_NOP 0xFFFFu
static const char SGX_S[SY_SG_PTH + 1][5] = {"-", "CUT", "RES", "ENV", "ATK", "DEC", "REL", "VOL", "PAN", "SEMI", "SHP", "FM", "LFO", "DLY", "REV", "DIST", "PTH"};
static const char *const SGX_L[SY_SG_PTH + 1] = {"NONE", "CUTOFF", "RESO", "ENV AMT", "ATTACK", "DECAY", "RELEASE", "VOLUME", "PAN", "SEMI", "SHAPE", "FM", "LFO RATE",
                                                 "DELAY", "REVERB", "DIST", "PATCH"};
static UI_LATE uint32_t sg_cur(uint32_t q) { return q == ed_part ? set.patch : patch_o; }   /* part q's patch */
static UI_LATE uint32_t sg_pth(uint32_t r, uint32_t q)   /* row r's patch for part q, SG_NOP none */
{
    uint32_t i, p = SG_NOP;
    for (i = 0; i < 2u; i++) {
        const uint32_t x = sg.s.r[r].x[2u * q + i];
        if (x >= SGX_P && patch_filled(PU_0 + x - SGX_P)) p = PU_0 + x - SGX_P;
    }
    return p;
}
static const char SG_GS[8][5] = {"SHRT", "1/16", "1/8", "1/4", "1/2", "1B", "2B", "ROW"};
static const char *const SG_GL[8] = {"SHORT", "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "ROW"};
#define SG_SHORT 3u                      /* (blocks: 9 ms, a jump without a click) */
static UI_LATE uint32_t sg_slide(uint32_t g, uint32_t len)       /* slide g of a row of len ticks (512 a bar), in the engine's blocks */
{
    const uint32_t t = g >= 7u ? len : g ? 16u << g : 0u, b = tp_show();
    const uint32_t n = (uint32_t)((float)(t < len ? t : len) * (60.f * 44100.f / 128.f / (float)SY_BLOCK) / (float)(b ? b : 120u));
    return n < SG_SHORT ? SG_SHORT : n > 65535u ? 65535u : n;
}
static UI_LATE void sg_fxrow(uint32_t to, uint32_t r, uint32_t len)      /* row r's settings into sg_fx[to]; its ticks */
{
    uint32_t q, i;
    sg_fx[to].n = (uint16_t)sg_slide(sg.s.r[r].g, len);
    for (q = 0; q < 2u; q++) {
        int32_t m = 0;
        for (i = 0; i < 2u; i++) {
            const uint32_t x = sg.s.r[r].x[2u * q + i], t = SGX_T(x);
            const int on = t && t != SY_SG_PTH && t != SY_SG_SEMI;
            if (t == SY_SG_SEMI) m += SGX_V(x);
            sg_fx[to].t[q][i] = on ? (uint8_t)t : 0u;
            sg_fx[to].d[q][i] = on ? (int8_t)SGX_V(x) : 0;
        }
        sg_fx[to].semi[q] = (int8_t)clamp(m, -63, 63);
    }
}
static UI_LATE void sg_fxnow(int on)     /* the row playing's settings to the engine (1 a knob's turn, at once; 2 the start, its slide); 0 off */
{
    static const uint8_t Z[2];
    const uint32_t l = plat_lock();
    if (!on) { sy_song_off(&S, Z, (const int8_t *)Z, SG_SHORT); sy_song_off(&SB, Z, (const int8_t *)Z, SG_SHORT); }
    else if (!sg_rt.took && !sg_rt.done) {
        const uint32_t w = on == 2 ? sg_slide(sg.s.r[sg.row].g, sg_rt.len) : SG_SHORT;
        sg_fxrow(0, sg.row, sg_rt.len);
        sy_song_off(&S, sg_fx[0].t[0], sg_fx[0].d[0], w);
        sy_song_off(&SB, sg_fx[0].t[1], sg_fx[0].d[1], w);
    }
    plat_unlock(l);
}
static UI_LATE void sg_load(uint32_t q, uint32_t i)      /* part q's patch i (ls_patch without the undo step) */
{
    const int sw = q != ed_part;
    if (sw) ls_swap();
    set.patch = (uint16_t)i;
    load_patch(i);
    if (sw) ls_swap();
    home_sig[0] = home_sig[1] = 0;
    ui.d_lcd = 1;
}
static UI_LATE void sg_home(uint32_t q, int back)        /* part q's patch with its edits kept; put back */
{
    const int sw = q != ed_part;
    uint32_t k;
    if (sw) ls_swap();
    if (back) {
        set.patch = sg.hp[q];
        for (k = 0; k < SH_LEN; k++) shadow[k] = sg.hs[q][k];
        sx_edit = sg.hx[q];
        ED_D = sg.hd[q];
        shadow_send();
    } else {
        sg.hp[q] = set.patch;
        for (k = 0; k < SH_LEN; k++) sg.hs[q][k] = shadow[k];
        sg.hx[q] = sx_edit;
        sg.hd[q] = ED_D;
    }
    if (sw) ls_swap();
    home_sig[0] = home_sig[1] = 0;
    ui.d_lcd = 1;
}
static UI_LATE void sg_put(uint32_t q, uint32_t p)       /* part q's patch by the song: the first time its own kept */
{
    if (!(sg.ph >> q & 1u)) { sg_home(q, 0); sg.ph |= (uint8_t)(1u << q); }
    sg_load(q, p);
}
static UI_LATE void sg_stage(uint32_t q, uint32_t p)     /* part q's patch p loaded for the line, not sounding before */
{
    uint32_t k;
    sg_st.hold = 1;
    RING_PUBLISH();
    sg_put(q, p);
    for (k = 0; k < 256u; k++) sg_st.pb[q][k] = pbuf[k];
#ifdef SY_TI_X
    for (k = 0; k < TIX_N; k++) sg_st.tx[q][k] = tix_pb[k];
#endif
    patch_req = -1;
    sg_st.slot[q] = (uint16_t)p;
    RING_PUBLISH();
    sg_st.on |= (uint8_t)(1u << q);
    sg_st.hold = 0;
}
#define SG_AHEAD 40u                     /* (ticks before the line: 150 ms at 120 BPM) */
static UI_LATE void sg_ahead(void)       /* the song plays, the next row is ready: its patches just before the line */
{
    uint32_t q;
    if ((int32_t)(sg_rt.end - ck.mt) > (int32_t)SG_AHEAD || patch_req >= 0) return;
    for (q = 0; q < (sg_rt.two ? 2u : 1u); q++) {
        const uint32_t p = sg_pth(sg.nrow, q);
        if (sg_st.on >> q & 1u) { if (sg_cur(q) != sg_st.slot[q]) sg_st.on &= (uint8_t)~(1u << q); }   /* (another chosen meanwhile) */
        else if (p != SG_NOP && p != sg_cur(q) && !sg_rt.done) sg_stage(q, p);
    }
}
static UI_LATE void sg_late(void)        /* the line passed: a row's patch that was not ready for it now (one at a time) */
{
    uint32_t q;
    for (q = 0; q < 2u; q++) {
        const uint32_t p = sg.lp[q];
        if (p == SG_NOP) continue;
        if (patch_req >= 0) return;
        sg.lp[q] = SG_NOP;
        if (p != sg_cur(q)) sg_put(q, p);
    }
}
static UI_LATE int sg_back(void)         /* stopped: the parts' own patches again; 1: still at it */
{
    uint32_t q;
    for (q = 0; q < 2u; q++)
        if (sg.ph >> q & 1u) {
            if (patch_req >= 0) return 1;
            sg.ph &= (uint8_t)~(1u << q);
            sg_home(q, 1);
        }
    return patch_req >= 0;
}
static UI_LATE uint32_t sg_chase(uint32_t r, uint32_t q) /* the patch part q has at row r: the last PTH up to it */
{
    uint32_t i, p = SG_NOP;
    for (i = 0; i <= r; i++) if (sg_ok(i)) { const uint32_t w = sg_pth(i, q); if (w != SG_NOP) p = w; }
    return p;
}
/* ---- the page */
static UI_LATE void sg_xt(uint32_t x, char *s)           /* a setting's value */
{
    const uint32_t t = SGX_T(x);
    if (t == SY_SG_PTH) {
        const char b[2] = {(char)('A' + (x - SGX_P) / UB_SLOTS), 0};
        text_cat(s, b);
        put_sint(s + text_len(s), (int32_t)((x - SGX_P) % UB_SLOTS) + 1, 0);
    } else if (t) {
        const int32_t v = SGX_V(x);
        if (v > 0) text_cat(s, "+");
        put_sint(s + text_len(s), v, 0);
    }
}
static UI_LATE void sg_sound(void);
static UI_LATE uint32_t sg_xoff(uint32_t c) { return c >= 2u && !SG_TWO; }
static UI_LATE void sg2_knob(uint32_t c, int32_t e, uint32_t sh)
{
    uint16_t *x;
    uint32_t t, v;
    if (sg.lazy && c >= 2u && !sp_runs()) sg_sound();   /* (its sounds first: a part B may come with them) */
    if (sg_xoff(c)) { app_say("Part B", "MULTI IS SINGLE"); return; }
    if (sg.sel >= sg.s.n && !sg_row()) return;
    x = &sg.s.r[sg.sel].x[c];
    t = SGX_T(*x);
    if (!sh && !t) { app_say("NO TYPE", "SHIFT + KNOB"); return; }
    if (sq_tt_on() && sqv.tt == SG_X + c + (sh ? 4u : 0u) && sg.uok) sg.dirty = 1;   /* (one turn: one step of undo) */
    else sg_mark();
    if (sh) {
        uint32_t n = (uint32_t)clamp((int32_t)t + e, 0, SY_SG_PTH);
        if (n == SY_SG_REV && c >= 2u) n = e > 0 ? n + 1u : n - 1u;   /* (the TI's reverb: part A's alone) */
        if (n == SY_SG_PTH && t != n) { v = sg_cur(c >> 1); *x = (uint16_t)(SGX_P + (v >= PU_0 && v < PU_0 + SGX_NP ? v - PU_0 : 0u)); }
        else if (n != t) *x = n ? SGX_X(n, t && t != SY_SG_PTH ? SGX_V(*x) : 0) : 0u;
    } else if (t == SY_SG_PTH) {         /* (the next slot with a patch) */
        int32_t k = (int32_t)(*x - SGX_P), d = e > 0 ? 1 : -1;
        while (e) {
            int32_t j = k + d;
            while (j >= 0 && j < (int32_t)SGX_NP && !patch_filled(PU_0 + (uint32_t)j)) j += d;
            if (j < 0 || j >= (int32_t)SGX_NP) break;
            k = j;
            e -= d;
        }
        *x = (uint16_t)(SGX_P + (uint32_t)k);
    } else *x = SGX_X(t, clamp(SGX_V(*x) + e, -63, 63));
    sg_rt.rdy = 0;
    if (sg_rt.run && sg.sel == sg.row) {
        sg_fxnow(1);
        if ((v = sg_pth(sg.row, c >> 1)) != SG_NOP) sg.lp[c >> 1] = (uint16_t)v;
    }
    ui.msg_until = 0;                    /* (NO TYPE and the like: over) */
    ui.d_lcd = 1;
    sq_title(SG_X + c + (sh ? 4u : 0u));
}
static UI_LATE void sg2_lcd(uint32_t t, char *a, char *v)        /* a setting's knob just turned */
{
    const uint32_t c = (t - SG_X) & 3u, x = sg.sel < sg.s.n ? sg.s.r[sg.sel].x[c] : 0u;
    static const char N[4][4] = {"A1 ", "A2 ", "B1 ", "B2 "};
    text_cat(a, N[c]);
    if (t >= SG_X + 4u) { text_cat(a, "TYPE"); text_cat(v, SGX_L[SGX_T(x)]); return; }
    text_cat(a, SGX_L[SGX_T(x)]);
    sg_xt(x, v);
}
static UI_LATE void sg2_body(int32_t h)
{
    const uint32_t sh = SS_SH, two = SG_TWO_V;
    static const char *const L[4] = {"A 1", "A 2", "B 1", "B 2"};
    uint32_t i, c, top, k;
    char s[12];
    if (sqv.what) {
        for (c = 0; c < 4u; c++) {
            const int32_t x = 36 + (int32_t)c * 49;
            cv_rect(x + 1, 0, 47, h, U_TRACK);
            ss_mid(x, 49, (h - FONT_B.h) / 2, &FONT_B, sh ? "TYPE" : L[c], c >= 2u && !two ? U_DIMTXT : sh ? u_acc : U_TEXT);
        }
        return;
    }
    if (!sg.s.n) {
        ss_mid(0, 232, 34, &FONT_L, "NO ROWS", U_DIMTXT);
        ss_mid(0, 232, 72, &FONT_B, "REC ADDS A ROW", U_DIMTXT);
        return;
    }
    top = sg_rt.run ? sg.row : sg.sel;   /* (four of them, the row playing or chosen among them) */
    top = top < 2u ? 0u : top - 2u;
    k = sg.s.n + (sg.s.n < SG_ROWS);
    if (top + 4u > k) top = k > 4u ? k - 4u : 0u;
    for (i = 0; i < 4u && top + i < k; i++) {
        const uint32_t n = top + i, pl = sg_rt.run && n == sg.row, se = n == sg.sel;
        const int32_t y = (int32_t)i * 36, ty = y + (35 - FONT_M.h) / 2;
        const uint16_t tc = pl ? U_ONACC : n < sg.s.n && sg.s.r[n].t ? U_TEXT : U_DIMTXT;
        cv_rect(0, y, 232, 35, pl ? u_acc : se ? U_TRACK : U_ROWOFF);
        if (se) cv_rect(0, y, 4, 35, pl ? U_ONACC : u_acc);
        if (n >= sg.s.n) { ss_mid(0, 232, ty, &FONT_M, "+", U_DIMTXT); continue; }
        s[0] = 0;
        put_sint(s, (int32_t)n + 1, 0);
        if (n < sg.s.n && (sg.s.r[n].g || sg.s.r[n].x[0] || sg.s.r[n].x[1] || (two && (sg.s.r[n].x[2] || sg.s.r[n].x[3])))) {   /* (its slide below, SHORT too: a row with a setting) */
            ss_mid(5, 31, y + 18 - FONT_B.h, &FONT_B, s, tc);
            ss_mid(5, 31, y + 34 - FONT_B.h, &FONT_B, SG_GS[sg.s.r[n].g], pl ? U_ONACC : U_DIMTXT);
        } else ss_mid(5, 31, ty, &FONT_M, s, tc);
        for (c = 0; c < (two ? 4u : 2u); c++) {
            const int32_t x = 36 + (int32_t)c * 49;
            const uint32_t v = sg.s.r[n].x[c];
            if (!v) { ss_mid(x, 49, ty, &FONT_M, "-", U_DIMTXT); continue; }
            s[0] = 0;
            sg_xt(v, s);
            ss_mid(x, 49, y + 18 - FONT_B.h, &FONT_B, SGX_S[SGX_T(v)], pl ? U_ONACC : U_DIMTXT);
            ss_mid(x, 49, y + 34 - FONT_B.h, &FONT_B, s, tc);
        }
    }
}
