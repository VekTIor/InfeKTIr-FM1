/* SPDX-License-Identifier: GPL-3.0-only */
/* (InfeKTIr 1.0.27) the simple sequencer, the audio interrupt's part (SQ_SIMPLE; the panel's: sq_simple.inc). It works
 * on the patterns, the notes sounding and the input of the sequencers before it (sq_pat_t, SQI, sq_latch, sq_play).
 * A pattern: 0 .. 64 steps, each a rest, a note or a chord (offsets from C4) with its length (SLIDE one of them) and velocity; its speed
 * (div's low 3 bits), swing (div's high 4 bits: a second step late by n/32 of a step) and
 * HOLD (pad SQ_NLAT clear: on). HOLD on: it runs by itself, a key moves it (its first note becomes the key) until
 * another key. HOLD off: it runs while a key is held, from its first step. Times in the shared clock's ticks */
static struct {
    uint32_t org, due;                   /* the grid's start; the step waiting's time */
    uint8_t pos, fst, gp, pend;          /* the step; none played yet; running (HOLD off: a key held); a step waits */
} ss_a[2] PLAT_POOL;
static sq_pat_t sg_nx[2] PLAT_POOL;      /* a song's next row's patterns (sq_song.inc sg_next) */
static UI_LATE void sg_line(uint32_t m, uint32_t ix)     /* audio interrupt, a song: tick m for part ix: the row's end: the next
                                          * row's pattern now, its first step at once; not ready: the row goes round again */
{
    if (m != sg_rt.end || (sg_rt.done >> ix & 1u)) return;
    if (sg_rt.rdy) {
        sq_all_off();
        sqpa[ix] = sg_nx[ix];
        {   /* (1.0.29) the row's patch, loaded ahead (sg_stage), and its settings, before its first notes */
            sy_synth *const sy = ix ? &SB : &S;
            if (sg_st.on >> ix & 1u) { patch_take(sy, sg_st.pb[ix], sg_st.tx[ix]); sg_st.on &= (uint8_t)~(1u << ix); }
            sg_fx[0].t[ix][0] = sg_fx[1].t[ix][0]; sg_fx[0].t[ix][1] = sg_fx[1].t[ix][1];
            sg_fx[0].d[ix][0] = sg_fx[1].d[ix][0]; sg_fx[0].d[ix][1] = sg_fx[1].d[ix][1];
            sg_fx[0].semi[ix] = sg_fx[1].semi[ix];
            sy_song_off(sy, sg_fx[0].t[ix], sg_fx[0].d[ix], sg_fx[1].n);
        }
        ss_a[ix].org = m;
        ss_a[ix].gp = ss_a[ix].fst = 1;
        ss_a[ix].pend = 0;
        sg_rt.done |= (uint8_t)(1u << ix);
    }
    if (ix < sg_rt.two) return;          /* (the last part: the line is done) */
    if (sg_rt.rdy) { sg_rt.len = sg_rt.nlen; sg_rt.rdy = 0; sg_rt.took = 1; }
    sg_rt.end += sg_rt.len;
    sg_rt.done = 0;
}
static UI_LATE uint32_t ss_held(void)    /* audio interrupt: a key or a MIDI note held for SQI */
{
    uint32_t w, any = 0;
    for (w = 0; w < 4u; w++) any |= SQI.keys[w] | SQI.midi[w];
    return any;
}
static UI_LATE int32_t ss_root(const sq_pat_t *q)   /* the pattern's first note (its chord's lowest), from C4 */
{
    uint32_t i;
    int8_t o[SQ_CHV];
    for (i = 0; i < SQ_STEPS(q->lc); i++) {
        const sq_step_t *t = &q->st[i];
        if (!(t->ev & SQ_ON) || !t->vel) continue;
        if ((t->ev & 15u) != SQ_CHORD) return t->off;
        (void)sq_chord(q, t, o);
        return o[0];
    }
    return 0;
}
#ifdef APP_HOST_CMD
static uint8_t ss_hl[64];                /* (the host: the notes played, the last two steps' times) */
static uint32_t ss_hn, ss_ht[2];
#endif
static UI_LATE void ss_fire(const sq_step_t *p, uint32_t sl)   /* audio interrupt: step p now, sl a step's ticks */
{
    uint8_t in[16];
    int8_t o[SQ_CHV];
    uint32_t i, n = 1, w = SQ_LEN(p->la & 31u) * sl >> 3;
    const uint32_t ev = p->ev & 15u, all = SQ_STEPS(SQPI.lc) * sl;
    int32_t b = SS_BASE;
    if (!(p->ev & SQ_ON) || !p->vel) return;
    if (sg_rt.run) b += sg_fx[0].semi[SQ_IIX];   /* (1.0.29: a song row's SEMI) */
    if (!sg_rt.run && sq_input(in)) b = (int32_t)in[0] - ss_root(&SQPI);
    if (ev == SQ_CHORD) n = sq_chord(&SQPI, p, o);
    else o[0] = p->off;                  /* (the events of the sequencer before, FING, POLY: as a note) */
    if (w > all) w = all;
    i = (uint32_t)(p - SQPI.st) + 1u;
    if ((SQPI.st[i < SQ_STEPS(SQPI.lc) ? i : 0u].la & 31u) == SS_SLIDE && w == sl) w += (SS_SW(SQPI.div) * sl >> 5) + 1u;   /* (into a
                                          * slide: held over it, a mono patch's envelopes go on) */
#ifdef APP_HOST_CMD
    ss_ht[1] = ss_ht[0]; ss_ht[0] = plat_ms();
    for (i = 0; i < n; i++) if (ss_hn < 64u) ss_hl[ss_hn++] = (uint8_t)(b + o[i]);
#endif
    for (i = 0; i < n; i++)
        if ((uint32_t)(b + o[i]) < 128u) {
            uint32_t *const k = &(SQ_IIX ? &SB : &S)->sl_key[(uint32_t)(b + o[i]) >> 5], m = 1u << ((uint32_t)(b + o[i]) & 31u);
            if ((p->la & 31u) == SS_SLIDE && !sq_af()) *k |= m; else *k &= ~m;
            sq_play((uint32_t)(b + o[i]), p->vel, w, SQ_LV | (sq_af() ? 4u : 0u));
        }
}
static UI_LATE void ss_tick(uint32_t m)  /* audio interrupt: the shared clock's tick m for SQI */
{
    const uint32_t ix = SQ_IIX, af = sq_af();
    uint32_t i, r, sl, n;
    for (i = 0; i < SQ_NT; i++)          /* (the notes ending; the arpeggiator fed: after this tick's steps, sq_endp) */
        if (SQI.nt[i].live && SQI.nt[i].off == (uint16_t)m) {
            if (af) SQI.nt[i].live = SQ_LVE;
            else { SQI.nt[i].live = 0; sq_emit(0x80u, SQI.nt[i].note, 0u); }
        }
    if (SQI.join) { SQI.join = 0; ss_a[ix].gp = 0; }
    if (sg_rt.run) sg_line(m, ix);
    if ((SQPI.pad & SQ_NLAT) && !sg_rt.run && !ss_held()) {   /* (HOLD off, no key: stopped, from its first step again) */
        if (ss_a[ix].gp) { ss_a[ix].gp = 0; sq_all_off(); }
        SQI.step = 0;
        return;
    }
    sl = 8u << CK_SH(SQPI.div);
    n = SQ_STEPS(SQPI.lc);
    if (!n) { ss_a[ix].gp = 0; return; }
    if (!ss_a[ix].gp) {                  /* (its start: HOLD off alone: at the key; else on the grid of both) */
        ss_a[ix].gp = ss_a[ix].fst = 1;
        ss_a[ix].pend = 0;
        ss_a[ix].org = (SQPI.pad & SQ_NLAT) && !sg_rt.run && !sqr[!ix].on && !S.xclk_on ? m : 0u;   /* (a MIDI clock in: its grid) */
    }
    r = m - ss_a[ix].org;
    if (!(r & (sl - 1u))) {
        i = ss_a[ix].fst ? 0u : ss_a[ix].pos + 1u;
        ss_a[ix].pos = (uint8_t)(i < n ? i : 0u);
        ss_a[ix].fst = 0;
        ss_a[ix].pend = 1;
        ss_a[ix].due = m + (r / sl & 1u ? SS_SW(SQPI.div) * sl >> 5 : 0u);
    }
    if (ss_a[ix].pend && (int32_t)(m - ss_a[ix].due) >= 0) {
        ss_a[ix].pend = 0;
        SQI.step = ss_a[ix].pos;
        if (ss_a[ix].pos < n && !(sq_pvm >> ix & 1u)) ss_fire(&SQPI.st[ss_a[ix].pos], sl);
    }
}
