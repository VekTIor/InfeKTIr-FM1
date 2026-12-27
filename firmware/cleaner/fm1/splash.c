/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 J0KERPACK */
/* splash.c (included by app.c after waves.c): the boot image, 0.99; since 1.19.63 the built-in logo only.
 *
 * At power-on fm1-base calls app_splash (APP_SPLASH) before app_init: the built-in logo (BI_LOGO, splash_logo.h: the
 * project's logo as the web page carries it, made by cleaner/tools/splash/mk_splash.py, const in the flash) with the
 * version under it. Until 1.19.62 an image uploaded over SysEx (commands 20-22) and stored at 0xF7000..0xFBFFF
 * (PLAT_XDATA1's last five sectors) won over the logo; 1.19.63 (the owner's decision) took the upload out: the
 * commands 20-22 are unknown commands now (waves.c answers them as any other: UWS_CMD), nothing reads the area, and
 * the boot never erases or writes it (a unit that still holds an old image shows the logo; the sectors stay unused).
 * GLO > ABOUT's "SPLASH OK / NONE / BAD" went with it.
 *
 * The stream (mk_splash.py): "IKSP", version 1, k (the bits of a colour's index), ncol, 0, w and h (240, 240: u16),
 * len (u32: the runs' bytes), the palette (ncol RGB565 values, high byte first: the panel's order, as the canvas holds
 * them), the runs in raster order (a byte r << k | index; r = rmax = 255 >> k: the run rmax + 1 + the next byte, else
 * r + 1), then the CRC-32 (zlib) of all before it (checked by mk_splash.py when it makes the header; the firmware
 * draws its own const copy unchecked). Decoded a band of BI_ROWS rows at a time into the canvas (no RAM of its own).
 *
 * (1.19.63, the owner's decision) The hold: the logo stays at least BI_HOLD_MS after it is up. app_splash notes the
 * time (bi_t0); the rest of the boot runs (the inputs, the second core, app_init, the audio, USB, Bluetooth's start);
 * app_ui_init, before it draws the first screen at power-on, waits only for what is left of BI_HOLD_MS (bi_hold). A
 * button pressed during that wait ends it at once (one held since before the wait does not: REC, OCT- + OCT+ at
 * power-on are the platform's, taken before app_ui_init as before). Safe mode and the update mode (REC held, USB)
 * never reach app_ui_init's wait; the crash notice has passed BI_HOLD_MS by then (the notice alone is 2.5 s) */
#define BI_ROWS 15u                       /* rows a band (the canvas holds 15 rows of 240) */
#define BI_PX (240u * BI_ROWS)
_Static_assert(CV_MAX >= BI_PX && 240u % BI_ROWS == 0u, "the canvas holds a band");
#ifndef BI_HOLD_MS
#define BI_HOLD_MS 1500u                  /* (1.19.63, the owner's decision) the logo's least time on the screen */
#endif
#ifndef BI_FEED
#ifdef PLAT_HOST
#define BI_FEED() ((void)0)
#else
#define BI_FEED() fm1_wdt_feed()          /* (the watchdog, armed at 8 s by fm1_cstart; fm1-base's, the unity's) */
#endif
#endif
static uint32_t bi_t0 = ~0u;              /* (1.19.63) when the logo was up (plat_ticks24); ~0: not drawn, no hold owed.
                                           * The 4 bytes of 1.19.62's bi_st (the stored image's check), in .data */

/* (1.19.62) the built-in logo: the IKSP stream compiled in (splash_logo.h, BI_LOGO; mk_splash.py --page
 * cleaner/tools/web/infekt-fm1.html; 1.19.70, the owner's artwork with "j0kerpack's" above the left word: mk_splash.py
 * cleaner/tools/splash/boot_logo.png, the command in splash_logo.h); the version under it (BI_VER_Y, FONT_B) */
#ifdef UI_TI_LOOK
#include "splash_logo_infektir.h"       /* (InfeKTIr-FM1: its own picture, tools/splash/boot_logo_infektir2.png) */
#else
#include "splash_logo.h"
#endif
_Static_assert(sizeof BI_LOGO > 20u + 2u * BI_LOGO_NCOL && BI_LOGO_K <= 6u && BI_LOGO_NCOL <= 64u, "BI_LOGO: an IKSP stream");
#define BI_VER_Y 178                      /* the version's top row (the logo: rows 56 .. 154) */
#ifdef UI_TI_LOOK
#define BI_VER_RGB RGB(150, 152, 158)     /* (the picture's grey, lighter) */
#else
#define BI_VER_RGB RGB(150, 150, 156)     /* (the logo's chrome, darker) */
#endif

#ifdef INFEKTIR
/* InfeKTIr 1.0.26 (the owner's request): the power-on show's run of lights (app.c lb_*, ~1 s) under the logo, with a bar
 * that fills in its time, not over the first menu; then the menu, as the keys' lights come up. The bar: the update
 * screen's (fm1-base ldr_screen.c), smaller. It shows the show's time: the boot's own work is done before it starts */
#define BI_565(r, g, b) ((uint16_t)((uint32_t)(r) >> 3 << 11 | (uint32_t)(g) >> 2 << 5 | (uint32_t)(b) >> 3))   /* (as it is:
                                          * RGB is the menus' theme) */
#define BI_BAR_W 160
#define BI_BAR_H 10
#define BI_BAR_Y 206
static UI_LATE void bi_bar(uint32_t px)  /* its inside filled px of BI_BAR_W - 4 */
{
    int32_t i;
    cv_begin(BI_BAR_W, BI_BAR_H, BI_565(88, 88, 88));
    cv_rect(1, 1, BI_BAR_W - 2, BI_BAR_H - 2, BI_565(40, 40, 40));
    for (i = 0; i < BI_BAR_H - 4; i++) {
        const uint32_t d = (uint32_t)i * 48u / (BI_BAR_H - 5);
        cv_rect(2, 2 + i, (int32_t)px, 1, BI_565(232 - d, 232 - d, 248 - d));
    }
    cv_blit((240 - BI_BAR_W) / 2, BI_BAR_Y);
}
#endif

UI_LATE int app_splash(void)              /* fm1-base at power-on: the built-in logo and the version (1: drawn) */
{
    uint32_t h[4 + BI_LOGO_NCOL / 2u + 1u];   /* (the header and the palette, word-aligned: the palette as u16) */
    const uint16_t *pal = (const uint16_t *)(const void *)(h + 4);
    const uint8_t *r = BI_LOGO + 16u + 2u * BI_LOGO_NCOL;   /* (the runs) */
    const uint32_t k = BI_LOGO_K;
    uint32_t i, y, run = 0, col = 0;
    for (i = 0; i < 16u + 2u * BI_LOGO_NCOL; i++) ((uint8_t *)h)[i] = BI_LOGO[i];
    for (y = 0; y < 240u; y += BI_ROWS) {
        cv_begin(240, BI_ROWS, 0);        /* (its last band out first) */
        for (i = 0; i < BI_PX; i++) {
            if (!run) {
                const uint32_t v = *r++;
                run = (v >> k) + 1u;
                if (run == (255u >> k) + 1u) run += *r++;
                col = pal[v & ((1u << k) - 1u)];
            }
            run--;
            cv_px[i] = (uint16_t)col;
        }
        if (y + BI_ROWS > (uint32_t)BI_VER_Y && y < (uint32_t)BI_VER_Y + FONT_B.h) {
            cv_text((240 - text_w(&FONT_B, HYB_VERSION)) / 2, BI_VER_Y - (int32_t)y, &FONT_B, HYB_VERSION,
                    BI_VER_RGB);                 /* (the version, in the bands it crosses: the band's rows clip it) */
        }
        cv_blit(0, y);
    }
#ifdef INFEKTIR
    bi_bar(0);
#endif
    bi_t0 = plat_ticks24();               /* (1.19.63) the logo is up: the hold counts from here (bi_hold) */
    return *(volatile const uint8_t *)&BI_LOGO[0] != 0u;   /* 1 (the stream's first byte, 'I'). Read so that the compiler
                                          * cannot know the answer: a constant 1 let it drop the platform's name
                                          * fallback and then fold fm1_main into fm1_cstart, ahead of the boot's own
                                          * clearing of .bss and .hiram (1.19.62); kept out, the start and the main loop
                                          * stay separate as in 1.19.61 */
}

/* (1.19.63) the hold's question, once a pass: wait on? now: plat_ticks24(); b: the buttons down (plat_buttons); held:
 * those down when the wait began, less each one let go since (pressed again, it ends the wait) */
static UI_LATE int bi_hold_on(uint32_t now, uint32_t b, uint32_t *held)
{
    if (b & ~*held) return 0;             /* a button pressed: at once */
    *held &= b;
    return now - bi_t0 < BI_HOLD_MS * 1000u * PLAT_TICKS_PER_US;
}

/* (1.19.63) app_ui_init at power-on, before the first screen: what is left of BI_HOLD_MS since the logo went up, the
 * watchdog fed. None if the logo was not drawn (bi_t0 ~0), or the platform's clock (plat_ms: from the key scan's
 * start, after the logo) already passed BI_HOLD_MS: a long way here (the panel's setup, user-paced) has held it long
 * enough, and the 24 MHz count's difference stays trusted (it wraps at 179 s). The crash notice (2.5 s, before the key
 * scan starts) passes BI_HOLD_MS on the count itself: the first look ends the wait */
static UI_LATE void bi_hold(void)
{
    uint32_t held;
    if (bi_t0 == ~0u || plat_ms() >= BI_HOLD_MS) return;
    held = plat_buttons();
#ifdef INFEKTIR
    if (lb_st == 1u) {                   /* (the show: the run ends with the hold, which waits for it) */
        const uint32_t us = 1000u * PLAT_TICKS_PER_US;
        uint32_t at = (plat_ticks24() - bi_t0) / us, t, px, last = 0;
        at = at + LB_CHASE_MS > BI_HOLD_MS ? at : BI_HOLD_MS - LB_CHASE_MS;   /* the run's start, ms from the logo */
        for (;;) {
            const uint32_t b = plat_buttons();
            t = (plat_ticks24() - bi_t0) / us;
            if (b & ~held) { lb_st = 0; return; }   /* a button pressed: the menu at once, no show */
            held &= b;
            if (t >= at) {
                t -= at;
                if (t >= LB_CHASE_MS) break;
                if (lb_st == 1u) { lb_st = 3u; lb_t0 = plat_ms(); }
                lt_frame(lb_t0 + t, 0, 0, 0, 0, 0, 0, 0);
                lb_st = 3u;
                px = (t + 20u) * (BI_BAR_W - 4u) / LB_CHASE_MS;
                if (px > BI_BAR_W - 4u) px = BI_BAR_W - 4u;
                if (px != last) { bi_bar(px); last = px; }
            }
            BI_FEED();
        }
        return;
    }
#endif
    while (bi_hold_on(plat_ticks24(), plat_buttons(), &held))
        BI_FEED();
}
