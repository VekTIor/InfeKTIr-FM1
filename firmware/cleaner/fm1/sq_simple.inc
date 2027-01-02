/* SPDX-License-Identifier: GPL-3.0-only */
/* (InfeKTIr 1.0.27) the simple sequencer's page (SQ_SIMPLE; how it plays: sq_simple_a.inc). SEQ shows part A's, SEQ
 * again part B's (two parts), again SONG (sq_song.inc), again HOME. Stopped, the keys (and MIDI notes in) write: each is the next step, keys
 * struck together a chord, REC a rest, SHIFT + REC clears; running, they move the pattern (HOLD on) or play it while
 * held (HOLD off). K1 STEP, K2 VELOCITY, K3 NOTE, K4 its LENGTH (below 1/4 of a step: SLIDE); with SHIFT:
 * HOLD, SPEED, SWING, STEPS (the pattern's length)
 * (the owner's order). SELECT the
 * pattern (OFF, 1 .. 64), PRESET the patch, OCT- / OCT+ the octave, SAVE the pattern, SHIFT + HOME undo */
static UI_LATE int sg_play(void);
static UI_LATE int sg_pg2(void);
static UI_LATE void sg_page(void);
static UI_LATE void sg_lcd(char *a, char *v);
static UI_LATE uint32_t sg_look(void);
static UI_LATE void sg_draw(int all);
static UI_LATE uint32_t sg_lights(uint32_t *lb, uint32_t *mid);
#define SS_CH_MS 70u                     /* a key this soon after the one before, that one still down: its chord */
enum { SS_STEP = 1, SS_VEL, SS_NOTE, SS_NLEN, SS_HOLD, SS_SPEED, SS_SWING, SS_LENG, SS_PAT };
static const char *const SS_LB[] = {"", "STEP", "VELOCITY", "NOTE", "LENGTH", "HOLD", "SPEED", "SWING", "STEPS", "PATTERN"};
static const char *const SS_SPT[SQ_NDIV] = {"1/4", "1/8", "1/16", "1/32", "1/64"};
static struct { uint32_t t; uint8_t st, sh; } ss PLAT_POOL;   /* the last step written (+ 1) and when; SHIFT as drawn */
#define SS_N SQ_STEPS(sqp.lc)
#define SS_SH (plat_buttons() >> B_OCTDN & 1u)
static UI_LATE int ss_arm(void) { return ui.view == V_SEQ && !sq.run; }   /* the keys write */
static UI_LATE void ss_dirty(int big) { un.next = big ? UN_BIG | ++un.seq : 0u; (void)un_note(1u + UN_SQI); }
static UI_LATE void ss_len(uint32_t n)
{
    sqp.lc = (uint8_t)(0x80u | n);
    if (sqv.sel > n) sqv.sel = (uint8_t)n;
}
static UI_LATE int32_t ss_tgt(void)      /* the step K2, K3 and K4 change: the one chosen; past the last: the last; -1 none */
{
    const uint32_t n = SS_N;
    return !n ? -1 : (int32_t)(sqv.sel < n ? sqv.sel : n - 1u);
}
static UI_LATE uint32_t ss_notes(const sq_step_t *t, uint8_t *c)   /* a step's notes as a chord holds them (offset
                                          * + 64, lowest first, zeros after): how many, 0 a rest */
{
    int8_t o[SQ_CHV];
    uint32_t i, n = 0;
    for (i = 0; i < SQ_CHV; i++) c[i] = 0;
    if (!(t->ev & SQ_ON) || !t->vel) return 0;
    if ((t->ev & 15u) == SQ_CHORD) n = sq_chord(&sqp, t, o);
    else o[n++] = t->off;
    for (i = 0; i < n; i++) c[i] = (uint8_t)(o[i] + 64);
    return n;
}
static UI_LATE int ss_put(uint32_t s, const uint8_t *c, uint32_t n)   /* those notes into step s: 0 no room */
{
    sq_step_t *t = &sqp.st[s];
    if (n > 1u) {
        const uint32_t f = sq_ch_slot(s, c);
        if (f == SQ_CHN) return 0;
        t->off = (int8_t)f;
        t->ev = SQ_ON | SQ_CHORD;
    } else {
        t->off = (int8_t)((int32_t)c[0] - 64);
        t->ev = SQ_ON | SQ_NOTE;
    }
    return 1;
}
static UI_LATE int ss_room(void)         /* a step can be written at the cursor (1) */
{
    if (SQ_PATSH < 0) {                  /* (OFF: its pattern on again) */
        char t[12];
        if ((int32_t)SQ_PATV == sq_other()) { SQ_PATV = (uint8_t)((SQ_PATV + 1u) % SQ_PATS); sq_load(SQ_PATV); }
        seq_none(0, 0);
        sqv.sel = (uint8_t)SS_N;
        app_say(pat_text(t, "Pattern ", SQ_PATV + 1), "ON");
        if (SS_N) return 0;              /* (it has steps: shown first) */
    }
    if (sqv.sel >= SQ_NMAX) { app_say("Seq", "64 STEPS"); return 0; }
    return 1;
}
static UI_LATE void ss_next(uint32_t s)  /* step s written: the cursor on, the pattern longer at its end */
{
    if (s >= SS_N) ss_len(s + 1u);
    sqv.sel = (uint8_t)(s + 1u);
}
static UI_LATE void sr_down(uint32_t k, uint32_t note, uint32_t v)   /* slot k's note struck: heard, written */
{
    const uint32_t now = plat_ms(), held = sr_on();
    uint8_t c[SQ_CHV];
    int32_t o = (int32_t)note - SS_BASE;
    uint32_t i, n, s;
    if (sr.note[k]) sr_play(k, sr.note[k] - 1u, 0u);
    sr.note[k] = (uint8_t)(note + 1u);
    sr_play(k, note, v);
    while (o > SQ_OMAX) o -= 12;
    while (o < -SQ_OMAX) o += 12;
    if (ss.st && held && now - ss.t < SS_CH_MS && ss.st <= SS_N) {   /* (with the key before: its chord) */
        s = ss.st - 1u;
        n = ss_notes(&sqp.st[s], c);
        for (i = 0; i < n && c[i] < o + 64; i++) {}
        ss.t = now;
        if (!n || n == SQ_CHV || c[i] == o + 64) return;
        for (; n > i; n--) c[n] = c[n - 1u];
        c[i] = (uint8_t)(o + 64);
        for (n = 0; n < SQ_CHV && c[n]; n++) {}
        if (ss_put(s, c, n)) { un.next = UN_BIG | un.seq; (void)un_note(1u + UN_SQI); }
        return;
    }
    if (!ss_room()) return;
    s = sqv.sel;
    sq_step0(&sqp.st[s]);
    sqp.st[s].ev = SQ_ON | SQ_NOTE;
    sqp.st[s].off = (int8_t)o;
    sqp.st[s].vel = (uint8_t)v;
    ss_next(s);
    ss_dirty(1);
    ss.st = (uint8_t)(s + 1u);
    ss.t = now;
}
static UI_LATE void sr_up(uint32_t k)    /* slot k's note let go */
{
    if (!sr.note[k]) return;
    sr_play(k, sr.note[k] - 1u, 0u);
    sr.note[k] = 0;
}
static UI_LATE void sq_key(uint32_t k, int down) { (void)k; (void)down; }
static UI_LATE void sq_arm(void)         /* REC: a rest; SHIFT + REC: the pattern cleared */
{
    if (SS_SH) {
        uint32_t i;
        ui.shift_used = 1;
        if (SQ_PATSH < 0 || !SS_N) { app_say("Pattern", "EMPTY"); return; }
        for (i = 0; i < SQ_NMAX; i++) sqp.st[i].ev &= (uint8_t)~SQ_ON;
        ss_len(0);
        sq_cut[UN_SQI] = 1u;
        ss_dirty(1);
        app_say("CLEARED", un.nou ? "NO UNDO" : "SHIFT+HOME UNDO");
        return;
    }
    if (sq.run || !ss_room()) return;
    sq_step0(&sqp.st[sqv.sel]);
    ss_next(sqv.sel);
    ss_dirty(1);
    ss.st = 0;
}
static UI_LATE int sq_rec(void) { return 0; }
static UI_LATE void ss_pat(int32_t e)    /* SELECT: the pattern, OFF below 1 */
{
    const int32_t p0 = SQ_PATSH, p1 = sq_pat_step(p0, e);
    if (p1 == p0) return;
    if (p1 >= 0 && (uint32_t)p1 != SQ_PATV && !pk_gate(1u + UN_SQI, (uint32_t)p1)) return;   /* (unsaved edits fit
                                          * nowhere: asked) */
    sq_pv_cut();
    if (p1 >= 0 && ((uint32_t)p1 != SQ_PATV || p0 < 0)) { SQ_PATV = (uint8_t)p1; sq_load((uint32_t)p1); }
    if (p1 < 0) seq_none(0, 1);
    else if (p0 < 0) SQ_PADV &= (uint8_t)~SQ_DISARM;
    set_touch();
    sqv.sel = (uint8_t)SS_N;
    ss.st = 0;
}
static UI_LATE void sq_knob(uint32_t c, int32_t e)   /* SELECT (4), K1 .. K4 (0 .. 3); SHIFT: their other value */
{
    const uint32_t sh = c < 4u && SS_SH, n = SS_N;
    int32_t k;
    uint32_t i, d;
    if (sh) ui.shift_used = 1;
    if (pk.ask) { pk.ask = 0; ui.d_lcd = 1; return; }
    if (c == 4u) { ss_pat(e); sq_title(SS_PAT); return; }
    if (SQ_PATSH < 0) { app_say("Pattern", "OFF  SELECT"); return; }
    sq_title(c + (sh ? SS_HOLD : SS_STEP));
    ss.st = 0;
    if (!sh && c == 0u) { sqv.sel = (uint8_t)clamp((int32_t)sqv.sel + e, 0, (int32_t)n); return; }
    if (!sh && c == 1u) {                /* (the step's velocity, a chord's notes' together) */
        if ((k = ss_tgt()) < 0 || !ss_notes(&sqp.st[k], (uint8_t[SQ_CHV]){0})) return;
        d = (uint32_t)clamp((int32_t)sqp.st[k].vel + e, 1, 127);
        if (d == sqp.st[k].vel) return;
        sqp.st[k].vel = (uint8_t)d;
        if (!sq.run) sq_pv_play(&sqp.st[k], 400u, 0u);
    } else if (!sh && c == 2u) {         /* (the note, a chord's notes, by semitones) */
        uint8_t q[SQ_CHV];
        if ((k = ss_tgt()) < 0 || !(d = ss_notes(&sqp.st[k], q))) return;
        while (e && (q[0] + e < 64 - SQ_OMAX || q[d - 1u] + e > 64 + SQ_OMAX)) e -= e > 0 ? 1 : -1;
        if (!e) return;
        for (i = 0; i < d; i++) q[i] = (uint8_t)(q[i] + e);
        if (!ss_put((uint32_t)k, q, d)) return;
        if (!sq.run) sq_pv_play(&sqp.st[k], 400u, 0u);
    } else if (!sh) {                    /* (the step's length: SLIDE, 1/4, 1/2, 1 .. the pattern's) */
        int32_t l;
        uint32_t m = 2u;
        if ((k = ss_tgt()) < 0 || !ss_notes(&sqp.st[k], (uint8_t[SQ_CHV]){0})) return;
        while (m < SQ_LTOP && SQ_LEN(m + 1u) <= n * 8u) m++;
        l = (int32_t)(sqp.st[k].la & 31u);
        d = (uint32_t)clamp((l == (int32_t)SS_SLIDE ? -1 : l) + e, -1, (int32_t)m) & 31u;   /* (-1: SS_SLIDE) */
        if ((int32_t)d == l) return;
        sqp.st[k].la = (uint8_t)d;
    } else if (c == 0u) {                /* HOLD: right on, left off */
        const uint8_t p = (uint8_t)(e > 0 ? sqp.pad & ~SQ_NLAT : sqp.pad | SQ_NLAT);
        if (p == sqp.pad) return;
        sqp.pad = p;
        sq.lclr = 1;
    } else if (c == 3u) {                /* (the pattern shorter: the steps behind its end stay, for longer again) */
        const uint32_t l = (uint32_t)clamp((int32_t)n + e, 0, (int32_t)SQ_NMAX);
        if (l == n) return;
        if (sqv.sel == n && l > n) { ss_len(l); sqv.sel = (uint8_t)l; } else ss_len(l);
    } else if (c == 1u)
        sqp.div = (uint8_t)((sqp.div & 0xF0u) | (uint32_t)clamp((int32_t)(sqp.div & 15u) + e, 0, SQ_NDIV - 1));
    else
        sqp.div = (uint8_t)((sqp.div & 15u) | (uint32_t)clamp((int32_t)SS_SW(sqp.div) + e, 0, 15) << 4);
    ss_dirty(0);
}
static UI_LATE void seq_blk_fix(void) { if (sqv.sel > SS_N) sqv.sel = (uint8_t)SS_N; }
static UI_LATE void seq_blk(int32_t d) { octave(d); }
static UI_LATE void sq_button(int shift) /* SEQ: part A's page, part B's, HOME; SHIFT + SEQ: both stop */
{
    if (shift) {
        ui.shift_used = 1;
        sq_stop_all();
        app_say("Seq", "STOP");
        return;
    }
    if (ui.view == V_SEQ) {
        if (set.mx_mode != SY_M_SINGLE && sq_mi == sqv.first) { sq_show(!sq_mi); sqv.sel = (uint8_t)SS_N; }
        else { overlay_off(); sg_page(); }
        return;
    }
    if (ui.view == V_SONG && !sg_pg2()) { overlay_off(); qa_go(0); return; }
    if (ui.view == V_SONG) return;       /* (1.0.29: its second page) */
    if (ui.view == V_GLO && ui.gch == G_SEARCH) gd_close();
    overlay_off();
    pl_n = 0;
    sqv.menu = 0;
    sqv.first = set.mx_mode != SY_M_SINGLE ? ed_part : 0u;
    sq_page(sqv.first);
    sqv.sel = (uint8_t)SS_N;
}
/* the arpeggiator's PATTERN 0, USER: the rhythm of the part's sequencer pattern (its first 32 steps: on or a rest, how
 * long, how loud; not its notes); no steps: the eighths as before */
static sy_arp_u_t ss_au[2] PLAT_POOL;
static uint32_t ss_ah[2] PLAT_POOL;
static const uint8_t AP_L[16] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 73, 82, 91, 100, 109, 118, 127};   /* (the page's too) */
static UI_LATE void ss_arp(void)
{
    uint32_t i, k, n;
    for (i = 0; i < SQ_NI; i++) {
        const sq_pat_t *q = &sqpa[i];
        const uint32_t h = fnv(q, sizeof *q) | 1u, st = SQ_STEPS(q->lc) > 32u ? 32u : SQ_STEPS(q->lc);
        sy_arp_u_t *u = &ss_au[i];
#ifdef SY_TI_X
        const uint8_t *ap = (i == ed_part ? shadow : shadow_o) + SH_AP;
        (i ? &SB : &S)->arp_u = u;
        if (ap[0]) {                     /* (1.0.30: the patch has a rhythm of its own, app.c AP_N) */
            static const uint8_t AP_V[8] = {0, 1, 30, 60, 80, 100, 114, 127};
            const int m7 = (i == ed_part ? shadow : shadow_o)[129] == 7u;   /* (into the matrix: a step's byte is its velocity) */
            const uint32_t ha = (fnv(ap, AP_N) & ~3u) | (m7 ? 2u : 0u), sn = ap[0];
            if (ha == ss_ah[i]) continue;
            ss_ah[i] = ha;
            u->n = 0;
            for (k = n = 0; k < sn; k++) {
                const uint32_t st1 = ap[1u + k];
                if (!(m7 ? st1 : st1 & 7u)) continue;
                u->ev[n][0] = (uint8_t)(k * 6u); u->ev[n][1] = 1u;
                u->gl[n] = (uint16_t)AP_L[st1 >> 3 & 15u];
                u->dv[n++] = (int8_t)((int32_t)(m7 ? st1 : AP_V[st1 & 7u]) - 100);
            }
            for (k = 0; k < n; k++) {    /* (MEASURED, ap5: a step's gate is the time to the next one that is on (the last one's: to the pattern's end) x its length
                                          * / 127, by the patch's LENGTH against 64; ticks of 6 a step, 2 of the gate's a tick) */
                const uint32_t d = (k + 1u < n ? u->ev[k + 1u][0] : sn * 6u) - u->ev[k][0], g = (2u * d * u->gl[k] + 32u) >> 6;
                u->gl[k] = (uint16_t)(g ? g : 1u);
            }
            u->loop = (uint8_t)(sn * 6u);
            u->n = (uint8_t)n;
            continue;
        }
#else
        (i ? &SB : &S)->arp_u = u;
#endif
        if (h == ss_ah[i]) continue;
        ss_ah[i] = h;
        for (k = n = 0; k < st; k++) {
            if (!(q->st[k].ev & SQ_ON) || !q->st[k].vel) continue;
            u->ev[n][0] = (uint8_t)(k * 6u);
            u->ev[n][1] = (uint8_t)((q->st[k].la & 31u) == SS_SLIDE ? 2u : q->st[k].la & 31u);
            u->gl[n] = 0;
            u->dv[n++] = (int8_t)((int32_t)q->st[k].vel - 100);
        }
        for (k = 0; k < n; k++) {        /* (a step as written: half the time to the next one, the TI's as shipped;
                                          * another LENGTH, a demo's: that) */
            const uint32_t d = (k + 1u < n ? u->ev[k + 1u][0] : st * 6u + u->ev[0][0]) - u->ev[k][0], c = u->ev[k][1],
                           g = c == 2u ? 1u + 2u * d : 1u + SQ_LEN(c) * 3u;
            u->ev[k][1] = (uint8_t)(g > 253u ? 253u : g);
        }
        u->n = (uint8_t)n;
        u->loop = (uint8_t)(n ? st * 6u : 0u);
    }
}
static uint16_t ss_lp[2] PLAT_POOL;      /* each part's patch as last seen + 1 */
static UI_LATE void ss_follow(void)      /* a part has another patch: the pattern saved with it (ss_link), the
                                          * sequencers stopped alone; the other part's pattern stays its own */
{
    uint32_t i, n;
    for (i = 0; i < SQ_NI; i++) {
        const uint32_t p = i == ed_part ? set.patch : patch_o;
        uint8_t *me = i ? &set.sqb_pat : &set.sq_pat, *ot = i ? &set.sq_pat : &set.sqb_pat, *pd = i ? &set.sqb_pad : &set.sq_pad;
        const uint8_t m = sq_mi;
        if (ss_lp[i] == (uint16_t)(p + 1u)) continue;
        ss_lp[i] = (uint16_t)(p + 1u);
        if (SQ_RUNS || (i && set.mx_mode == SY_M_SINGLE) || un.n * 10u >= JR_N * 9u || pk.m || !(n = ss_link(p))) continue;
        if (*me == n - 1u && !(*pd & SQ_DISARM)) continue;
        if (*ot == n - 1u && *me != n - 1u) {
            if (set.mx_mode != SY_M_SINGLE) continue;   /* (two parts, the other plays it) */
            *ot = *me;                   /* (one part: part B's unused choice gives way) */
            sq_mi = 1;
            *me = (uint8_t)(n - 1u);
            sq_load(*ot);
        }
        *me = (uint8_t)(n - 1u);
        *pd &= (uint8_t)~SQ_DISARM;
        sq_mi = (uint8_t)i;
        sq_load(n - 1u);
        sq_mi = m;
        if (i == m) { sqv.sel = (uint8_t)SS_N; ss.st = 0; }
    }
}
static UI_LATE void sq_idle(uint32_t now)        /* app_frame */
{
    uint32_t i;
    ss_follow();
    ss_arp();
    pv_tick(now);
    sq_pv_idle(now);
    sqv.arec = (uint8_t)ss_arm();        /* (the keys write: MIDI notes in too, sr_mi_in) */
    sqv.arec_mi = UN_SQI;
    sq_metro = (uint8_t)(sqv.arec ? 1u + UN_SQI : 0u);
    if (!sqv.arec) sr_end();
    for (i = 0; i < SQ_NI; i++)          /* (nothing left to play: the keys sound again) */
        if (!sg_rt.run && sqr[i].run && sq_silent(&sqpa[i])) sq_on_i(i, 0);
    sq_hold_sync();
    if (un.say && now - un.say_t >= 1400u) {
        app_say(un.say == UN_SAY_NEAR ? "EDITS NEARLY FULL" : "EDITS FULL", un.say == UN_SAY_NEAR ? "SAVE" : "NO UNDO  SAVE");
        un.say = 0;
    }
    if (un.wn && un.n * 4u < JR_N * 3u) un.wn = 0;
    if (JR_ANY && !store_wait() && now - un.t >= SQ_SAVE_MS) {
        un.t = now;
        (void)jr_store(jr_pats());
    }
}
static UI_LATE void seq_play(int go)     /* PLAY, or MIDI START (2) / STOP: the patterns with a note start together */
{
    if (go) {
        sr_end();
        sq_pvm = 0;
        if (sqv.last == 3u) {            /* (SONG the last of the pages shown: the song) */
            app_say("Song", sg_play() ? "PLAY" : "EMPTY");
            return;
        }
        if (!(set.sq_pad & SQ_DISARM) && !sq_silent(&sqpa[0])) sq_on_i(0, 1);
        if (!(set.sqb_pad & SQ_DISARM) && set.mx_mode != SY_M_SINGLE && !sq_silent(&sqpa[1])) sq_on_i(1, 1);
        app_say("Seq", SQ_RUNS ? "PLAY" : "NO STEPS");
    } else {
        sq_stop_all();
        app_say("Seq", "STOP");
    }
}
static UI_LATE uint32_t sq_lights(uint32_t lk, uint32_t *lb, uint32_t *dim, uint32_t *mid)   /* SEQ on the beat; the
                                          * page: every key half lit, the notes of the step playing (stopped: chosen)
                                          * bright; elsewhere while it runs one key dark, moving */
{
    const sq_rt_t *q = sq.run ? &sq : &sqr[!sq_mi];
    const uint32_t beat = q->run && !(q->step & 3u);
    *dim = *mid = 0;
    if (ui.view == V_SONG) return sg_lights(lb, mid);
    if (beat != (ui.view == V_SEQ)) *lb |= 1u << B_SEQ;
    if (ui.view != V_SEQ) {
        const uint32_t r = q->run ? 1u << SQ_KEY[q->step & 15u] : 0u;
        return KEYS_DARK ? r : lk & ~r;
    }
    {
        uint8_t c[SQ_CHV];
        const int32_t s = sq.run ? (int32_t)(sq.step < SS_N ? sq.step : 0u) : ss_tgt();
        uint32_t i, m = 0, n = s < 0 || SQ_PATSH < 0 ? 0u : ss_notes(&sqp.st[s], c);
        for (i = 0; i < n; i++) {
            const int32_t k = (int32_t)c[i] - 64 + SS_BASE - 53 - 12 * set.oct - set.tr;
            if (k >= 0 && k < (int32_t)NKEYS) m |= 1u << k;
        }
        *mid = ((1u << NKEYS) - 1u) & ~m;
        return m;
    }
}
/* the page */
static UI_LATE void ss_lent(const sq_step_t *t, char *v)   /* a step's length as text: in steps */
{
    const uint32_t l = t->la & 31u;
    if (l == SS_SLIDE) text_cat(v, "SLIDE");
    else if (l < 2u) text_cat(v, l ? "1/2" : "1/4");
    else put_sint(v + text_len(v), (int32_t)(SQ_LEN(l) >> 3), 0);
}
static UI_LATE void ss_val(uint32_t w, char *v)   /* a value as text */
{
    const int32_t t = ss_tgt();
    uint8_t c[SQ_CHV];
    uint32_t n;
    if (w == SS_STEP) {
        if (sqv.sel >= SS_N) text_cat(v, "END");
        else { put_sint(v, sqv.sel + 1, 0); text_cat(v, "/"); put_sint(v + text_len(v), (int32_t)SS_N, 0); }
    } else if (w == SS_LENG) put_sint(v, (int32_t)SS_N, 0);
    else if (w == SS_NOTE) {
        if (t < 0 || !(n = ss_notes(&sqp.st[t], c))) { text_cat(v, t < 0 ? "-" : "REST"); return; }
        note_text((uint32_t)((int32_t)c[0] - 64 + SS_BASE), v);
        if (n > 1u) { text_cat(v, "+"); put_sint(v + text_len(v), (int32_t)n - 1, 0); }
    } else if (w == SS_VEL) { if (t < 0 || !ss_notes(&sqp.st[t], c)) text_cat(v, "-"); else put_sint(v, sqp.st[t].vel, 0); }
    else if (w == SS_HOLD) text_cat(v, sqp.pad & SQ_NLAT ? "OFF" : "ON");
    else if (w == SS_SPEED) text_cat(v, SS_SPT[sqp.div & 7u]);
    else if (w == SS_SWING) { put_sint(v, 50 + (int32_t)(SS_SW(sqp.div) * 50u / 32u), 0); text_cat(v, "%"); }
    else if (w == SS_NLEN) { if (t < 0 || !ss_notes(&sqp.st[t], c)) text_cat(v, "-"); else ss_lent(&sqp.st[t], v); }
    else if (w == SS_PAT) { if (SQ_PATSH < 0) text_cat(v, "OFF"); else put_sint(v, SQ_PATSH + 1, 0); }
}
static UI_LATE void sq_lcd(char *a, char *v)
{
    if (ui.view == V_SONG) { sg_lcd(a, v); return; }
    if (sq_tt_on()) {
        if (sqv.tt == SQ_TT_TEMPO) { text_cat(a, "TEMPO"); put_sint(v, (int32_t)tp_show(), 0); return; }
        text_cat(a, SS_LB[sqv.tt]);
        ss_val(sqv.tt, v);
        return;
    }
    text_cat(a, set.mx_mode == SY_M_SINGLE ? "SEQ" : sq_mi ? "SEQ B" : "SEQ A");
    if (SQ_PATSH < 0) { text_cat(v, "OFF"); return; }
    text_cat(v, "P");
    put_sint(v + 1, SQ_PATSH + 1, 0);
    text_cat(v, sq.run ? " PLAY" : " STOP");
}
#define SS_VV (sq_tt_on() && sqv.tt == SS_VEL)   /* K2 just turned: the bars are the velocities */
static UI_LATE uint32_t ss_sig(uint32_t w)       /* what part w shows (never 0) */
{
    const uint32_t s = sq.run ? sq.step : sqv.sel, g = (uint32_t)(SQ_PATSH + 1) << 1 | 1u;
    if (w == 0u) return g | (uint32_t)sqp.div << 8 | (uint32_t)(sqp.pad & SQ_NLAT) << 16;
    if (w == 3u) return 1u | SS_SH << 1;
    return (fnv(&sqp, sizeof sqp) ^ (s << 8 | (uint32_t)(ss.st == SS_N) << 15 | (uint32_t)sq.run << 16 | (uint32_t)sqv.sel << 20) ^ g << 24 ^ (uint32_t)SS_VV << 30) | 1u;
}
static UI_LATE void seq_frame(void)      /* the strip when it changes */
{
    const uint32_t l = (sq_tt_on() ? 0x80000000u ^ fnv(&sqp, sizeof sqp) ^ (uint32_t)sqv.tt << 24 ^ sqv.sel
                                     ^ (sqv.tt == SQ_TT_TEMPO ? tp_show() << 8 : 0u) : sq.run | (uint32_t)sq_mi << 1)
                       ^ (uint32_t)(SQ_PATSH + 1) << 4;
    const uint32_t w = ui.view == V_SONG ? sg_look() : l;
    if (w != sqv.lcd) { sqv.lcd = w; ui.d_lcd = 1; }
}
static UI_LATE void ss_big(int32_t y, const char *s, uint16_t c)   /* s at twice FONT_L's size, in the middle */
{
    const felucca_font_t *f = &FONT_L;
    int32_t x = 116 - text_w(f, s);
    for (; *s; s++) {
        const uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u;
        const uint8_t *gd = f->data + f->off[gi], *p = gd + 3;
        const int32_t top = gd[0], nh = gd[1], x0 = x + 2 * (gd[2] - (int32_t)f->pad);
        int32_t gx, gy;
        for (gy = 0; gy < 2 * nh; gy++)  /* (between the pixels: the mean of the four around, so its edges are smooth) */
            for (gx = 0; gx < 2 * (int32_t)w; gx++) {
                const int32_t ax = (gx - 1) >> 1, ay = (gy - 1) >> 1;
                int32_t i, a = 0;
                for (i = 0; i < 4; i++) {
                    const int32_t qx = ax + (i & 1), qy = ay + (i >> 1);
                    if (qx < 0 || qy < 0 || qx >= (int32_t)w || qy >= nh) continue;
                    a += (p[(uint32_t)qy * bpr + (uint32_t)qx / 2u] >> (qx & 1 ? 0 : 4) & 15)
                         * (((i & 1) != 0) == ((gx & 1) == 0) ? 3 : 1) * (((i >> 1) != 0) == ((gy & 1) == 0) ? 3 : 1);
                }
                a = (a / 16 - 4) * 256 / 7;   /* (steeper: as sharp as the text beside it) */
                if (a > 0) cv_blend(x0 + gx, y + 2 * top + gy, c, (uint32_t)(a > 256 ? 256 : a));
            }
        x += 2 * f->adv[gi];
    }
}
static UI_LATE void ss_mid(int32_t x, int32_t w, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x + (w - text_w(f, s)) / 2, y, f, s, c);
}
static UI_LATE void ss_body(int32_t h)   /* the page's part sqv.what */
{
    const uint32_t n = SQ_PATSH < 0 ? 0u : SS_N, w = sqv.what;
    const int32_t at = sq.run ? (int32_t)(sq.step < n ? sq.step : 0u) : ss_tgt();
    char s[44];
    uint32_t i;
    s[0] = 0;
    if (w == 0u) {
        const int on = !(sqp.pad & SQ_NLAT);
        ss_val(SS_SPEED, s);
        cv_text(2, (h - FONT_B.h) / 2, &FONT_B, s, U_TEXT);
        s[0] = 0;
        text_cat(s, "SW ");
        ss_val(SS_SWING, s + 3);
        s[5] = 0;
        cv_text(46, (h - FONT_B.h) / 2, &FONT_B, s, SS_SW(sqp.div) ? U_TEXT : U_DIMTXT);
        cv_rect(182, 1, 50, h - 2, on ? u_acc : U_TRACK);
        ss_mid(182, 50, (h - FONT_B.h) / 2, &FONT_B, "HOLD", on ? U_ONACC : U_DIMTXT);
    } else if (w == 1u) {
        const int end = !sq.run && sqv.sel >= n;
        uint8_t c[SQ_CHV];
        if (SQ_PATSH < 0) text_cat(s, "OFF");
        else if (!n) text_cat(s, "PLAY A KEY");
        else if (end && ss.st != n) text_cat(s, n < SQ_NMAX ? "+" : "FULL");   /* (at the end, nothing just written) */
        else ss_val(SS_NOTE, s);
        if (n && sq.run) {               /* (the step sounding, not the one chosen) */
            const uint32_t k = ss_notes(&sqp.st[at], c);
            s[0] = 0;
            if (!k) text_cat(s, "REST");
            else { note_text((uint32_t)((int32_t)c[0] - 64 + SS_BASE), s); if (k > 1u) { text_cat(s, "+"); put_sint(s + text_len(s), (int32_t)k - 1, 0); } }
        }
        if (n || SQ_PATSH < 0) ss_big(0, s, n && ss_notes(&sqp.st[at], c) && !(end && ss.st != n) ? U_TEXT : U_DIMTXT);
        else ss_mid(0, 232, 22, &FONT_L, s, U_DIMTXT);
        s[0] = 0;
        if (end && n >= SQ_NMAX) text_cat(s, "64 STEPS");
        else if (n) {
            text_cat(s, end ? "NEXT STEP " : "STEP ");
            put_sint(s + text_len(s), end ? (int32_t)n + 1 : at + 1, 0);
            if (!end) { text_cat(s, "/"); put_sint(s + text_len(s), (int32_t)n, 0); }
            if (!end && ss_notes(&sqp.st[at], c)) { text_cat(s, "  VEL "); put_sint(s + text_len(s), sqp.st[at].vel, 0);
                if ((sqp.st[at].la & 31u) == SS_SLIDE) text_cat(s, "  SLIDE"); else { text_cat(s, "  LEN "); ss_lent(&sqp.st[at], s + text_len(s)); } }
        }
        ss_mid(0, 232, h - FONT_B.h, &FONT_B, s, U_DIMTXT);
    } else if (w == 2u) {
        const uint32_t cur = sq.run ? (uint32_t)at : sqv.sel, b = (cur && cur == n && !(n & 15u) ? cur - 1u : cur) >> 4;   /* (at a full
                                          * block's end: that block still) */
        const int32_t y1 = h - 14;
        int32_t lo = 127, hi = 0;
        for (i = 0; i < n; i++) {        /* (the pattern's lowest and highest note: an octave at least) */
            uint8_t c[SQ_CHV];
            const uint32_t m = ss_notes(&sqp.st[i], c);
            if (m && c[0] < lo) lo = c[0];
            if (m && c[m - 1u] > hi) hi = c[m - 1u];
        }
        if (hi - lo < 12) hi = lo + 12;
#define SS_Y(c) (((int32_t)(c) - lo) * (y1 - 10) / (hi - lo) + 8)
        for (i = 0; i < 16u; i++) {
            const uint32_t k = b * 16u + i;
            const int32_t x = 1 + (int32_t)i * 58 / 4 ;
            uint8_t c[SQ_CHV], q[SQ_CHV];
            const uint32_t m = k < n ? ss_notes(&sqp.st[k], c) : 0u;
            const int vv = SS_VV;
            int32_t t = m && vv ? 2 + sqp.st[k].vel * (y1 - 4) / 127 : m ? SS_Y(c[0]) : k < n ? 3 : 1;
            const uint32_t l = m ? sqp.st[k].la & 31u : 2u;
            cv_rect(x, y1 - t, l == 0u ? 4 : l == 1u ? 7 : 12, t, k >= n ? U_TRACK : k == cur ? u_acc : m ? mix565(U_TRACK, U_TEXT, 120u) : U_DIMTXT);
            if (l == SS_SLIDE && !vv && ss_notes(&sqp.st[k ? k - 1u : n - 1u], q)) {   /* (a slide: from the height of the
                                          * note before to its own) */
                const int32_t t0 = SS_Y(q[0]);
                int32_t j;
                cv_rect(x, y1 - (t > t0 ? t : t0), 9, t > t0 ? t : t0, U_BG);
                for (j = 0; j < 9; j++) { const int32_t y = t0 + (t - t0) * j / 9; cv_rect(x + j, y1 - y, 1, y, k == cur ? u_acc : mix565(U_TRACK, U_TEXT, 120u)); }
            }
            if (l > 2u && l != SS_SLIDE) {   /* (longer than its step: a line over the steps it holds) */
                const int32_t x1 = 1 + (int32_t)(i + (SQ_LEN(l) >> 3)) * 58 / 4 - 3;
                cv_rect(x + 12, y1 - t, (x1 > 231 ? 231 : x1) - x - 12, 2, k == cur ? u_acc : U_DIMTXT);
            }
            for (t = 1; t < (int32_t)m && !vv; t++)   /* (a chord's other notes: lines above its lowest) */
                cv_rect(x, y1 - SS_Y(c[t]), 12, 2, k == cur ? u_acc : U_DIMTXT);
            if (k == cur) cv_rect(x, y1 + 2, 12, 2, u_acc);
        }
        for (i = 0; i < 4u; i++) cv_rect(98 + (int32_t)i * 10, h - 6, 6, 4, i == b ? u_acc : i * 16u < n ? U_DIMTXT : U_TRACK);
    } else {
        const uint32_t sh = SS_SH;
        for (i = 0; i < 4u; i++) {
            const char *l = i == 1u && !sh ? "VELO" : SS_LB[i + (sh ? SS_HOLD : SS_STEP)];
            cv_rect((int32_t)i * 58 + 1, 0, 56, h, U_TRACK);
            ss_mid((int32_t)i * 58, 58, (h - FONT_B.h) / 2, &FONT_B, l, sh ? u_acc : U_TEXT);
        }
    }
}
static UI_LATE void seq_draw(int all)
{
    static const uint8_t Y[5] = {0, 22, 100, 151, 171};   /* the parts' tops */
    uint32_t i, g;
    if (ui.view == V_SONG) { sg_draw(all); return; }
    if (all) {
        lcd_fill(4, UI_ROW0_Y, 232, UI_BODY_H, U_BG);
        for (i = 0; i < 4u; i++) SQ_PART[i] = 0;
    }
    for (i = 0; i < 4u; i++) {
        if ((g = ss_sig(i)) == SQ_PART[i]) continue;
        SQ_PART[i] = g;
        sqv.what = (uint8_t)i;
        part_bands(0, Y[i], 232, Y[i + 1u] - Y[i] - 2, ss_body);
    }
}
