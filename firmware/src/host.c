/* SPDX-License-Identifier: GPL-3.0-only */
/* GR!MM changes (file names): Copyright (C) 2026 GR!MM */
/* A fake FM-1 on a computer: the app (firmware/src/grimm.c) runs unchanged on it. platform.c includes
 * this file instead of the hardware when DINGHY_HOST is set. A script presses keys over time; out come
 * the screen (PPM, at the times SHOT asks) and the sound (WAV, as the FM-1 sends it over USB). fm1_ticks() is this
 * computer's clock: the longest app_audio() goes out at the end, as a share of its 5.8 ms (the FM-1's is its own).
 *
 *   mkdir -p build/host
 *   cc -O2 -Wall -DDINGHY_HOST -Ifirmware/src -Ifirmware/gen -o build/host/grimm firmware/src/grimm.c
 *   build/host/grimm build/host/grimm        (-> build/host/grimm.wav, build/host/grimm-<ms>.ppm)
 *   build/host/grimm OUT script.txt [FPS]    (your own script; with FPS: OUT-NNNNN.ppm, a frame every 1/FPS s:
 *                                             a film of your firmware, e.g. ffmpeg -r 30 -i OUT-%05d.ppm ...)
 *
 * Change SCRIPT below to try your own app. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef APP_NAME
#define APP_NAME "DINGHY"
#endif
#ifndef APP_VER
#define APP_VER "0.0"
#endif
#define FS 44100u
#define HALF_FRAMES 256u

static volatile uint32_t fm1_ms;
static struct { uint32_t notes, buttons; } fm1_in;
static uint32_t host_edges, host_rel, host_tap;   /* buttons pressed, let go since the last call; tapped (up next ms) */
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t b = host_edges;
    *released = host_rel;
    host_edges = host_rel = 0;
    return b;
}
static uint32_t fm1_input_note_edges(void) { return 0; }   /* (the script sets fm1_in.notes) */
static int32_t host_enc[7];
static int32_t fm1_enc_take(uint32_t e) { int32_t n = host_enc[e % 7u]; host_enc[e % 7u] = 0; return n; }
#define FM1_TICKS_PER_US 24u
static uint32_t fm1_ticks(void)                 /* 24 MHz, as the FM-1's TIMER4: here the computer's clock */
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 24000000u + (uint32_t)ts.tv_nsec / 1000u * 24u;
}
static uint32_t host_led_btn_lit, host_led_btn_bl, host_bl_t0, host_sel_was = 9u;   /* (V3.0, tests/chord_led_test.py: the buttons' LEDs lit; the
                                                 * blink asked for, bit = BTN_ id, and when its phase began) */
static uint32_t host_blink_keys, host_key_chg;   /* (V3.0 item 6, tests/keylights_test.py: the keys that blink asked for; the writes that changed a key's light or
                                                 * its blink: with nothing pressed they stay still, a flicker would count) */
static uint32_t host_led_keys;                  /* (V3.0, tests/click_test.py: the keys' LEDs lit, bit k = key k, as the browser build's web_led_key) */
static void host_sel_log(void)                  /* SEL as the panel shows it: lit, or blinking and in its lit half (hal/fm1_input.h: the tick keeps the
                                                 * phase, FM1_BLINK_MS = 800 here too): each change, "led SEL 0 / 1" */
{
    uint32_t s = (host_led_btn_lit >> 3 & 1u) || ((host_led_btn_bl >> 3 & 1u) && ((fm1_ms - host_bl_t0) / 800u & 1u) == 0u);
    if (s != host_sel_was && getenv("GRIMM_LED_LOG")) printf("%6u ms  led SEL %u\n", fm1_ms, s);
    host_sel_was = s;
}
static void fm1_led_key(uint32_t id, int on)
{
    uint32_t was = host_led_keys, wl = host_led_btn_lit;
    if (id < 14u) {
        host_led_btn_lit = on ? host_led_btn_lit | 1u << id : host_led_btn_lit & ~(1u << id);
        if (id == 3u && (wl ^ host_led_btn_lit) & 8u && getenv("GRIMM_LED_LOG"))   /* (tests/chord_led_test.py: SEL's lit layer, every write that
                                                 * changes it: the scan interrupt reads it at any time) */
            printf("%6u ms  led SELLIT %u\n", fm1_ms, host_led_btn_lit >> 3 & 1u);
        if (id == 3u) host_sel_log();
        if (id == 2u && (wl ^ host_led_btn_lit) & 4u && getenv("GRIMM_LED_LOG"))   /* (V3.0, tests/fxlock_test.py: FX's lit layer, each change) */
            printf("%6u ms  led FXLIT %u\n", fm1_ms, host_led_btn_lit >> 2 & 1u);
        return;
    }
    if (id >= 14u) host_led_keys = on ? host_led_keys | 1u << (id - 14u) : host_led_keys & ~(1u << (id - 14u));
    host_key_chg += id >= 14u && host_led_keys != was;
    if (id == 15u && (was ^ host_led_keys) & 2u && getenv("GRIMM_LED_LOG"))   /* (tests/click_test.py: F#3's light, each change) */
        printf("%6u ms  led F#3 %u\n", fm1_ms, host_led_keys >> 1 & 1u);
}
static void fm1_led_blink_key(uint32_t id, int on)   /* (hal/fm1_input.h: the blink of a LED, kept by the tick; here by the clock) */
{
    uint32_t wb = host_led_btn_bl, wk = host_blink_keys;
    if (id >= 14u) {                            /* (V3.0 item 6: a key's blink asked for) */
        if (id >= 14u + 27u) return;
        if (on && !(host_led_btn_bl | host_blink_keys)) host_bl_t0 = fm1_ms;
        host_blink_keys = on ? host_blink_keys | 1u << (id - 14u) : host_blink_keys & ~(1u << (id - 14u));
        host_key_chg += host_blink_keys != wk;
        return;
    }
    if (on && !(host_led_btn_bl | host_blink_keys)) host_bl_t0 = fm1_ms;   /* (the first to blink: it starts lit) */
    host_led_btn_bl = on ? host_led_btn_bl | 1u << id : host_led_btn_bl & ~(1u << id);
    if (id == 2u && (wb ^ host_led_btn_bl) & 4u && getenv("GRIMM_LED_LOG"))   /* (V3.0, tests/fxlock_test.py: FX's blink asked for, each change) */
        printf("%6u ms  led FXBL %u\n", fm1_ms, host_led_btn_bl >> 2 & 1u);
    if (id == 3u && (wb ^ host_led_btn_bl) & 8u && getenv("GRIMM_LED_LOG"))   /* (tests/chord_led_test.py: SEL's blink asked for, each change) */
        printf("%6u ms  led SELBL %u\n", fm1_ms, host_led_btn_bl >> 3 & 1u);
    if (id == 3u) host_sel_log();
}
static void fm1_led_glow(uint32_t id, int on) { (void)id; (void)on; }

/* the screen: 240 x 240 RGB565, as the ST7789 gets it (gfx.c sends the bytes swapped) */
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static uint32_t host_dark;                      /* (SCREEN OFF: the backlight off) */
static uint32_t host_lcd_px;                    /* (V3.0, tests/levels_test.py: the pixels sent to the screen so far) */
static void lcd_light(int on) { host_dark = !on; }
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    host_lcd_px += w * h;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    host_lcd_px += w * h;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
}
#define CV_MAX (240u * 64u)
#include "gfx.c"

static uint8_t host_store[256 + 4];             /* (valid, its size; then the bytes: as the FM-1's sector, a load of
                                                 * another size fails) */
static int settings_load(void *p, uint32_t n)
{
    if (host_store[0] != 1 || n > 256u || n != (host_store[1] | (uint32_t)host_store[2] << 8)) return -1;
    memcpy(p, host_store + 4, n);
    return 0;
}
/* (V3.0) the generative slots (flash_store.c's gsl_*): in RAM here, kept between two runs in a file: GRIMM_GEN_OUT written at every save, GRIMM_GEN_IN read at power-on (tests/gensave_test.py) */
#define GSL_LEN 20u
static uint8_t gsl_rec[GSL_LEN];
static void gsl_load(void)
{
    FILE *f = getenv("GRIMM_GEN_IN") ? fopen(getenv("GRIMM_GEN_IN"), "rb") : 0;
    if (!f) return;
    if (fread(gsl_rec, 1, GSL_LEN, f) != GSL_LEN || gsl_rec[0] > 15u) memset(gsl_rec, 0, GSL_LEN);
    fclose(f);
}
static int gsl_save(void)
{
    FILE *f = getenv("GRIMM_GEN_OUT") ? fopen(getenv("GRIMM_GEN_OUT"), "wb") : 0;
    if (f) fwrite(gsl_rec, 1, GSL_LEN, f), fclose(f);
    printf("%6u ms  generative slots saved (%u in use)\n", fm1_ms, (unsigned)__builtin_popcount(gsl_rec[0]));
    return 0;
}
static int settings_save(const void *p, uint32_t n)
{
    host_store[0] = 1, host_store[1] = (uint8_t)n, host_store[2] = (uint8_t)(n >> 8);
    memcpy(host_store + 4, p, n);
    printf("%6u ms  settings saved (%u B)\n", fm1_ms, n);
    return 0;
}

#ifdef GRIMM_TRS_TEST
static struct { uint32_t bytes, msgs; } um;     /* (the TRS test build's counter, as midi_uart.c's on the FM-1) */
#endif
static uint8_t mq[64][3];
static uint32_t mq_w, mq_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2];
    mq_r++;
    return 1;
}
#ifdef GRIMM_STRESS
static void stress_midi_out(uint32_t st, uint32_t d1);   /* (firmware/src/stress_check.c: what is on out there) */
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2) { (void)d2; stress_midi_out(st, d1); }
#else
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2) { printf("%6u ms  MIDI out %02X %u %u\n", fm1_ms, st, d1, d2); }
#endif
static uint32_t midi_room(void) { return 64u; }
static uint32_t usb_drops(void) { return 0u; }   /* (rc9: no USB audio here) */
static uint32_t host_rec_from = 1, host_rec_to;   /* (GRIMM_USB_REC=FROM,TO: a computer reads the USB audio from FROM to TO ms) */
static int usb_recording(void) { return fm1_ms >= host_rec_from && fm1_ms < host_rec_to; }
#define HL_N 44u                                /* (rc11: the health values: none here) */
static void hl_read(uint32_t *v) { uint32_t k; for (k = 0; k < HL_N; k++) v[k] = 0; }
static void hl_clear(void) {}
#ifdef GRIMM_STRESS                             /* (the stress test: a battery going round its levels, 4 s a step) */
static int32_t batt_raw(void) { return 500 + (int32_t)((fm1_ms / 4000u * 13u) % 110u); }
static int usb_powered(void) { return (fm1_ms / 60000u) % 3u == 2u; }
#else                                           /* (no battery here: no icon) */
static int32_t batt_raw(void) { return -1; }
static int usb_powered(void) { return 0; }
#endif

/* GR!MM: the sample area (platform.c's, 288 KiB), here RAM, erased as a new FM-1's: at boot the firmware writes its four
 * factory samples in (samples.c), as on the device; no USB, so no SysEx (no uploads) */
#define SAMPLE_AREA_LEN 0x48000u
static uint8_t fake_flash[SAMPLE_AREA_LEN];
static const uint8_t *sample_flash(void) { return fake_flash; }
static uint32_t host_erases, host_erase_fail;   /* (tests/samplefix_test.py: the erases tried; GRIMM_SMP_FAIL: they fail) */
static int sample_flash_erase(uint32_t off)
{
    uint32_t i;
    host_erases++;
    if (host_erase_fail) return -2;
    if ((off & 0xFFFu) || off >= SAMPLE_AREA_LEN) return -8;
    for (i = 0; i < 4096u; i++) fake_flash[off + i] = 0xFF;
    return 0;
}
static int sample_flash_write(uint32_t off, const void *p, uint32_t n)   /* NOR: a write only clears bits */
{
    const uint8_t *s = p;
    uint32_t i;
    if (off >= SAMPLE_AREA_LEN || n > SAMPLE_AREA_LEN - off) return -8;
    for (i = 0; i < n; i++) fake_flash[off + i] &= s[i];
    return 0;
}
#include "fl_blank.h"
/* GR!MM: the save sectors (store.c), here RAM, erased at the start: nothing saved */
#define SAVE_NSECT 6u
static uint8_t fake_save[SAVE_NSECT][4096];
static uint32_t host_pg_prog, host_pg_skip;     /* (V3.0, tests/savequiet_test.py: the save pages programmed, the blank ones skipped) */
static const uint8_t *save_flash(uint32_t i)
{
    static int init;
    if (!init) { memset(fake_save, 0xFF, sizeof fake_save); init = 1; }
    return i < SAVE_NSECT ? fake_save[i] : 0;
}
static int save_flash_erase(uint32_t i)
{
    if (i >= SAVE_NSECT) return -8;
    (void)save_flash(0);
    memset(fake_save[i], 0xFF, 4096u);
    printf("%6u ms  flash sector %u erased (a save)\n", fm1_ms, i);   /* (tests/rc11_test.py: when) */
    return 0;
}
static void compat_exit(void);                  /* (firmware/src/compat.c) */
static void compat_init(void);                  /* (firmware/src/compat.c: GRIMM_SMP_PRE, the sample area before boot) */
static int save_flash_write(uint32_t i, uint32_t off, const void *p, uint32_t n)   /* NOR: a write only clears bits */
{
    const uint8_t *s = p;
    uint32_t k;
    if (i >= SAVE_NSECT || off >= 4096u || n > 4096u - off) return -8;
    (void)save_flash(0);
    for (k = 0; k < n;) {                       /* (V3.0: a page at a time, as flash_store.c: one that is all 0xFF is not programmed) */
        uint32_t c = 256u - ((off + k) & 0xFFu);
        if (c > n - k) c = n - k;
        host_pg_prog += !fl_blank(s + k, c), host_pg_skip += fl_blank(s + k, c);
        k += c;
    }
    for (k = 0; k < n; k++) fake_save[i][off + k] &= s[k];
    return 0;
}
static uint8_t host_sx[640];                    /* a frame put here as from USB (the stress test; V3.0: a script's "sx" line) */
static uint32_t host_sx_n, host_sx_ready;
#ifdef GRIMM_STRESS
static void stress_sysex_out(const uint8_t *p, uint32_t n);
#endif
static int sysex_get(const uint8_t **p, uint32_t *n)
{
    if (!host_sx_ready || !host_sx_n || host_sx[0] != 0x7Du) return 0;
    *p = host_sx, *n = host_sx_n;
    return 1;
}
static void sysex_done(void) { host_sx_ready = 0; }
#ifdef GRIMM_STRESS
static int sysex_send(const uint8_t *p, uint32_t n) { stress_sysex_out(p, n); return 0; }
#else
static int sysex_send(const uint8_t *p, uint32_t n)   /* (V3.0, tests/song_test.py: a reply as a line of hex bytes) */
{
    uint32_t i;
    printf("%6u ms  sysex out", fm1_ms);
    for (i = 0; i < n; i++) printf(" %02X", p[i]);
    printf("\n");
    return 0;
}
#endif

static void app_audio(int32_t *out, uint32_t n);
static int32_t host_master = 4092;              /* (GR!MM V2) the MASTER knob as the app reads it (fm1_master, Q12): all
                                                 * the way up, as the USB audio always was here; GRIMM_MASTER: the knob
                                                 * 0 .. 1023 (squared, as platform.c) */
static int32_t fm1_master(void) { return host_master; }
static FILE *host_raw;                          /* (GR!MM V2) GRIMM_RAW_OUT: the app's 24-bit words as they are (int32, L R),
                                                 * beside the WAV (USB's rounded 16-bit copy) */
static void app_main(void);

/* the script: at t ms, keys down (bit k = key k, 0 = F3), a button edge, a MIDI message, an encoder turned. A script
 * file (the second argument) replaces it, a line each: "T keys MASK" (hex or decimal), "T btn ID" (a tap: let go the
 * next millisecond), "T down ID" / "T up ID" (held, let go), "T midi ST D1 D2" (USB), "T trs ST D1 D2" (the TRS jack),
 * "T enc ID STEPS" (ENC_ id, + = clockwise), "T end"; GR!MM V2: "T clock usb|trs BPMx10 MS" (MIDI clock pulses from
 * T for MS ms, each at its exact time; BPMx10 0: none from T), "T probe" (the clock's and the sequencer's state out:
 * firmware/src/probe.c) */
typedef struct { uint32_t t, keys; int btn; uint8_t st, d1, d2; int enc, steps, kind, src; uint32_t a, b; } host_ev_t;
enum { HK_PLAIN, HK_CLOCK, HK_PROBE, HK_SX, HK_WORK, HK_PAGE, HK_PRIM, HK_THEME, HK_SHOT };    /* (kind; V3.0: HK_SX, "T sx BYTE ..": an editor frame in, as from USB; the bytes after F0, in hex; HK_WORK, "T work FILE": a working
                                                 * project (the editor protocol's object 9) loaded as the autosave loads it) */
static uint8_t host_sxpool[65536];
static uint32_t host_sxpool_n;
static void host_probe(void);                   /* (firmware/src/probe.c) */
static void host_work_in(const uint8_t *p, uint32_t n);   /* (firmware/src/compat.c) */
#define CHORD1 (1u << 7 | 1u << 11 | 1u << 14)                  /* C E G (C4 .. G4 at OCTAVE +0) */
#define CHORD2 (1u << 2 | 1u << 5 | 1u << 9)                   /* G Bb D (G3 .. D4) */
#define DOWN 0x100                                              /* btn: held from now (a btn alone: a tap, 1 ms) */
#define UP 0x200                                                /* .. let go */
static const host_ev_t SCRIPT0[] = {
    /* T1: a VA chord sent to GRAIN; T2: a SAMPLE chord (slot 1: URCHIN, a factory sample) sent to DELAY; TAPE over it all at
     * moderate settings; FREEZE once; then the notes let go (the frozen cloud and the tails go on) */
    {100, 0, BTN_HOME, 0, 0, 0, 0, 0},                          /* HOME: MIXER 1 (T1) */
    {105, 0, -1, 0, 0, 0, ENC_SELECT, 4},                       /* (V2: SELECT: GRAIN's tile) */
    {110, 0, -1, 0, 0, 0, ENC_KNOB1, 100},                      /* GRAIN SEND 0 -> 100 */
    {120, 0, BTN_FX, 0, 0, 0, 0, 0},                            /* FX: TAPE */
    {130, 0, -1, 0, 0, 0, ENC_KNOB1, 40},                       /* WOW 31 % */
    {140, 0, -1, 0, 0, 0, ENC_KNOB2, 50},                       /* SATURATION 39 % */
    {150, 0, -1, 0, 0, 0, ENC_KNOB3, 60},                       /* TONE 47 % */
    {160, 0, -1, 0, 0, 0, ENC_KNOB4, 30},                       /* HISS 24 % */
    {170, 0, BTN_FX, 0, 0, 0, 0, 0},                            /* FX: GRAIN */
    {180, 0, -1, 0, 0, 0, ENC_KNOB3, 30},                       /* SCATTER 30 -> 60 */
    {500, CHORD1, -1, 0, 0, 0, 0, 0},                           /* T1: C4 E4 G4 (VA) */
    {600, 0, -1, 0, 0, 0, 0, 0},
    {700, 0, -1, 0, 0, 0, ENC_ALGORITHM, 1},                    /* ALGORITHM: T2 */
    {710, 0, BTN_EDIT, 0, 0, 0, 0, 0},                          /* EDIT: SOUND (VA) */
    {720, 0, BTN_EDIT, 0, 0, 0, 0, 0},                          /* EDIT: SOURCE */
    {730, 0, -1, 0, 0, 0, ENC_KNOB1, 2},                        /* SOURCE: VA -> SAMPLE */
    {740, 0, BTN_EDIT, 0, 0, 0, 0, 0},                          /* EDIT: SOUND (SAMPLE: SLOT 1, the whole sample) */
    {750, 0, BTN_HOME, 0, 0, 0, 0, 0},                          /* HOME */
    {760, 0, BTN_HOME, 0, 0, 0, 0, 0},                          /* HOME: MIXER 1 (T2) */
    {765, 0, -1, 0, 0, 0, ENC_SELECT, -3},                      /* (V2: SELECT: DELAY's tile) */
    {770, 0, -1, 0, 0, 0, ENC_KNOB1, 80},                       /* DLY SEND 0 -> 80 */
    {800, CHORD2, -1, 0, 0, 0, 0, 0},                           /* T2: G3 Bb3 D4 (SAMPLE) */
    {900, 0, -1, 0, 0, 0, 0, 0},
    {2000, 0, BTN_HOME, 0, 0, 0, 0, 0},                         /* HOME: MIXER 2 */
    {2010, 0, BTN_HOME, 0, 0, 0, 0, 0},                         /* HOME: LEVELS (V3.0) */
    {2020, 0, BTN_HOME, 0, 0, 0, 0, 0},                         /* HOME: HOME */
    {3000, 0, BTN_FX, 0, 0, 0, 0, 0},                           /* FX: TAPE */
    {4000, 0, BTN_FX, 0, 0, 0, 0, 0},                           /* FX: GRAIN */
    {5000, 0, DOWN | BTN_FX, 0, 0, 0, 0, 0},                    /* FX held .. */
    {5010, 1u, -1, 0, 0, 0, 0, 0},                              /* .. + F3: FREEZE */
    {5020, 0, -1, 0, 0, 0, 0, 0},
    {5030, 0, UP | BTN_FX, 0, 0, 0, 0, 0},                      /* (FX let go: no page change) */
    {7000, CHORD2, -1, 0, 0, 0, 0, 0},                          /* let go: T2's notes, */
    {7100, 0, -1, 0, 0, 0, 0, 0},
    {7200, 0, -1, 0, 0, 0, ENC_ALGORITHM, -1},                  /* .. T1's */
    {7300, CHORD1, -1, 0, 0, 0, 0, 0},
    {7400, 0, -1, 0, 0, 0, 0, 0},
};
static uint32_t host_btext;                      /* (brutal.c br_ui_text: the texts of a borrowed EYE picture drawn in BRUTAL's fonts) */
static uint32_t host_ptext;                      /* (ui.c ui_text: the pixfont texts drawn while BRUTAL is on) */
static int host_boot_plain;                    /* (GRIMM_BOOT_PLAIN: EYE's boot screen without the stars and the bats: ui.c) */
static volatile int host_prim;                  /* (a script's "prim": brutal.c's br_pic draws its demo of the polygon and line drawing) */
static volatile int32_t host_theme_set = -1;  /* (a script's "theme N": grimm.c's main loop sets it) */
static volatile int32_t host_page_set = -1;   /* (the page a script line asked for, -1 none: grimm.c's main loop takes it) */
static const host_ev_t *script = SCRIPT0;
static uint32_t script_n = sizeof SCRIPT0 / sizeof SCRIPT0[0], end_ms = 16000, frame_fps;
static const uint32_t SHOT[] = {2500, 3500, 6000, 15500};   /* HOME; TAPE; GRAIN, FREEZE; the notes let go */

static void read_script(const char *path)
{
    static host_ev_t ev[4096];
    char line[256], what[16];
    FILE *f = fopen(path, "r");
    uint32_t n = 0;
    if (!f) { perror(path); exit(1); }
    while (fgets(line, sizeof line, f) && n < 4096u) {
        host_ev_t e = {0, 0, -1, 0, 0, 0, 0, 0};
        unsigned a = 0, b = 0, c = 0;
        if (line[0] == '#' || sscanf(line, "%u %15s", &e.t, what) != 2) continue;
        if (!strcmp(what, "end")) { end_ms = e.t; continue; }
        if (!strcmp(what, "keys")) { sscanf(line, "%*u %*s %i", (int *)&e.keys); }
        else if (!strcmp(what, "btn")) { sscanf(line, "%*u %*s %d", &e.btn); }
        else if (!strcmp(what, "down")) { sscanf(line, "%*u %*s %d", &e.btn); e.btn |= 0x100; }
        else if (!strcmp(what, "up")) { sscanf(line, "%*u %*s %d", &e.btn); e.btn |= 0x200; }
        else if (!strcmp(what, "enc")) { sscanf(line, "%*u %*s %d %d", &e.enc, &e.steps); }
        else if (!strcmp(what, "midi") || !strcmp(what, "trs")) {
            sscanf(line, "%*u %*s %i %u %u", (int *)&a, &b, &c); e.st = (uint8_t)a; e.d1 = (uint8_t)b; e.d2 = (uint8_t)c;
            e.src = what[0] == 't';
        } else if (!strcmp(what, "clock")) {
            char s[8] = "";
            sscanf(line, "%*u %*s %7s %u %u", s, &e.a, &e.b);
            e.kind = HK_CLOCK, e.src = s[0] == 't';
        } else if (!strcmp(what, "probe")) e.kind = HK_PROBE;
        else if (!strcmp(what, "shot")) e.kind = HK_SHOT;   /* (V3.0 themes, tests/brutal_test.py: "T shot": the screen as it is, OUT-T.ppm) */
        else if (!strcmp(what, "theme")) {      /* (V3.0 themes, tests/brutal_test.py: "T theme N": THEME N, as SYSTEM 3's knob or the editor sets it, whichever page is shown) */
            sscanf(line, "%*u %*s %u", &e.a);
            e.kind = HK_THEME;
        }
        else if (!strcmp(what, "glow")) {       /* (V3.0 themes, tests/minimal_test.py: "T glow N": GLOW N, as SYSTEM 3's knob sets it) */
            sscanf(line, "%*u %*s %u", &e.a);
            e.a |= 0x100u;
            e.kind = HK_THEME;
        }
        else if (!strcmp(what, "prim")) e.kind = HK_PRIM;   /* (V3.0 themes, tests/theme_test.py: "T prim": BRUTAL's polygon and line demo in place of its pictures) */
        else if (!strcmp(what, "page")) {       /* (V3.0 themes, tests/theme_test.py: "T page N": the page N shown, as the main loop takes it up) */
            sscanf(line, "%*u %*s %u", &e.a);
            e.kind = HK_PAGE;
        }
        else if (!strcmp(what, "work")) {
            char path[200] = "";
            sscanf(line, "%*u %*s %199s", path);
            e.kind = HK_WORK, e.a = host_sxpool_n, e.b = (uint32_t)strlen(path);
            if (host_sxpool_n + e.b < sizeof host_sxpool) memcpy(host_sxpool + host_sxpool_n, path, e.b), host_sxpool_n += e.b;
        }
        else if (!strcmp(what, "sx")) {
            const char *q = line;
            unsigned v;
            int c = 0;
            for (int sk = 0; sk < 2; sk++) { while (*q == ' ') q++; while (*q && *q != ' ') q++; }   /* (past T and "sx") */
            e.kind = HK_SX, e.a = host_sxpool_n;
            while (sscanf(q, " %x%n", &v, &c) == 1 && host_sxpool_n < sizeof host_sxpool) host_sxpool[host_sxpool_n++] = (uint8_t)v, q += c;
            e.b = host_sxpool_n - e.a;
        }
        else continue;
        ev[n++] = e;
    }
    fclose(f);
    script = ev;
    script_n = n;
}

static const char *host_out = "build/host/grimm";
static int16_t *wav;
static uint32_t wav_n;

static void write_ppm_as(const char *name)
{
    FILE *f;
    uint32_t i;
    if (!(f = fopen(name, "wb"))) { perror(name); exit(1); }
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        fputc((c >> 11) * 255 / 31, f);
        fputc((c >> 5 & 63) * 255 / 63, f);
        fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static uint32_t host_cpu_max, host_cpu_now;     /* app_audio(): the longest, the last 86 blocks' average (ticks) */
static void write_ppm(uint32_t t)
{
    char name[512];
    snprintf(name, sizeof name, "%s-%u.ppm", host_out, t);
    write_ppm_as(name);
    printf("%6u ms  screen -> %s   (app_audio() now %u.%02u us a block, %u.%03u%%, this computer)\n", t, name,
           host_cpu_now / 24u, host_cpu_now * 100u / 24u % 100u, host_cpu_now * 100u / 139320u,
           host_cpu_now * 100000u / 139320u % 1000u);
}

static void write_wav(void)
{
    char name[512];
    FILE *f;
    uint32_t bytes = wav_n * 4u, v[] = {16, 0x00020001u, FS, FS * 4u, 0x00100004u};
    snprintf(name, sizeof name, "%s.wav", host_out);
    if (!(f = fopen(name, "wb"))) { perror(name); exit(1); }
    fwrite("RIFF", 1, 4, f); bytes += 36; fwrite(&bytes, 4, 1, f); bytes -= 36;
    fwrite("WAVEfmt ", 1, 8, f); fwrite(v, 4, 5, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fwrite(wav, 4, wav_n, f);
    fclose(f);
    printf("sound  -> %s (%u frames)\n", name, wav_n);
    printf("cpu    app_audio() at most %u us of 5805 (%u%%, this computer)\n", host_cpu_max / FM1_TICKS_PER_US,
           (host_cpu_max * 100u + 69660u) / 139320u);
}

#ifdef HOST_MATRIX
/* the stress test: the FM-1's matrix (firmware/hal/fm1_matrix.h). The script's keys and buttons are what the hands
 * hold (hm_); the matrix reads them, the encoders' contacts resting closed (KNOB1 A, KNOB3 A, ALGORITHM B: they join
 * rows 0 and 1 to columns 3, 6 and 8) and every ghost they make; the input layer's test takes the ghosts out, as on the
 * FM-1 (fm1_input.h fm1__keys): what is left is fm1_in, its edges the app's */
#include "../hal/fm1_matrix.h"
static uint32_t hm_notes, hm_buttons, hm_bad;   /* (hm_bad: a press taken that no hand made, its id + 1) */
static uint32_t fm1_ghosts;                     /* (the presses taken as ghosts) */
static int hm_down(uint32_t id, uint32_t n, uint32_t b) { return id >= 14u ? (int)(n >> (id - 14u) & 1u) : (int)(b >> id & 1u); }
static void hm_set(uint32_t id, int on)
{
    uint32_t *m = id >= 14u ? &fm1_in.notes : &fm1_in.buttons, bit = 1u << (id >= 14u ? id - 14u : id);
    *m = on ? *m | bit : *m & ~bit;
}
static void host_matrix(void)
{
    static const uint8_t ENCC[FM1_NCOL] = {0, 0, 0, 1, 0, 0, 1, 0, 2, 0, 0};
    uint8_t phys[FM1_NCOL], rd[FM1_NCOL];
    uint32_t r, c, b0 = fm1_in.buttons;
    for (c = 0; c < FM1_NCOL; c++) {
        phys[c] = ENCC[c];
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] >= 0 && hm_down((uint32_t)FM1_KEYMAP[r][c], hm_notes, hm_buttons)) phys[c] |= 1u << r;
    }
    for (c = 0; c < FM1_NCOL; c++) {            /* what the matrix reads: held, or a ghost */
        rd[c] = phys[c];
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] >= 0 && fm1_ghost(phys, r, c)) rd[c] |= 1u << r;
    }
    for (c = 0; c < FM1_NCOL; c++)              /* the input layer, column by column, as on the FM-1 */
        for (r = 1; r < 5u; r++) {
            int32_t id = FM1_KEYMAP[r][c];
            if (id < 0) continue;
            if (!(rd[c] >> r & 1u)) hm_set((uint32_t)id, 0);
            else if (!hm_down((uint32_t)id, fm1_in.notes, fm1_in.buttons)) {
                if (fm1_ghost(rd, r, c)) fm1_ghosts++;
                else {
                    hm_set((uint32_t)id, 1);
                    if (!hm_down((uint32_t)id, hm_notes, hm_buttons)) hm_bad = (uint32_t)id + 1u;
                }
            }
        }
    host_edges |= fm1_in.buttons & ~b0, host_rel |= b0 & ~fm1_in.buttons;
}
#endif

/* GR!MM V2: the MIDI clock. Time is the script's (24 a us, platform.c rt_now): pulses at their exact time (HK_CLOCK);
 * what the FM-1 sends (CLOCK INT+OUT) taken when due and counted, START and STOP shown */
static uint64_t host_frames;                    /* frames rendered: an audio block's time is its first frame's, as on the
                                                 * FM-1 (its ISR comes on the DMA), not the millisecond it is made in */
static int host_in_audio;
static uint32_t host_over_from, host_over_to;   /* (rc9) GRIMM_OVERLOAD=FROM,TO (ms): the overload guard's count held
                                                 * at its limit meanwhile, as an FM-1 running over its time */
static uint32_t host_jit, host_jit_rng = 1u;   /* GRIMM_ISR_JITTER (us): the audio ISR starts late by 0 .. it, as the
                                                 * FM-1's can (the timer's ISR outranks it), its time read so */
static uint32_t host_hz = FS;                   /* GRIMM_AUDIO_HZ: the audio's true rate against the timer's 24 MHz (an
                                                 * FM-1's may not be 44100 to the hertz) */
static uint32_t rt_now(void)
{
    uint32_t j = 0;
    if (host_in_audio && host_jit)
        host_jit_rng = host_jit_rng * 1103515245u + 12345u, j = (host_jit_rng >> 8) % (host_jit * 24u);
    return (uint32_t)(host_in_audio ? host_frames * 24000000u / host_hz : (uint64_t)fm1_ms * 24000u) + j;
}
static int host_clock_log;                      /* GRIMM_CLOCK_LOG: each pulse out, its time (ticks), a line */
static struct { uint64_t t0, k; uint32_t bpm10, end, src; } hg;   /* the pulses: from t0 (ticks), the next, the tempo */
static struct { uint32_t n, last, lo, hi; } ho;   /* pulses out: how many; the last's time; their intervals (ticks) */
static void host_clock(void)                    /* each millisecond: the pulses due in, the FM-1's out */
{
    uint64_t now = (uint64_t)fm1_ms * 24000u, t;
    while (hg.bpm10 && (t = hg.t0 + hg.k * 600000000u / hg.bpm10) <= now && t < (uint64_t)hg.end * 24000u)
        rt_in_at(0xF8u, hg.src, (uint32_t)t), hg.k++;
    while (ro_r != ro_w && (int32_t)(ro_t[ro_r % RTQ] - (uint32_t)now) <= 0) {
        uint32_t st = ro_q[ro_r % RTQ], due = ro_t[ro_r % RTQ];
        ro_r++;
        if (st != 0xF8u) { printf("%6u ms  clock out %02X\n", fm1_ms, st); continue; }
        if (host_clock_log) printf("pulse %u\n", due);
        if (ho.n) {
            uint32_t d = due - ho.last;
            if (!ho.lo || d < ho.lo) ho.lo = d;
            if (d > ho.hi) ho.hi = d;
        }
        ho.n++, ho.last = due;
    }
}

static void platform_poll(void)                 /* one call = one millisecond */
{
    static uint32_t step, shot, owed, frame;
    static int32_t blk[2u * HALF_FRAMES];
#ifdef HOST_MATRIX
    uint32_t acc_n = fm1_in.notes, acc_b = fm1_in.buttons, e0 = host_edges, r0 = host_rel;
    fm1_in.notes = hm_notes, fm1_in.buttons = hm_buttons;   /* (the script works on the hands) */
#endif
    fm1_ms++;
    if (host_tap) {                             /* last millisecond's taps: let go */
        fm1_in.buttons &= ~host_tap;
        host_rel |= host_tap;
        host_tap = 0;
    }
    while (step < script_n && script[step].t <= fm1_ms) {
        if (script[step].kind == HK_CLOCK) {
            hg.t0 = (uint64_t)script[step].t * 24000u, hg.k = 0, hg.bpm10 = script[step].a;
            hg.end = script[step].t + script[step].b, hg.src = (uint32_t)script[step].src;
        } else if (script[step].kind == HK_PROBE)
            host_probe();
        else if (script[step].kind == HK_PAGE)
            host_page_set = (int32_t)script[step].a;
        else if (script[step].kind == HK_SHOT)
            write_ppm(fm1_ms);
        else if (script[step].kind == HK_PRIM)
            host_prim = 1;
        else if (script[step].kind == HK_THEME)
            host_theme_set = (int32_t)script[step].a;
        else if (script[step].kind == HK_WORK) {
            char path[200] = "";
            uint8_t buf[4096];
            size_t n = 0;
            FILE *wf;
            memcpy(path, host_sxpool + script[step].a, script[step].b < 199u ? script[step].b : 199u);
            if ((wf = fopen(path, "rb")) != 0) n = fread(buf, 1, sizeof buf, wf), fclose(wf);
            else perror(path);
            host_work_in(buf, (uint32_t)n);
        }
        else if (script[step].kind == HK_SX) {
            host_sx_n = script[step].b < sizeof host_sx ? script[step].b : (uint32_t)sizeof host_sx;
            memcpy(host_sx, host_sxpool + script[step].a, host_sx_n), host_sx_ready = 1;
        }
        else if (script[step].st >= 0xF8u)      /* (realtime: the clock's ring, at its time) */
            rt_in_at(script[step].st, (uint32_t)script[step].src, rt_now());
        else if (script[step].st) {
            mq[mq_w % 64u][0] = script[step].st; mq[mq_w % 64u][1] = script[step].d1; mq[mq_w % 64u][2] = script[step].d2;
            mq_w++;
#ifdef GRIMM_TRS_TEST
            if (script[step].src) um.bytes += 3u, um.msgs++;   /* (the TRS test build's counter: a "trs" line, 3 B) */
#endif
        } else if (script[step].btn >= 0) {
            uint32_t m = 1u << (script[step].btn & 0xFF);
            if (script[step].btn & 0x200) {     /* up */
                fm1_in.buttons &= ~m;
                host_rel |= m;
            } else {                            /* down, or a tap */
                fm1_in.buttons |= m;
                host_edges |= m;
                if (!(script[step].btn & 0x100)) host_tap |= m;
            }
        }
        else if (script[step].steps)
            host_enc[script[step].enc % 7] += script[step].steps;
        else
            fm1_in.notes = script[step].keys;
        step++;
    }
#ifdef HOST_MATRIX
    hm_notes = fm1_in.notes, hm_buttons = fm1_in.buttons;   /* the hands; then what the matrix lets through */
    fm1_in.notes = acc_n, fm1_in.buttons = acc_b, host_edges = e0, host_rel = r0;
    host_matrix();
#endif
    host_clock();
    owed += FS;                                 /* the frames this millisecond is worth, in blocks as the ISR renders */
    while (owed >= 1000u * HALF_FRAMES) {
        uint32_t i;
        owed -= 1000u * HALF_FRAMES;
        memset(blk, 0, sizeof blk);
        {
            uint32_t t0 = fm1_ticks(), dt;
            host_in_audio = 1;
            app_audio(blk, HALF_FRAMES);
            host_in_audio = 0, host_frames += HALF_FRAMES;
            dt = fm1_ticks() - t0;
            static uint32_t sum, cnt;
            if (dt > host_cpu_max) host_cpu_max = dt;
            sum += dt;
            if (++cnt == 86u) { host_cpu_now = sum / 86u; sum = cnt = 0; }   /* as grimm.c's NOW: ~0.5 s */
        }
        wav = realloc(wav, (wav_n + HALF_FRAMES) * 4u);
        {                                       /* (USB audio: the MASTER knob in it, GRIMM_MASTER; V2: the 24-bit words
                                                 * as platform.c sends them, 16 bit, rounded) */
            int32_t u[2u * HALF_FRAMES];
            for (i = 0; i < 2u * HALF_FRAMES; i++) blk[i] = blk[i] > OUT_FS ? OUT_FS : blk[i] < -OUT_FS ? -OUT_FS : blk[i];
            if (host_raw) fwrite(blk, 4, 2u * HALF_FRAMES, host_raw);
            for (i = 0; i < 2u * HALF_FRAMES; i += 64u) out_usb16(blk + i, u + i, 64u);
            for (i = 0; i < 2u * HALF_FRAMES; i++) wav[2u * wav_n + i] = (int16_t)u[i];
        }
        wav_n += HALF_FRAMES;
    }
    if (frame_fps) {                            /* a film: a frame every 1/fps s, as the screen is then */
        if ((uint64_t)frame * 1000u <= (uint64_t)fm1_ms * frame_fps) {
            char name[512];
            snprintf(name, sizeof name, "%s-%05u.ppm", host_out, frame++);
            write_ppm_as(name);
        }
    } else if (shot < sizeof SHOT / sizeof SHOT[0] && fm1_ms == SHOT[shot])
        write_ppm(SHOT[shot++]);
    if (fm1_ms >= end_ms) {
        compat_exit();                          /* (firmware/src/compat.c: saves out, the state as loaded) */
        if (ho.n)
            printf("clock  out: %u pulses, %u.%03u .. %u.%03u ms apart\n", ho.n, ho.lo / 24000u, ho.lo / 24u % 1000u,
                   ho.hi / 24000u, ho.hi / 24u % 1000u);
        write_wav();
        exit(0);
    }
}

int main(int argc, char **argv)
{
    host_boot_plain = getenv("GRIMM_BOOT_PLAIN") != 0;
    if (argc > 1) host_out = argv[1];
    if (argc > 2) read_script(argv[2]);
    if (argc > 3) frame_fps = (uint32_t)atoi(argv[3]);
    memset(fake_flash, 0xFF, sizeof fake_flash);   /* (erased: the factory samples go in at boot) */
    host_jit = getenv("GRIMM_ISR_JITTER") ? (uint32_t)atoi(getenv("GRIMM_ISR_JITTER")) : 0u;
    if (getenv("GRIMM_OVERLOAD")) sscanf(getenv("GRIMM_OVERLOAD"), "%u,%u", &host_over_from, &host_over_to);
    if (getenv("GRIMM_USB_REC")) sscanf(getenv("GRIMM_USB_REC"), "%u,%u", &host_rec_from, &host_rec_to);
    host_clock_log = getenv("GRIMM_CLOCK_LOG") != 0;
    if (getenv("GRIMM_RAW_OUT") && !(host_raw = fopen(getenv("GRIMM_RAW_OUT"), "wb"))) { perror("GRIMM_RAW_OUT"); exit(1); }
    if (getenv("GRIMM_MASTER")) {
        int32_t k = atoi(getenv("GRIMM_MASTER"));
        k = k < 0 ? 0 : k > 1023 ? 1023 : k;
        host_master = (k * k) >> 8;
    }
    if (getenv("GRIMM_AUDIO_HZ")) host_hz = (uint32_t)atoi(getenv("GRIMM_AUDIO_HZ"));
    if (getenv("GRIMM_SETTINGS_IN")) {          /* (tests/clock_test.py: the settings an older GR!MM saved, as stored) */
        FILE *f = fopen(getenv("GRIMM_SETTINGS_IN"), "rb");
        size_t n = f ? fread(host_store + 4, 1, 256, f) : 0;
        if (!f || !n) { perror("GRIMM_SETTINGS_IN"); exit(1); }
        fclose(f);
        host_store[0] = 1, host_store[1] = (uint8_t)n, host_store[2] = (uint8_t)(n >> 8);
    }
    if (getenv("GRIMM_SAVE_IN")) {              /* (firmware/src/compat.c: the save sectors an older GR!MM wrote) */
        FILE *f = fopen(getenv("GRIMM_SAVE_IN"), "rb");
        (void)save_flash(0);
        if (!f || fread(fake_save, 1, sizeof fake_save, f) != sizeof fake_save) { perror("GRIMM_SAVE_IN"); exit(1); }
        fclose(f);
    }
    compat_init();
    app_main();
    return 0;
}
