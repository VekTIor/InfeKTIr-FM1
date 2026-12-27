/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 VekTIor (InfeKTIr-FM1) */
/* (InfeKTIr 1.0.28) the HOME screen (HOME_NEW), the owner's design: the top bar (MULTI's mode, the logo's emblem that
 * lights on the beat, the tempo, the load as a bar, red near the limit); one sound: its place and name large, its level
 * a thin line; two sounds: a row each, the part edited dark; the second bar (the voices, the octave and the transpose
 * when not 0, the port MIDI comes in on; a message; what the knob turned does); the knobs: K1 .. K3 three parameters of
 * the part edited, K4 the part. With SHIFT (OCT- held) TRANSPOSE, VOL A, VOL B, MULTI's mode. It covers the whole screen
 * (no strip): the lists (PRESET's) come up over it with the strip as before */
#define HS_BAR RGB0(0x28, 0x28, 0x28)
#define HS_ROW RGB0(0x38, 0x38, 0x38)
#define HS_LIT RGB0(0xE8, 0xE8, 0xF8)
#define HS_DIM RGB0(0xA8, 0xA8, 0xA8)
#define HS_MID RGB0(0x58, 0x58, 0x58)
#define HS_LOGO RGB0(0x88, 0x88, 0x88)
#define HS_BLK U_TRACK
#define HS_SHB RGB0(0x98, 0x98, 0x98)
#define HS_RED RGB0(0xC8, 0x60, 0x58)
#define HS_INK RGB0(0x28, 0x28, 0x28)
#define HS_LN RGB0(0xA0, 0xA0, 0xA0)
#define HS_TURN_MS 2000u                 /* a knob's block light, its parameter's name in the second bar, this long */
#define HS_CPU_ON 76u                    /* the load's bar red from here (near GOV_PCT: the voices held back), grey again */
#define HS_CPU_OFF 71u                   /* below here */
#define HS_CPUX 169                      /* "CPU" in the top bar */
#define HS_EW 18
#define HS_EH 20
/* the emblem, 18 x 20, a pixel's coverage 0 .. 15, two a byte (tools/splash/mk_emblem.py, from the logo) */
#include "home_emblem.h"
static struct {
    uint32_t sg[12];                     /* what each part shows as drawn (0: draw it) */
    uint32_t tt, mt, ct, vt, bt;         /* a knob turned last; the looks at the levels, the load, the voices, the beat */
    float ph;                            /* the beat's phase, 0 .. 1 */
    uint8_t was, on;                     /* HOME up as last seen */
    uint8_t tk, tsh;                     /* the knob turned (+ 1), with SHIFT */
    uint8_t cpu, red, vo, em, lv[2];     /* the load, its bar red, the voices, the emblem's step, the levels (0 .. 255) */
    uint8_t part;                        /* (draw) the row, the knob drawn */
} hsv PLAT_POOL;
#define HS_TWO (set.mx_mode != SY_M_SINGLE)
#define HS_SH (plat_buttons() >> B_OCTDN & 1u)
static const uint8_t HS_KB[3] = {40, 42, 44};   /* K1 .. K3 without soft knobs of the patch: CUTOFF, RESO, ENV AMT */
static const char *const HS_KN[2][4] = {{"Filter 1 Cutoff", "Filter 1 Resonance", "Filter 1 Env Amount", ""},
                                        {"Transpose", "Part A Volume", "Part B Volume", "Mode"}};
static UI_LATE int hs_on(void)           /* HOME itself is up: no list over it */
{
    const uint32_t now = plat_ms();
    return ui.view == V_QUICK && !ui.qpos && !fv.ed && (!ui.plist_until || now >= ui.plist_until)
           && (!ui.vl_until || now >= ui.vl_until);
}
static UI_LATE void hs_big(int32_t xm, int32_t base, const char *s, uint16_t c, int32_t q)   /* s in FONT_L at q / 256 of
                                          * its size, its middle at xm, its line's foot at base */
{
    const felucca_font_t *f = &FONT_L;
    int32_t x = xm * 256 - text_w(f, s) * q / 2;
    for (; *s; s++) {
        const uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u;
        const uint8_t *gd = f->data + f->off[gi], *p = gd + 3;
        const int32_t top = gd[0], nh = gd[1], st = 65536 / q;
        const int32_t x0 = (x + (gd[2] - (int32_t)f->pad) * q) >> 8, y0 = base + ((top - 25) * q >> 8);   /* (25: its foot) */
        const int32_t dw = ((int32_t)w * q >> 8) + 2, dh = (nh * q >> 8) + 2;
        int32_t gx, gy;
        for (gy = 0; gy < dh; gy++) {
            const int32_t sy = gy * st + st / 2 - 128, iy = sy >> 8, fy = sy & 255;
            if (y0 + gy + cv_oy < cv_y0 || y0 + gy + cv_oy >= cv_y1) continue;
            for (gx = 0; gx < dw; gx++) {
                const int32_t sx = gx * st + st / 2 - 128, ix = sx >> 8, fx = sx & 255;
                int32_t i, a = 0;
                for (i = 0; i < 4; i++) {
                    const int32_t qx = ix + (i & 1), qy = iy + (i >> 1);
                    if (qx < 0 || qy < 0 || qx >= (int32_t)w || qy >= nh) continue;
                    a += (p[(uint32_t)qy * bpr + (uint32_t)qx / 2u] >> (qx & 1 ? 0 : 4) & 15) * (i & 1 ? fx : 256 - fx)
                         * (i >> 1 ? fy : 256 - fy) >> 8;
                }
                a = (a - 1920) * 3 / 40 + 128;   /* (0 .. 3840: steeper about the middle, as sharp as the text) */
                if (a > 0) cv_blend(x0 + gx, y0 + gy, c, (uint32_t)(a > 256 ? 256 : a));
            }
        }
        x += f->adv[gi] * q;
    }
}
static UI_LATE void hs_mid(int32_t xm, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(xm - text_w(f, s) / 2, y, f, s, c);
}
static UI_LATE void hs_right(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s), y, f, s, c);
}
static UI_LATE const char *hs_mode(int shrt)     /* MULTI's mode; shrt: for K4's block */
{
    static const char *const N[SY_M_N] = {"SINGLE", "LAYER", "SPLIT", "CHANNEL"};
    if (set.eng && !shrt) return "MIDI ONLY";
    return shrt && set.mx_mode == SY_M_CHANNELS ? "CH" : N[set.mx_mode < SY_M_N ? set.mx_mode : 0u];
}
static UI_LATE void hs_bpm(char *s) { s[0] = 0; put_sint(s, (int32_t)tp_show(), 0); text_cat(s, " BPM"); }
static UI_LATE int32_t hs_ex(void)       /* the emblem's place: it and the tempo in the middle between the mode and CPU */
{
    char s[12];
    int32_t a = 8 + text_w(&FONT_B, hs_mode(0)), w;
    hs_bpm(s);
    w = HS_EW + 5 + text_w(&FONT_B, s);
    return (a + HS_CPUX - w) / 2;
}
static UI_LATE void hs_emb(int32_t x, int32_t y) /* the emblem at the beat's step */
{
    const uint16_t c = mix565(HS_LOGO, HS_LIT, hsv.em * 32u);
    int32_t i, j;
    for (j = 0; j < HS_EH; j++)
        for (i = 0; i < HS_EW; i++) {
            const uint32_t a = HS_EMBLEM[j * HS_EW / 2 + i / 2] >> (i & 1 ? 0 : 4) & 15u;
            if (a) cv_blend(x + i, y + j, c, a * 17u + (a >> 3));
        }
}
static UI_LATE void hs_cpu(int32_t x, int32_t y)
{
    const int32_t w = (int32_t)(hsv.cpu > 100u ? 100u : hsv.cpu) * 28 / 100;
    cv_rect(x, y, 28, 12, HS_MID);
    if (w) cv_rect(x, y, w, 12, hsv.red ? HS_RED : RGB0(0xC8, 0xC8, 0xC8));
}
static UI_LATE void hs_bemb(int32_t h) { cv_rect(0, 0, HS_EW, h, HS_BAR); hs_emb(0, 0); }
static UI_LATE void hs_bcpu(int32_t h) { (void)h; hs_cpu(0, 0); }
static UI_LATE void hs_btop(int32_t h)
{
    const int32_t x = hs_ex();
    char s[12];
    cv_rect(0, 0, 232, h, HS_BAR);
    cv_text(8, 7, &FONT_B, hs_mode(0), HS_LIT);
    hs_emb(x, 5);
    hs_bpm(s);
    cv_text(x + HS_EW + 5, 7, &FONT_B, s, HS_LIT);
    cv_text(HS_CPUX, 7, &FONT_B, "CPU", HS_DIM);
    hs_cpu(199, 9);
}
/* the patch's type (bytes 251, 252: the Virus' Category 1, 2; the maker's list, its order seen in two banks' names too;
 * 17 .. 21, the TI's own later ones: not known for sure, not shown) */
static const char *const HS_TYPE[17] = {"", "LEAD", "BASS", "PAD", "DECAY", "PLUCK", "ACID", "CLASSIC", "ARP", "EFFECT", "DRUMS",
                                        "PERC", "INPUT", "VOCODER", "FAV 1", "FAV 2", "FAV 3"};
static UI_LATE const char *hs_type(uint32_t p)
{
    const uint8_t *b = p == ed_part ? shadow : shadow_o;
    const uint32_t t = b[251] ? b[251] : b[252];
    return t < 17u ? HS_TYPE[t] : "";
}
static UI_LATE void hs_patch(uint32_t p, char *n, char *s)       /* part p's patch: its place "A 001", its name */
{
    const int own = p == ed_part;
    char t[24];
    uint32_t i, k = 0;
    t[0] = 0;
    patch_label(t, own ? set.patch : patch_o, own ? shadow : shadow_o);
    n[0] = 0;
    if (t[0] && t[1] >= '0' && t[1] <= '9' && t[4] == ' ') {
        n[0] = t[0]; n[1] = ' '; n[2] = t[1]; n[3] = t[2]; n[4] = t[3]; n[5] = 0;
        k = 5;
    }
    for (i = 0; t[k] && i < 16u; k++) s[i++] = t[k];
    while (i && s[i - 1u] == ' ') i--;
    s[i] = 0;
}
static UI_LATE void hs_line(int32_t x, int32_t y, int32_t w, uint32_t v, uint16_t bg, uint16_t c)
{
    cv_rect(x, y, w, 4, bg);
    cv_rect(x, y, (int32_t)v * w >> 8, 4, c);
}
#define HS_LX 10                         /* the levels' lines in the middle's space (y 34 .. 161) */
#define HS_LW 212
#define HS_LY(p) (!HS_TWO ? 112 : (p) ? 117 : 55)
static UI_LATE void hs_lev(uint32_t p, int32_t x, int32_t y)     /* part p's level */
{
    const int dk = HS_TWO && p == ed_part;
    hs_line(x, y, HS_LW, hsv.lv[p], dk ? HS_MID : HS_TWO ? HS_LN : HS_BLK, dk ? RGB0(0xB8, 0xB8, 0xC8) : HS_MID);
}
static UI_LATE void hs_blev(int32_t h) { (void)h; hs_lev(hsv.part, 0, 0); }      /* (alone) */
static UI_LATE void hs_bmid(int32_t h)
{
    char n[8], s[24];
    uint32_t p;
    cv_rect(0, 0, 232, h, U_BG);
    if (!HS_TWO) {
        int32_t w, q;                    /* (as the rows of two: all at the left) */
        hs_patch(0, n, s);
        if (n[0]) {
            w = text_w(&FONT_L, n) * 307 >> 8;   /* (1.2 x) */
            hs_big(10 + w / 2, 41, n, HS_MID, 307);
            cv_text(10 + w + 12, 21, &FONT_M, hs_type(0), HS_MID);
        }
        w = text_w(&FONT_L, s);
        q = w * 384 > 214 * 256 ? 214 * 256 / w : 384;   /* (1.5 x, the widest names smaller) */
        hs_big(10 + (w * q >> 9), n[0] ? 95 : 80, s, U_TEXT, q);
        hs_lev(0, HS_LX, HS_LY(0));
        return;
    }
    for (p = 0; p < 2u; p++) {
        const int32_t y = p ? 66 : 4;
        const int dk = p == ed_part;
        const uint16_t d = dk ? HS_DIM : HS_MID;
        char t[14] = "";
        cv_rect(0, y, 232, 59, dk ? HS_ROW : HS_BLK);
        hs_patch(p, n, s);
        cv_text(cv_text(10, y + 5, &FONT_B, n, d) + 9, y + 5, &FONT_B, hs_type(p), dk ? HS_LIT : HS_INK);
        text_cat(t, p ? "PART B" : "PART A");
        if (p && set.mx_mode == SY_M_CHANNELS) {
            text_cat(t, " CH ");
            if (set.mo & MO_BOMNI) text_cat(t, "ALL"); else if (set.mx_chb) put_sint(t + text_len(t), set.mx_chb, 0); else text_cat(t, "OFF");
        }
        hs_right(222, y + 5, &FONT_S, t, d);
        cv_text(10, y + 20, &FONT_L, s, dk ? HS_LIT : HS_INK);
        hs_lev(p, HS_LX, HS_LY(p));
    }
}
static UI_LATE const u_param_t *hs_par(uint32_t k) { return param_of(HS_KB[k]); }
static UI_LATE int hs_tn(void) { return hsv.tk && plat_ms() - hsv.tt < HS_TURN_MS; }       /* a knob turned lately */
static UI_LATE void hs_port(char *s, int *lit)   /* the port at the right: where MIDI came in last, else USB while linked */
{
    const uint32_t u = plat_midi_ago(PORT_USB, 0), t = plat_midi_ago(PORT_TRS, 0);
    const int uh = plat_usb_host_state();
    s[0] = 0;
    *lit = 0;
    if (t < 1500u && t < u) { text_cat(s, "TRS"); *lit = t < 150u; }
    else if (u < 1500u || (uh != USBH_OFF ? uh == USBH_CONNECTED : plat_usb_configured() || plat_midi_out_room(TO_USB) != 0u)) {
        text_cat(s, "USB");
        *lit = u < 150u;
    }
}
static UI_LATE void hs_info(char *a, char *v)    /* the second bar's message (a empty: none) */
{
    const uint32_t now = plat_ms();
    a[0] = v[0] = 0;
    if (now < ui.msg_until && ui.msg[0][0]) { text_cat(a, ui.msg[0]); text_cat(v, ui.msg[1]); }
    else if (pk_lcd(a, v)) { }
    else if (hs_tn()) text_cat(a, HS_KN[hsv.tsh][hsv.tk - 1u]);
    else if (lcd_mode(now) == 1u
             && !(tw_n(now) ? (tw_on(0u, now) && p_byte(tw[0].p) == TP_BYTE) || (tw_on(1u, now) && p_byte(tw[1].p) == TP_BYTE)
                            : p_byte(ui.lastp) == TP_BYTE)) {    /* (the tempo: the top bar has it) */
        /* (ALGO's parameter, a controller's: CC SHOW; two held: the first) */
        const uint32_t i = tw_on(0u, now) ? 0u : 1u;
        if (tw_n(now) == 2u) {           /* (two held: both, short) */
            tw_name(&tw[0], a); text_cat(a, " "); put_sint(a + text_len(a), (int32_t)tw_val(&tw[0]), 0);
            tw_name(&tw[1], v); text_cat(v, " "); put_sint(v + text_len(v), (int32_t)tw_val(&tw[1]), 0);
        } else if (tw_n(now) && (tw[i].kind & TW_CC)) cs_text(&tw[i], a, v);
        else { p_name(ui.lastp, a); strip_text(ui.lastp, shadow[p_byte(ui.lastp)], v); }
    }
}
static UI_LATE void hs_binf(int32_t h)
{
    char a[24], v[24];
    cv_rect(0, 0, 232, h, HS_BAR);
    hs_info(a, v);
    if (a[0]) {
        cv_text(8, 6, &FONT_B, a, HS_LIT);
        if (v[0]) hs_right(224, 6, &FONT_B, v, HS_LIT);
        return;
    }
    {
        char s[14] = "";
        int lit;
        int32_t x = cv_text(8, 6, &FONT_B, "VOICE ", HS_DIM);
        put_sint(s, hsv.vo, 0);
        text_cat(s, "/");
        put_sint(s + text_len(s), GOV_MAX, 0);
        cv_text(x, 6, &FONT_B, s, HS_LIT);
        x = 104;
        if (set.oct) { s[0] = 0; text_cat(s, "OCT "); put_sint(s + 4, set.oct, 1); x = cv_text(x, 6, &FONT_B, s, HS_LIT) + 9; }
        if (set.tr) { s[0] = 0; text_cat(s, "TR "); put_sint(s + 3, set.tr, 1); cv_text(x, 6, &FONT_B, s, HS_LIT); }
        hs_port(s, &lit);
        if (s[0]) {
            const int32_t w = text_w(&FONT_B, s);
            if (lit) cv_rect(224 - w - 4, 4, w + 8, h - 8, HS_LIT);
            hs_right(224, 6, &FONT_B, s, lit ? HS_INK : HS_DIM);
        }
    }
}
static UI_LATE void hs_kval(uint32_t k, uint32_t sh, char *l, char *v)   /* knob k's word and value */
{
    l[0] = v[0] = 0;
    if (sh) {
        text_cat(l, k == 0u ? "TRANS" : k == 1u ? "VOL A" : k == 2u ? "VOL B" : "MODE");
        if (k == 0u) put_sint(v, set.tr, 1);
        else if (k == 3u) text_cat(v, hs_mode(1));
        else if (k == 2u && !HS_TWO) text_cat(v, "--");
        else put_sint(v, pv_vol[k - 1u], 0);
    } else if (k == 3u) {
        text_cat(l, "PART");
        text_cat(v, ed_part ? "B" : "A");
    } else {
        const u_param_t *p = hs_par(k);
        text_cat(l, k == 0u ? "CUTOFF" : k == 1u ? "RESO" : "ENV AMT");
        if (p) strip_text(p, shadow[p_byte(p)], v);
    }
}
static UI_LATE void hs_bknb(int32_t h)   /* one knob's block, hsv.part */
{
    const uint32_t k = hsv.part, sh = HS_SH;
    const int tn = hs_tn() && hsv.tk == k + 1u && hsv.tsh == sh, dk = k == 3u && !tn;
    char l[12], v[24];
    const felucca_font_t *f;
    hs_kval(k, sh, l, v);
    cv_rect(0, 0, 54, h, tn ? HS_LIT : dk ? HS_ROW : sh ? HS_SHB : HS_BLK);
    hs_mid(27, 3, text_w(&FONT_S, l) <= 50 ? &FONT_S : &FONT_XS, l, dk ? HS_DIM : sh && !tn ? HS_ROW : HS_MID);
    f = text_w(&FONT_M, v) <= 50 ? &FONT_M : text_w(&FONT_B, v) <= 52 ? &FONT_B : &FONT_XS;
    hs_mid(27, f == &FONT_M ? 17 : 22, f, v, dk ? HS_LIT : v[0] == '-' && v[1] == '-' ? HS_MID : HS_INK);
}
static UI_LATE void hs_beat(uint32_t now)        /* the emblem's step: 8 on the beat, down to 0 before the next */
{
    uint32_t e = 0;
    float dt = (float)(now - hsv.bt);
    hsv.bt = now;
    if (set.ck_fl & CK_FL_NOBEAT) { hsv.em = 0; return; }
    if (ck.on && (int32_t)ck.mt >= 0) hsv.ph = (float)(ck.mt & 127u) * (1.f / 128.f);     /* (the sequencers' clock) */
    else {
        hsv.ph += dt * (S.bpm_now > 1.f ? S.bpm_now : 120.f) * (1.f / 60000.f);
        if (hsv.ph >= 1.f) { hsv.ph -= 1.f; if (hsv.ph >= 1.f) hsv.ph = 0.f; }
    }
    e = (uint32_t)((1.f - hsv.ph) * 8.99f);
    hsv.em = (uint8_t)(e > 8u ? 8u : e);
}
static UI_LATE uint32_t hs_db(float v)   /* a level, 1 the clip point, as the line's length (40 dB) */
{
    float d;
    if (v < 0.01f) return 0;
    d = 256.f + 256.f / 40.f * 6.0206f * fm_log2f(v);
    return d >= 255.f ? 255u : d <= 0.f ? 0u : (uint32_t)d;
}
static UI_LATE void hs_look(uint32_t now)        /* the levels, the load, the voices, by their clocks */
{
    uint32_t k;
    if (now - hsv.mt >= gui_gap(60u)) {
        const float t = (float)(out_pk & 0x1FFFFu) * (1.f / 65536.f), a = sy_mx_lv[0], b = sy_mx_lv[1], m = a > b ? a : b;
        out_pk = 0;
        sy_mx_lv[0] = sy_mx_lv[1] = 0.f;
        hsv.mt = now;
        for (k = 0; k < 2u; k++) {       /* (two parts: the output's level, shared out as the parts' own stand) */
            const uint32_t v = hs_db(!HS_TWO ? (k ? 0.f : t) : m > 0.f ? t * (k ? b : a) / m : 0.f) & ~3u, o = hsv.lv[k];
            hsv.lv[k] = (uint8_t)(v >= o || o - v < 16u ? v : o - 16u);   /* (up at once, down in steps) */
        }
    }
    if (now - hsv.ct >= gui_gap(500u)) {
        hsv.cpu = (uint8_t)cpu_calm(hsv.cpu, &hsv.ct, now);
        hsv.red = hsv.cpu >= (hsv.red ? HS_CPU_OFF : HS_CPU_ON);
    }
    if (now - hsv.vt >= 150u) { hsv.vt = now; hsv.vo = (uint8_t)(set.eng ? 0u : stat_voices); }
}
static UI_LATE uint32_t hs_dif(uint32_t i, uint32_t g)   /* part i shows something else now */
{
    g |= 1u;
    if (g == hsv.sg[i]) return 0;
    hsv.sg[i] = g;
    return 1;
}
static UI_LATE void hs_draw(uint32_t now, int all)       /* draw(): HOME, all of it or the parts changed */
{
    char a[24], v[24];
    uint32_t k, top, sh = HS_SH, tn;
    int lit;
    if (all) {
        for (k = 0; k < 12u; k++) hsv.sg[k] = 0;
        lcd_fill(4, 189, 232, 4, U_BG);
        lcd_fill(4, 235, 232, 2, U_BG);
        for (k = 0; k < 5u; k++) lcd_fill(k ? 1 + (int32_t)k * 58 : 4, 193, k ? 4 : 1, 42, U_BG);   /* (between the blocks) */
    }
    if (hsv.tk && now - hsv.tt >= HS_TURN_MS) hsv.tk = 0;
    hs_beat(now);
    hs_look(now);
    top = hs_dif(0, fnv(hs_mode(0), 3u) ^ tp_show() << 8);
    if (top) bands(4, 4, 232, 30, hs_btop);
    if (hs_dif(1, hsv.em << 1) && !top) bands(4 + hs_ex(), 9, HS_EW, HS_EH, hs_bemb);
    if (hs_dif(2, (uint32_t)(hsv.cpu * 28u / 100u) << 2 | (uint32_t)hsv.red << 1) && !top) bands(203, 13, 28, 12, hs_bcpu);
    {
        uint32_t g = set.mx_mode | (uint32_t)ed_part << 2 | (uint32_t)set.patch << 4 | (uint32_t)patch_o << 16;
        g ^= fnv(shadow + 240, 13u) ^ fnv(shadow_o + 240, 13u) * 3u ^ (uint32_t)(sx_edit | sx_o << 2) << 26
             ^ (uint32_t)(set.mx_chb | (set.mo & MO_BOMNI ? 32u : 0u)) << 20;
        if (hs_dif(3, g)) {
            bands(4, 34, 232, 128, hs_bmid);
            hsv.sg[4] = (uint32_t)hsv.lv[0] << 1 | 1u;
            hsv.sg[5] = (uint32_t)hsv.lv[1] << 1 | 1u;
        }
    }
    for (k = 0; k < (HS_TWO ? 2u : 1u); k++)
        if (hs_dif(4u + k, (uint32_t)hsv.lv[k] << 1)) {
            hsv.part = (uint8_t)k;
            bands(4 + HS_LX, 34 + HS_LY(k), HS_LW, 4, hs_blev);
        }
    hs_info(a, v);
#ifdef APP_HOST_CMD
    hm.bpm = (uint8_t)tp_show();
    if (a[0]) { snprintf(host_sa, sizeof host_sa, "%s", a); snprintf(host_sv, sizeof host_sv, "%s", v); }
#endif
    if (a[0]) k = fnv(a, text_len(a)) ^ fnv(v, text_len(v)) * 5u;
    else {
        char s[14];
        hs_port(s, &lit);
{
            const uint8_t z[6] = {hsv.vo, (uint8_t)GOV_MAX, (uint8_t)set.oct, (uint8_t)set.tr, (uint8_t)s[0], (uint8_t)lit};
            k = fnv(z, 6u);
        }
    }
    if (hs_dif(6, k)) bands(4, 162, 232, 27, hs_binf);
    tn = hs_tn() && hsv.tsh == sh ? hsv.tk : 0u;
    for (k = 0; k < 4u; k++) {
        hs_kval(k, sh, a, v);
        if (hs_dif(7u + k, fnv(a, text_len(a)) ^ fnv(v, text_len(v)) * 3u ^ sh << 30 ^ (uint32_t)(tn == k + 1u) << 29)) {
            hsv.part = (uint8_t)k;
            bands(5 + (int32_t)k * 58, 193, 54, 42, hs_bknb);
        }
    }
}
static void lfo_leds(uint32_t now);
static UI_LATE int hs_frame(uint32_t now)        /* draw(), first: 1 HOME drawn, nothing else to do */
{
    const int h = hs_on();
    int all = ui.d_rows || !home_sig[0];
    if (h != hsv.was) {                   /* (come, gone: the strip's place changes hands) */
        hsv.was = (uint8_t)h;
        ui.d_lcd = ui.d_rows = all = 1;
        lcd_la[0] = 0;
        if (!h) lcd_fill(4, 62, 232, 4, U_BG);
    }
    if (!h) return 0;
    if (ui.plist_until || ui.vl_until) { ui.plist_until = ui.vl_until = 0; all = 1; }    /* (their time over) */
    ui.d_lcd = ui.d_tabs = ui.d_rows = ui.d_col = ui.d_cm = 0;
    lit.it = lit.dim = -1;
    led[0].lfo = led[1].lfo = -1;
    home_sig[0] = home_sig[1] = 1u;
    hs_draw(now, all);
    lfo_leds(now);
    return 1;
}
static UI_LATE void hs_knob(uint32_t k, int32_t e)       /* input(): K1 .. K4 (0 .. 3) on HOME */
{
    const uint32_t sh = HS_SH;
    hsv.tk = (uint8_t)(k + 1u);
    hsv.tsh = (uint8_t)sh;
    hsv.tt = plat_ms();
    ui.msg_until = 0;
    if (sh) {
        const uint32_t g = k == 0u ? G_TR : k == 1u ? G_MVOA : k == 2u ? G_MVOB : G_MMODE;
        int32_t i;
        ui.shift_used = 1;
        if (k == 2u && !HS_TWO) { hsv.tk = 0; app_say("SHIFT + K4", "2 PARTS"); return; }
        i = clamp((int32_t)gv_get(g) + (k == 1u || k == 2u ? knob_steps(k, e) : e), 0, (int32_t)gv_n(g) - 1);
        if ((uint32_t)i != gv_get(g)) gv_set(g, (uint32_t)i);
        ui.msg_until = 0;                /* (part_edit's: the screen says it) */
        return;
    }
    if (k == 3u) {
        hsv.tk = 0;
        if (!HS_TWO) { app_say("SHIFT + K4", "2 PARTS"); return; }
        if ((e > 0) != ed_part) { part_edit(e > 0); ui.msg_until = 0; }
        return;
    }
    if (hs_par(k)) param_turn(hs_par(k), k, e, -1);
    ui.edit_t = 0;                       /* (no strip, no value list: shown here) */
    ui.vl_until = 0;
}
