/* SPDX-License-Identifier: GPL-3.0-only */
/* web.c: the app's own exports for the browser emulator's page (fm1-base web/emu/emu_web.c includes it under APP_WEB;
 * build_s3.sh defines that). SysEx frames from the page to app_sysex, as the platform hands them over on the FM-1:
 * single dumps (into the edit buffer, or into a user bank while the bank upload is armed), their extension frames and
 * the bank upload's handshake. The page writes a frame's bytes between F0 and F7 to web_app_sx_buf and calls
 * web_app_sx(n): 1 taken, 0 not the app's. Called between the worklet's render quanta, where the main loop runs. */
static uint8_t web_sx[1024];
__attribute__((used, visibility("default"))) uint8_t *web_app_sx_buf(void) { return web_sx; }
__attribute__((used, visibility("default"))) int web_app_sx(uint32_t n)
{
    return n && n <= sizeof web_sx ? app_sysex(web_sx, n) : 0;
}

#ifdef SY_TI_WT
/* a wavetable from the page (the S3 variant, synth.h SY_TI_WT): its frames as float samples, written to
 * web_wt_buf (at most WEB_WT_FRAMES x 2048 samples), then web_wt_put(table, frames, a frame's samples): 0 kept, -1 not */
#define WEB_WT_FRAMES 160
static float web_wt[WEB_WT_FRAMES * 2048];
__attribute__((used, visibility("default"))) float *web_wt_buf(void) { return web_wt; }
__attribute__((used, visibility("default"))) int web_wt_put(int table, int nframes, int flen)
{
    return nframes > 0 && flen > 0 && nframes * flen <= WEB_WT_FRAMES * 2048 ? sy_ti_wt_load(table, web_wt, nframes, flen) : -1;
}
__attribute__((used, visibility("default"))) void web_wt_clear(void) { sy_ti_wt_clear(); }
#endif

#ifdef HYB_MULTI
/* (InfeKTIr 1.0.17) the Live page's demo track: GLO > MULTI's MODE (SY_M_*: 0 SINGLE, 3 CHANNELS: part B on MIDI channel 2) and
 * the part edited (0 A, 1 B: the one a single goes to), as the panel sets them; not saved */
__attribute__((used, visibility("default"))) void web_multi(int mode)
{
    set.mx_mode = (uint8_t)(mode >= 0 && mode < SY_M_N ? mode : 0);
    if (set.mx_mode == SY_M_SINGLE) part_edit(0);
    mx_apply();
}
__attribute__((used, visibility("default"))) void web_part(int p) { part_edit(p ? 1u : 0u); }
#endif
