/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 GR!MM */
/* GR!MM's screens, after the concept designs (docs/ui-concept, the .dc.html files, drawn there at 2x: here every size and place
 * halved). Plain pixels, five greys and one accent, the pixfont (Press Start 2P at its 8 px grid, SIL OFL 1.1:
 * firmware/gen/grimm_pixfont.h, tools/gen_pixfont.py) at 8 px and, for values and big numbers, 16 px.
 *   the frame, every page: the header (the top 24 px: an accent block with the button, a dark bar with the page and the
 *   track on the left and the page's number or a state on the right); the picture (24 .. 164: that page's pixel art,
 *   on a grid of 54 x 30 cells of 4 px from (12, 40), a caption line at y 31); four slabs (165 .. 236), one a knob:
 *   its label, 8 segments (light: filled), its value (16 px up to 3 characters, else 8 px)
 *   pages not built yet: the frame, their slabs named with empty bars and "---", NOT BUILT YET in the picture
 *   moving: the boot screen and HOME's picture, a frame every UI_ANIM_MS, only what moved drawn (ui_boot_frame,
 *   ui_home_frame; the audio ISR leaves its peaks in vis_pk, vis_lr)
 * Drawn in regions (the header, the picture, each slab) into the canvas, a strip at a time (gfx.c: 240 x 64), and only
 * when what they show changes; the picture at most every UI_PIC_MS while a knob turns. Main loop only. */

#include "grimm_pixfont.h"

/* (V3.0) the palette is the theme's: black (the background), dark, mid, light, white, the four accents (SYSTEM's COLOUR) and the three live-meter
 * colours; the screens' code says UI_K .. UI_W, ui_acc and UI_METER_*, whichever theme is on */
typedef struct { uint16_t k, d, m, l, w, acc[4], meter[3]; uint8_t ma[3], mb[3]; } ui_pal_t;   /* (ma .. mb: MIXER 1's LEVEL ramp, as 8-bit colours) */
static const ui_pal_t UI_PAL_EYE = {RGB(0x0b, 0x0b, 0x0a), RGB(0x26, 0x25, 0x1f), RGB(0x5e, 0x5b, 0x54), RGB(0xb8, 0xb4, 0xa9), RGB(0xe8, 0xe4, 0xd8),
                                    {RGB(0xc8, 0x32, 0x1e), RGB(0xd0, 0x8a, 0x1c), RGB(0x2f, 0x8f, 0x8a), RGB(0x7a, 0x4f, 0xb0)},   /* red (the default),
                                                 * amber, teal, violet (SYSTEM) */
                                    {RGB(0x3c, 0xa8, 0x4a), RGB(0xd8, 0xc0, 0x2a), RGB(0xd8, 0x32, 0x28)},   /* the live meters (LEVELS): green: a normal
                                                 * level; yellow: loud; red: near the top */
                                    {0x5e, 0x5b, 0x54}, {0xe8, 0xe4, 0xd8}};
static const ui_pal_t *ui_pal = &UI_PAL_EYE;    /* the theme's now */
#define UI_K (ui_pal->k)                        /* black (the background), */
#define UI_D (ui_pal->d)                        /* dark */
#define UI_M (ui_pal->m)                        /* mid */
#define UI_L (ui_pal->l)                        /* light */
#define UI_W (ui_pal->w)                        /* white */
#define UI_ACCENTS (ui_pal->acc)                /* the accents */
static uint16_t ui_acc = RGB(0xc8, 0x32, 0x1e); /* the accent */
#define UI_METER_NORMAL (ui_pal->meter[0])
#define UI_METER_LOUD (ui_pal->meter[1])
#define UI_METER_HOT (ui_pal->meter[2])
#define UI_METER_LOUD_FROM 4                    /* the first loud segment (-12 dBFS of the mix), */
#define UI_METER_HOT_FROM 6                     /* .. the first near the top (-6 dBFS). The colours are the output's headroom shared among
                                                 * the four tracks: green, all four could play at this level and never reach the output
                                                 * limiter (OUT_LIM, -0.09 dBFS, MASTER at the top); yellow, they could not all; red, two
                                                 * like it would */
static const uint16_t UI_METER_FROM[8] = {163, 520, 1300, 3277, 8231, 13000, 16422, 19500};   /* a segment lights from this peak of
                                                 * the track's part of the mix (Q15, 32767 = 0 dBFS): -46 -36 -28 -20 -12 -8 -6 -4.5 dBFS.
                                                 * From the factory sounds (a 4-note chord, LEVEL 100: median -8.2, loudest -0.9 dBFS) and
                                                 * the DRIVE send up through the DRIVE page (V3.0: two low supersaw notes, send 100 %: -3 ..
                                                 * -7 dBFS by TYPE and AMOUNT; without the drive -14) */
static uint16_t ui_meter_col(int32_t seg)
{
    return seg >= UI_METER_HOT_FROM ? UI_METER_HOT : seg >= UI_METER_LOUD_FROM ? UI_METER_LOUD : UI_METER_NORMAL;
}
/* (V3.0) THEME: what a theme brings is its palette, the places of the header, the picture and the knob blocks, and how they are drawn; the pages'
 * logic is one (what is shown, when it changes). EYE is GR!MM's own look (the pixel art), BRUTAL the black, red and concrete one (firmware/src/brutal.c).
 * A page's picture in the theme's own (native: screen coordinates) or borrowed from EYE (drawn at EYE's coordinates, moved by dx, dy) */
typedef struct {
    const ui_pal_t *pal;
    int16_t hh;                                 /* the header: the top hh rows */
    int16_t px, pw, py, ph, pyf, phf;           /* the picture's region: x, width, y, height (pyf, phf: MIXER 1's, the whole page) */
    int16_t sy, sh, kw;                         /* the knob blocks: their top and height (x: 3 + 59 k), their width (56; MINIMAL's 59: the rules run on) */
    int16_t dx, dy, dyf;                        /* a borrowed picture moved this far (MIXER 1's: dyf) */
    uint8_t anim;                               /* HOME's own moving picture (the eye, the candles) */
    uint8_t fit8;                               /* the header's text cut to fit in 8 px characters (ui_head_text) */
    uint8_t bfin;                               /* the theme's kind: 0 EYE (the pixfont, the eye and the bats), 1 BRUTAL (hard edges, its fonts, the door), 2 MINIMAL (thin lines, Terminus, the outline eye) */
    uint8_t tiles;                              /* HOME's picture shows the four tracks and its knob blocks the knobs (EYE: the slabs are the tracks) */
    void (*head)(void);
    void (*slab)(void);
    void (*pic)(void);
    int (*native)(void);                        /* this page's picture is the theme's own */
} ui_theme_t;
static const ui_theme_t *ui_th;                 /* the theme now (ui_theme_set) */
#define UI_PIC_MS 40u                           /* the picture redrawn at most this often */
#define UI_BAT_W 16                             /* the header's battery (and its tip) */
#define UI_BOOT_MS 5600u                        /* the boot screen this long (V2: 3 s before; its pictures at half
                                                 * speed, bt_e) */
#define UI_ANIM_MS 55u                          /* a frame of the moving pictures (the boot screen, HOME): ~18 a second */
#define PX0 12                                  /* the picture grid: 54 x 30 cells of 4 px from (PX0, PY0) */
#define PY0 40

/* ---- drawing in screen coordinates into a strip of a region */
static int32_t ui_ox;                           /* the region's left edge (cv_oy: its strip's top) */
static uint32_t ui_k;                           /* (the slab being drawn) */
static int32_t ui_dx, ui_dy;                    /* (V3.0) a picture of another theme's frame: where its (0, 0) is, moved */
static void ui_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { cv_rect(x + ui_dx - ui_ox, y + ui_dy, w, h, c); }
static void ui_cell(int32_t x, int32_t y, uint16_t c) { ui_rect(PX0 + x * 4, PY0 + y * 4, 4, 4, c); }
static int32_t br_ui_text(int32_t x, int32_t y, const char *s, int32_t sc, uint16_t c);   /* (brutal.c) */
static int32_t mn_ui_text(int32_t x, int32_t y, const char *s, int32_t sc, uint16_t c);   /* (minimal.c) */
static int32_t ui_text(int32_t x, int32_t y, const char *s, int32_t sc, uint16_t c)   /* pixfont x sc; the end */
{
    if (ui_th && ui_th->bfin) return ui_th->bfin == 2 ? mn_ui_text(x, y, s, sc, c) : br_ui_text(x, y, s, sc, c);   /* (V3.0: a picture borrowed from EYE: its text in the theme's fonts) */
#ifdef DINGHY_HOST
    if (ui_th && ui_th->bfin) host_ptext++;     /* (tests/brutal_test.py: BRUTAL draws none of EYE's pixfont) */
#endif
    for (; *s; s++, x += 8 * sc) {
        uint32_t ch = (uint8_t)*s, r, b;
        const uint8_t *g = PIXFONT[(ch >= 32u && ch < 127u ? ch : '?') - 32u];
        for (r = 0; r < 8u; r++)
            for (b = 0; b < 8u; b++)
                if (g[r] & (0x80u >> b))
                    ui_rect(x + (int32_t)b * sc, y + (int32_t)r * sc, sc, sc, c);
    }
    return x;
}
static int32_t ui_len(const char *s) { int32_t n = 0; while (s[n]) n++; return n; }
static void ui_region(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t bg, void (*f)(void))   /* (screen coordinates) */
{
    int32_t rows = (int32_t)(CV_MAX / (uint32_t)w), y0, hh;
    for (y0 = y; y0 < y + h; y0 += rows) {
        hh = y + h - y0 < rows ? y + h - y0 : rows;
        cv_begin((uint32_t)w, (uint32_t)hh, bg);
        ui_ox = x;
        cv_oy = -y0;
        f();
        cv_oy = 0;
        cv_blit((uint32_t)x, (uint32_t)y0);
    }
}
static void ui_regionp(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t bg, void (*f)(void))   /* (V3.0) the same for a picture's own coordinates:
                                                 * moved as ui_rect moves them */
{
    ui_region(x + ui_dx, y + ui_dy, w, h, bg, f);
}
static uint32_t ui_rnd_s;                       /* the concepts' random: (s 9301 + 49297) mod 233280 */
static uint32_t ui_rnd(uint32_t n) { ui_rnd_s = (ui_rnd_s * 9301u + 49297u) % 233280u; return ui_rnd_s * n / 233280u; }
static char *ui_note(char *s, uint32_t n)       /* a MIDI note's name: "C4", "C#4" (60 = C4) */
{
    static const char NN[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int32_t o = (int32_t)(n / 12u) - 1;
    s = put_s(s, NN[n % 12u]);
    if (o < 0) return put_u(put_s(s, "-"), (uint32_t)-o);
    return put_u(s, (uint32_t)o);
}
static char *ui_3(char *s, uint32_t v) { s[0] = (char)('0' + v / 100u % 10u), s[1] = (char)('0' + v / 10u % 10u), s[2] = (char)('0' + v % 10u), s[3] = 0; return s + 3; }
static uint32_t ui_pc(int32_t v) { return ((uint32_t)clamp(v, 0, 127) * 100u + 63u) / 127u; }

/* a source's short name (the HOME slabs: "T2 FM") */
static const char *const SRC_CODE[NENG] = {"VA", "FM", "SA", "VO", "WH", "PH", "PD"};

/* ---- the header */
static char ui_hb[12], ui_hl[24], ui_hr[12];    /* the button, the left, the right */
static uint32_t ui_hmsg;                        /* (V3.0) the left is a message (a moment: SAVED, a sound's name, MIDI LEARN, ..) */
static int32_t ui_bat;                          /* the battery as the header shows it (beside the tempo): bat_lvl x 2 +
                                                 * its blink (lowest: on, off), -1 none */
static const char *const THEME_NAME[] = {"EYE", "BRUTAL", "MINIMAL"};   /* (V3.0) SYSTEM 3's THEME */
static void ui_head_text(void)
{
    const page_t *P = &PAGES[page];
    uint32_t p, n = 0, i = 0;
    char *e = ui_hl;
    put_s(ui_hb, BTN_NAME[P->btn]);
    *e = 0;
    if (!same(P->name, BTN_NAME[P->btn]))
        e = put_s(e, page == PG_PATTERN ? "PATTERN A" : P->name);
    if (page == PG_HOME) {                      /* HOME: the track and its sound ("T1 CRYPT PAD": the one PRESETS or
                                                 * SOUNDS loaded or the editor named, its source still the sound's;
                                                 * else its source), cut to fit beside the tempo and the battery */
        e = put_s(put_u(put_s(e, "T"), sel + 1u), " ");
        if (trk_sname(sel, e) == e) put_s(e, ENGINES[sel_eng()]->name);
    } else if (P->own) {                        /* the track and its source: "T1 VA" */
        if (e != ui_hl) e = put_s(e, " ");
        e = put_s(put_u(put_s(e, "T"), sel + 1u), " ");
        put_s(e, ENGINES[sel_eng()]->name);
        if (trk[sel].chord || trk[sel].arp) {   /* chord mode, ARP on: CHORD, ARP after the track (no room: in the
                                                 * source's place, shorter if need be) */
            const char *tg = trk[sel].chord && trk[sel].arp ? "CHORD ARP" : trk[sel].chord ? "CHORD" : "ARP";
            int32_t room = 20 - ui_len(ui_hb);  /* (characters before the right side's) */
            if (ui_len(ui_hl) + 1 + ui_len(tg) <= room) put_s(put_s(ui_hl + ui_len(ui_hl), " "), tg);
            else put_s(e, (int32_t)(e - ui_hl) + ui_len(tg) <= room || !trk[sel].chord || !trk[sel].arp ? tg : "CH+ARP");
        }
    }
    if (P->btn == BTN_SEL)                      /* (Scale: the chord mode, the track on the right; V3.0: SOLO: "SCALE SOLO") */
        put_s(ui_hl, page == PG_CHORD ? (trk[sel].chord ? "CHORD ON" : "CHORD OFF") : sc_mode ? "SCALE SOLO" : trk[sel].chord ? "SCALE CHORD" : "SCALE");   /* (V3.0: SOLO: "SCALE SOLO") */
    for (p = 0; p < NPAGE; p++)                 /* its number in the button's round: "1/2" */
        if (PAGES[p].btn == P->btn && pg_on(p)) {
            n++;
            if (pg_on(page) && pg_key(p) <= pg_key(page)) i++;
        }
    if (save_held) {                            /* SAVE held: the slots, "SLOTS A B - D" (- empty) */
        char *q = put_s(ui_hl, "SLOTS");
        for (p = 0; p < 4u; p++) *q++ = ' ', *q++ = slot_used(p) ? (char)('A' + p) : '-';
        *q = 0;
    }
    if (sv_wait && fm1_ms - sv_said < SV_SAY_MS)   /* (a save waits: a voice sounds, a latched note; said ~2 s) */
        put_s(ui_hl, "SAVES WHEN SILENT");
    if (sl_wait) put_s(ui_hl, playing ? "SAVING ON STOP" : "SAVING WHEN SILENT");   /* (V3.0: a slot saved by hand waits for its flash write: said till it is written) */
    if (fm1_ms < hd_until) put_s(ui_hl, hd_msg);   /* (a moment: SAVED, LOADED, a sound's name) */
    if (learn_st) put_s(ui_hl, learn_st == 1u ? "TURN A KNOB" : "MOVE A CC");   /* (MIDI LEARN, till it ends) */
    if (as_err) put_s(ui_hl, "SAVE ERROR: RETRYING");

    if (page == PG_SOUNDS) put_u(put_s(ui_hr, "T"), sel + 1u);   /* (Save: the track) */
    else if (page == PG_PROJECTS) ui_hr[0] = (char)('A' + (slot_cur & 3)), ui_hr[1] = 0;   /* (the slot in use) */
    else if (ge_freeze && P->btn == BTN_FX) put_s(ui_hr, "FREEZE");
    else if (page == PG_GRID) put_s(put_u(ui_hr, (uint32_t)seq_steps(&seq[sel])), " ST");   /* (Seq: the steps) */
    else if (page == PG_HOME) tempo_text(ui_hr, "> ");   /* (Main: the tempo; a MIDI clock's: "EXT 120.4") */
    else if (P->btn == BTN_SEL) put_u(put_s(ui_hr, "T"), sel + 1u);
    else if (page == PG_ARP) put_s(ui_hr, trk[sel].latch ? "LATCH" : "");   /* (Arp: LATCH, if on) */
    else if (page == PG_SYSTEM || page == PG_SYS2 || page == PG_SYS3) put_s(ui_hr, "V" APP_VER);   /* (System: the
                                                 * version) */
    else if (page == PG_FMALGO || page == PG_FMOP) put_u(put_s(ui_hr, "OP "), (uint32_t)clamp(fm_op, 0, 5) + 1u);   /* (EditFM:
                                                 * the operator) */
    else if (page == PG_SONG) put_u(put_s(put_u(ui_hr, (uint32_t)song_cur() + 1u), "/"), song_length());   /* (Song: the
                                                 * step, the chain's length) */
    else if (!i) put_s(ui_hr, "HOLD");
    else put_u(put_s(put_u(ui_hr, i), "/"), n);
    ui_bat = page == PG_HOME && bat_lvl >= 0 ? bat_lvl * 2 + (bat_lvl == 0 && (fm1_ms / 500u & 1u)) : -1;   /* (the
                                                 * battery: where the tempo shows) */
#ifdef GRIMM_TRS_TEST
    put_u(put_s(put_u(put_s(ui_hr, "TRS "), um.bytes), "/"), um.msgs);   /* (a test build: the bytes, the messages in on
                                                 * the TRS jack so far, every page) */
    ui_bat = -1;
#endif
    if (song_mode != SM_OFF) {                  /* a song MODE: SONG, SONG LOOP on every page (the left cut short to
                                                 * fit) */
        int32_t room = (232 - 8 * (int32_t)ui_len(SONG_MODE_NAME[song_mode]) - 8 - 21 - 8 * ui_len(ui_hb)) / 8;
        put_s(ui_hr, SONG_MODE_NAME[clamp(song_mode, 0, NSONGMODE - 1)]);
        if (ui_th->fit8 && room >= 0 && ui_len(ui_hl) > room) ui_hl[room] = 0;
        ui_bat = -1;                            /* (no tempo: no battery) */
    }
    ui_hmsg = fm1_ms < hd_until || (sv_wait && fm1_ms - sv_said < SV_SAY_MS) || sl_wait || as_err || learn_st || save_held;   /* (a message in the left) */
    if (ui_th->fit8) {                          /* the left fits beside the right (the battery, the tempo); a message
                                                 * that does not: the right side gives way while it shows; then cut */
        int32_t x0 = 3 + 10 + 8 * ui_len(ui_hb) + 3 + 5, rw = 8 * ui_len(ui_hr) + (ui_bat >= 0 ? UI_BAT_W + 4 : 0), room;
        int msg = fm1_ms < hd_until || (sv_wait && fm1_ms - sv_said < SV_SAY_MS) || sl_wait || as_err || learn_st || save_held;
        room = (232 - (rw ? rw + 8 : 0) - x0) / 8;
        if (msg && ui_len(ui_hl) > room) ui_hr[0] = 0, ui_bat = -1, room = (232 - x0) / 8;
        if (room >= 0 && ui_len(ui_hl) > room) ui_hl[room] = 0;
    }
}
static void ui_bat_draw(int32_t x, int32_t y)   /* the battery, 16 x 8: an outline, 4 bars (the lowest one, in the
                                                 * accent, blinks), or a bolt (USB power) */
{
    static const char *const BOLT[6] = {"..##", ".##.", "####", ".##.", "##..", "#..."};
    int32_t l = ui_bat / 2, i, j;
    ui_rect(x, y, 14, 8, UI_M), ui_rect(x + 1, y + 1, 12, 6, UI_K), ui_rect(x + 14, y + 2, 2, 4, UI_M);
    if (l == 4) {
        for (j = 0; j < 6; j++)
            for (i = 0; i < 4; i++)
                if (BOLT[j][i] == '#') ui_rect(x + 5 + i, y + 1 + j, 1, 1, UI_L);
        return;
    }
    for (i = 0; i <= l; i++)                    /* (level 0 .. 3: 1 .. 4 bars) */
        if (l || !(ui_bat & 1)) ui_rect(x + 2 + 3 * i, y + 2, 2, 4, l ? UI_L : ui_acc);
}
static void ui_head_draw(void)
{
    int32_t bw = 10 + 8 * ui_len(ui_hb), bx = 3 + bw + 3;
    ui_rect(3, 3, bw, 18, ui_acc);
    ui_text(8, 8, ui_hb, 1, UI_K);
    ui_rect(bx, 3, 237 - bx, 18, UI_D);
    ui_text(bx + 5, 8, ui_hl, 1, UI_L);
    ui_text(232 - 8 * ui_len(ui_hr), 8, ui_hr, 1, UI_M);
    if (ui_bat >= 0) ui_bat_draw(232 - 8 * ui_len(ui_hr) - (ui_len(ui_hr) ? 4 : 0) - UI_BAT_W, 8);
}

/* ---- the slabs: KNOB 1..4 of the page */
typedef struct { char lab[12], val[12]; uint8_t fill, acc, dim, warn, sel; } slab_t;   /* (rc9) warn: 1 "CUT", 2 "DRY" under
                                                 * the label (HOME) */
static slab_t ui_sl[4], ui_slab_shown[4];
static uint32_t ui_kn_pg = 0xFFFFFFFFu, ui_kn_last;   /* (V3.0) the knob turned last, and on which page: BRUTAL's selected block */
static void ui_pic_draw(void);
#include "brutal.c"                           /* (V3.0) the BRUTAL theme */
static const char *const LONG_LAB[][2] = {
    {"RESONANCE", "RES"}, {"POSITION", "POS"}, {"AMOUNT", "AMT"}, {"DETUNE", "DTUNE"}, {"DRAWBARS", "BARS"},
    {"STRUCTURE", "STRUCT"}, {"SATURATION", "SAT"},
    {"DESTINATION", "DEST"}, {"PRE-DELAY", "PREDLY"}, {"FEEDBACK", "FDBK"}, {"CHORD TYPE", "CHORD"},
    {"MIDI CHANNEL", "MIDI"}, {"SCREEN OFF", "SCREEN"}, {"CATEGORY", "CAT"}, {"DIVISION", "DIV"},
    {"PLAY MODE", "PLAY"}, {"DLY SEND", "DLY"}, {"REV SEND", "REV"}, {"GRAIN SEND", "GRAIN"}, {"ATTACK", "ATK"},
    {"DECAY", "DEC"}, {"SUSTAIN", "SUS"}, {"RELEASE", "REL"}, {"DENSITY", "DENS"}, {"SCATTER", "SCAT"},
    {"REVERSE", "REV"}, {"SECTION", "SECT"}, {"PATTERN", "PATT"}, {"REPEATS", "REPEAT"}, {"OCTAVES", "OCTAVE"},
    {"RATCHET", "RATCH"}, {"VOICING", "VOICNG"}, {"CHANCE", "CHNC"}, {"ACTION", "DO"}, {"MIDI LEARN", "LEARN"},
    {"SEQ MIDI OUT", "SEQOUT"}, {"TRK CUTOFF", "TRKCUT"}, {"VELOCITY", "VELO"},
    {"DCW ENV", "DCW"}, {"DCW DECAY", "D DEC"}, {"PITCH ENV", "PITCH"}, {"PITCH DECAY", "P DEC"},
};
static void ui_label(char *d, const char *s)    /* a knob's name on a slab (at most 6 characters: 48 px) */
{
    uint32_t i;
    for (i = 0; i < sizeof LONG_LAB / sizeof LONG_LAB[0]; i++)
        if (same(s, LONG_LAB[i][0])) { put_s(d, LONG_LAB[i][1]); return; }
    for (i = 0; i < 6u && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
static void ui_squeeze(char *d, const char *s)  /* a text value on a slab: capitals, no spaces, at most 6 characters */
{
    uint32_t n = 0;
    for (; *s && n < 6u; s++)
        if (*s != ' ') d[n++] = (char)(*s >= 'a' && *s <= 'z' ? *s - 32 : *s);
    d[n] = 0;
}
static char *ui_time(char *s, uint32_t q16)     /* ms (Q16): "5MS", "120MS", "1.5S", "12S" */
{
    uint32_t ms = (q16 + 32768u) >> 16;
    if (ms < 995u) return put_s(put_u(s, ms), "MS");
    if (ms < 9950u) {
        ms = (ms + 50u) / 100u;
        s = put_u(s, ms / 10u);
        *s++ = '.';
        *s++ = (char)('0' + ms % 10u);
        return put_s(s, "S");
    }
    return put_s(put_u(s, (ms + 500u) / 1000u), "S");
}
static void perform_slab(uint32_t k, slab_t *S)   /* PERFORM: FILT (the low-pass's cutoff; "H": the high-pass's), REV,
                                                 * ECHO (THROW on), PITCH (TAPE's semitones; BACK, STUT) */
{
    int32_t v;
    switch (k) {
    case 0:
        if (pf_hc > 0 && pf_lc >= (127 << 8)) S->val[0] = 'H', ui_3(S->val + 1, (uint32_t)(pf_hc >> 8));
        else ui_3(S->val, (uint32_t)(pf_lc >> 8));
        S->fill = (uint8_t)(((pf_hc > 0 && pf_lc >= (127 << 8) ? pf_hc : pf_lc) >> 8) * 8 / 127);
        return;
    case 1: case 2:
        v = (int32_t)(pf_held >> (k == 1u ? PF_REV : PF_ECHO) & 1u);
        put_s(S->val, v ? "ON" : "OFF"), S->fill = (uint8_t)(v * 8), S->acc = (uint8_t)v;
        return;
    default:
        if (pf_cur == PR_BACK || pf_cur == PR_STUT) { put_s(S->val, pf_cur == PR_BACK ? "BACK" : "STUT"); S->fill = 4; return; }
        v = perform_semis();
        if (v <= -99) put_s(S->val, "STOP");
        else S->val[0] = v < 0 ? '-' : '+', S->val[1] = (char)('0' + (-v) / 10 % 10), S->val[2] = (char)('0' + (-v) % 10),
             S->val[3] = 0;
        S->fill = (uint8_t)(v <= -99 ? 0 : clamp(4 + v / 12, 0, 4));
        return;
    }
}
static void lock_slab(uint32_t k, slab_t *S)    /* SEL held on SEQ's pages: the source's knob k, the selected step's
                                                 * lock (in the accent), else the knob's value */
{
    const seq_step_t *st = &seq[sel].pat[clamp(seq[sel].cur, 0, SEQ_NPAT - 1)].st[clamp(seq[sel].cursor, 0, SEQ_N - 1)];
    const engine_t *E = sel_engine();
    int32_t pv[4], j, mx = E->max[k];
    char t[32];
    for (j = 0; j < 4; j++) pv[j] = st->lmask >> j & 1u ? st->lv[j] : trk[sel].p[sel_eng()][j];
    ui_label(S->lab, E->knob[k]);
    S->fill = (uint8_t)((clamp(pv[k], 0, mx) * 8 + mx / 2) / (mx ? mx : 1));
    S->acc = (uint8_t)(st->lmask >> k & 1u);
    if (mx <= 24) { E->text(pv, k, t); ui_squeeze(S->val, t); }
    else ui_3(S->val, ui_pc(pv[k]));
}
static char *fm_ratio_text(char *s, uint32_t i)   /* operator i's ratio, RATIO (0: 0.5) times 1 + FINE / 100: "2.00",
                                                 * "14.1" */
{
    uint32_t c = (uint32_t)clamp(trk[sel].fmo[i][FO_RATIO], 0, 31), r = (c ? c * 100u : 50u) *
                 (100u + (uint32_t)clamp(trk[sel].fmo[i][FO_FINE], 0, 99)) / 100u;
    s = put_u(s, r / 100u);
    *s++ = '.';
    if (r >= 1000u) { *s++ = (char)('0' + r / 10u % 10u); *s = 0; return s; }
    *s++ = (char)('0' + r / 10u % 10u), *s++ = (char)('0' + r % 10u), *s = 0;
    return s;
}
static void ui_slab_make(uint32_t k, slab_t *S)
{
    volatile int32_t *p = knob_param(page, k);
    const char *name = knob_name(page, k);
    int32_t v = p ? *p : 0, mx = knob_max(page, k), md = (int32_t)phys_model(trk[sel].p[ENG_PHYS]);
    uint32_t eng = sel_eng();
    char t[32];
    S->acc = S->dim = S->warn = 0;
    S->sel = ui_kn_pg == page && ui_kn_last == k;   /* (BRUTAL's selected block: the knob turned last on this page) */
    S->val[0] = 0;
    ui_label(S->lab, name[0] ? name : "-");
    if (page == PG_SYS3 && k == 3u && p) put_s(S->lab, "GLOW");   /* (V3.0: MINIMAL's: the knob is there only in it) */
    if (page == PG_GRID && k == 3u) put_s(S->lab, "LEN");   /* (Seq's; SAMPLE keeps its LENGTH) */
    if (!PAGES[page].built) {                   /* (named, nothing behind it yet) */
        S->fill = 0;
        S->dim = 1;
        if (name[0]) put_s(S->val, "---");
        return;
    }
    if (page == PG_PERFORM) { perform_slab(k, S); return; }   /* (what the tricks do, no knobs) */
    if (PAGES[page].btn == BTN_SEQ && sel_held) { S->dim = 0; lock_slab(k, S); return; }   /* (the step's locks) */
    if (!p) { S->fill = 0; if (page == PG_PROJECTS || page == PG_GENSAVE) put_s(S->val, "-"); return; }   /* ("-": no knob there) */
    S->fill = (uint8_t)((clamp(v, 0, mx) * 8 + mx / 2) / (mx ? mx : 1));
    if (page == PG_GRID && k == 0u && v) S->fill = (uint8_t)(1 + (v - 1) * 7 / 126);   /* (a note: at least 1) */
    switch (page) {
    case PG_SOUND:
        if (eng == ENG_PHYS && k == 1u) put_s(S->lab, md == PM_MEMB ? "HARM" : md == PM_SYMP ? "CHORD" : "STRUCT");
        if (eng == ENG_PHYS && k == 3u) put_s(S->lab, md == PM_MEMB ? "BEND" : md == PM_SYMP ? "BUZZ" : "BOW");
        if (eng == ENG_SAMPLE && k == 0u) { put_u(S->val, (uint32_t)v + 1u); return; }   /* (the name: the caption) */
        if (eng == ENG_VA && k == 0u) { put_s(S->val, v == WAVE_SUPER ? "SUPER" : v == WAVE_SQR ? "SQR" : "SAW"); return; }
        if (eng == ENG_PHYS && k == 0u) { put_s(S->val, md == PM_MEMB ? "MEMB" : md == PM_SYMP ? "SYMP" : N_PHYS_MODEL[md]); return; }
        if (mx <= 24 || (eng == ENG_SAMPLE && k == 2u) || (eng == ENG_VOICE && k == 0u) ||
            (eng == ENG_PHYS && k == 1u && md == PM_SYMP)) {   /* (the source's own words) */
            sel_engine()->text(trk[sel].p[eng], k, t);
            ui_squeeze(S->val, t);
            return;
        }
        ui_3(S->val, ui_pc(v));
        return;
    case PG_SOURCE:                             /* SOURCE, LATCH, (V2) VOICE's TYPE */
        if (k == 2u) { static const char *const VS[NVT] = {"SOLO", "GREG", "NUNS", "CATHED"}; put_s(S->val, VS[clamp(v, 0, NVT - 1)]); return; }
        if (k == 3u) { if (v) ui_time(S->val, 10u * pow2_q16(clamp(v, 0, 127) * 12)); else put_s(S->val, "OFF"); return; }   /* (V2:
                                                 * GLIDE) */
        put_s(S->val, k ? (v ? "ON" : "OFF") : ENGINES[clamp(v, 0, NENG - 1)]->name);
        return;
    case PG_SYSTEM:                             /* COLOUR, MIDI ("ALL": ALL > SEL; "CH5>S": CH 5 > SEL), TUNE, SCREEN
                                                 * OFF ("NVR": full) */
        if (k == 0u) S->fill = (uint8_t)(2 * v + 2), put_s(S->val, COL_NAME[clamp(v, 0, 3)]);
        else if (k == 1u) {
            if (v > MCH_ALL) put_s(put_u(put_s(S->val, "CH"), (uint32_t)(v - MCH_ALL)), ">S");
            else if (v == MCH_ALL) put_s(S->val, "ALL");
            else mch_text(S->val, v);
        }
        else if (k == 2u) S->fill = (uint8_t)((clamp(v, -50, 50) + 50) * 8 / 100), tune_text(S->val, v);
        else if (v) S->fill = (uint8_t)(2 * v), put_s(put_u(S->val, SCR_S[clamp(v, 0, 4)] / 60u), "M");
        else S->fill = 8, put_s(S->val, "NVR");
        return;
    case PG_SYS2:                               /* MIDI LEARN, SEQ MIDI OUT, SAMPLES, CLOCK ("I+OUT": INT+OUT) */
        if (k == 3u) { put_s(S->val, v == CK_OUT ? "I+OUT" : CK_NAME[clamp(v, 0, CK_N - 1)]); return; }
        put_s(S->val, k == 2u ? (v ? "RESTORE" : "KEEP") : k ? (v ? "ON" : "OFF") : v == LEARN_CLEAR ? "CLEAR" :
              LEARN_NAME[clamp(v, 0, 2)]);
        return;
    case PG_PDLINE:                             /* (V2: PHASE's LINE 2: WAVE, DCW (0: SAME, line 1's), RING, NOISE) */
        if (k == 0u) put_s(S->val, v ? N_PD_WAVE[clamp(v, 1, 8) - 1] : "SAME");
        else if (k == 1u) { if (v) put_s(put_u(S->val, ((uint32_t)clamp(v, 0, 127) * 100u + 63u) / 127u), "%"); else put_s(S->val, "SAME"); }
        else put_s(S->val, v ? "ON" : "OFF");
        return;
    case PG_PDENV:                              /* (V2: PHASE ENV: DCW ENV, its DECAY, PITCH ENV, its DECAY) */
        if (k == 0u) { if (v) put_s(put_u(S->val, ((uint32_t)clamp(v, 0, 127) * 100u + 63u) / 127u), "%"); else put_s(S->val, "OFF"); }
        else if (k == 2u) {                     /* (the bar from its middle: 4 at OFF) */
            S->fill = (uint8_t)((clamp(v, -64, 63) + 64) * 8 / 127);
            if (v) put_s(put_u(put_s(S->val, v > 0 ? "+" : "-"), (uint32_t)(v > 0 ? v : -v)), "ST"); else put_s(S->val, "OFF");
        }
        else ui_time(S->val, 10u * pow2_q16(clamp(v, 0, 127) * 15));
        return;
    case PG_SYS3:                               /* (V2) LATCH: FROM SOUND, ALWAYS OFF; VELOCITY: OFF, ON; (V3.0) THEME: its name */
        if (k == 2u) { put_s(S->val, THEME_NAME[clamp(v, 0, (int32_t)THEME_N - 1)]); return; }
        put_s(S->val, k ? (v ? "ON" : "OFF") : v ? "OFF" : "SOUND");
        return;
    case PG_SOUNDS:
        if (k == 0u) { ui_3(S->val, (uint32_t)v + 1u); return; }
        if (k == 1u) { ui_squeeze(S->val, CAT_NAME[clamp(v, 0, NCAT - 1)]); return; }
        if (k == 2u) { put_s(S->val, v ? ENGINES[clamp(v - 1, 0, NENG - 1)]->name : "ALL"); return; }
        put_s(S->val, SV_ACT[clamp(v, 0, 2)]);
        return;
    case PG_SCALE:
        if (k == 3u) put_s(S->val, v ? "SOLO" : "MIX");   /* (V3.0: MODE) */
        else put_s(S->val, k ? SC_SHORT[clamp(v, 0, NSCALE - 1)] : SC_NOTE[clamp(v, 0, 11)]);
        return;
    case PG_SONG:
        if (k == 0u || k == 2u) {               /* SECTION, REPEATS: "03" */
            v = clamp(v + (k ? 0 : 1), 1, 16);
            S->val[0] = (char)('0' + v / 10), S->val[1] = (char)('0' + v % 10), S->val[2] = 0;
        } else if (k == 1u) {                   /* PATTERN: A..D, END */
            if (v >= SONG_END) put_s(S->val, "END");
            else S->val[0] = (char)('A' + clamp(v, 0, 3)), S->val[1] = 0;
        } else
            put_s(S->val, SONG_MODE_SHORT[clamp(v, 0, NSONGMODE - 1)]);
        return;
    case PG_LFO:
        if (k == 0u) lfo_rate_text(S->val, v, "");
        else if (k == 1u) ui_3(S->val, (uint32_t)clamp(v, 0, 100));
        else if (k == 2u) ui_label(S->val, lfo_dest_name(v));
        else put_s(S->val, LFO_SHAPE_SHORT[clamp(v, 0, NLFOSHAPE - 1)]);
        return;
    case PG_ARP:
        if (k == 0u) put_s(S->val, ARP_MODE_SHORT[clamp(v, 0, NARPMODE - 1)]);
        else if (k == 1u) put_s(S->val, ARP_RATE_NAME[clamp(v, 0, NARPRATE - 1)]);
        else if (k == 2u) put_u(S->val, (uint32_t)clamp(v, 1, 4));
        else ui_3(S->val, (uint32_t)clamp(v, 10, 100));
        return;
    case PG_CHORD: put_s(S->val, k ? VC_NAME[clamp(v, 0, NVOICING - 1)] : CH_SHORT[clamp(v, 0, NCHORD - 1)]); return;
    case PG_PROJECTS: case PG_GENSAVE:
        if (k == 0u) { S->val[0] = (char)('A' + (v & 3)), S->val[1] = 0; return; }
        put_s(S->val, PJ_ACT[clamp(v, 0, 3)]);
        return;
    case PG_GRID:
        if (k == 0u) { if (v) ui_note(S->val, (uint32_t)v); else put_s(S->val, "OFF"); return; }
        put_u(S->val, (uint32_t)v);
        return;
    case PG_PATTERN:
        if (k == 1u) { put_s(S->val, SEQ_DIV_NAME[clamp(v, 0, 7)]); return; }
        if (k == 3u) { put_s(S->val, SEQ_MODE_SHORT[clamp(v, 0, SEQ_NMODE - 1)]); return; }
        if (k == 0u) { put_u(S->val, (uint32_t)v); return; }
        break;
    case PG_ENV:
        if (k == 2u) { ui_3(S->val, ui_pc(v)); return; }
        ui_time(S->val, k == 0u ? pow2_q16(v * 20) : k == 1u ? 10u * pow2_q16(v * 15) : 10u * pow2_q16((v * 33) >> 1));
        return;
    case PG_FMALGO:                             /* ALGO 01..32, FEEDBACK, OP 1..6, FINE (the operator's ratio now) */
        if (k == 0u) { S->val[0] = (char)('0' + (v + 1) / 10), S->val[1] = (char)('0' + (v + 1) % 10), S->val[2] = 0; return; }
        if (k < 3u) { put_u(S->val, (uint32_t)v + (k == 2u ? 1u : 0u)); return; }
        fm_ratio_text(S->val, (uint32_t)clamp(fm_op, 0, 5));
        return;
    case PG_FMOP:                               /* RATIO (with FINE), LEVEL, ATTACK, DECAY 0..99 */
        if (k == 0u) fm_ratio_text(S->val, (uint32_t)clamp(fm_op, 0, 5));
        else ui_3(S->val, (uint32_t)clamp(v, 0, 99));
        return;
    case PG_HOME: case PG_LEVELS:               /* (V3.0: BRUTAL's HOME shows the tracks as tiles: its blocks the knobs: VOLUME, CUTOFF, RESONANCE, FX of the
                                                 * selected track, as the header says them; LEVELS: the same four slabs, the knobs T1..T4's LEVEL, no track in the
                                                 * accent) the four tracks (the knobs are the selected one's: VOLUME, CUTOFF,
                                                 * RESONANCE, FX; the header says what they change): "T2 FM", its LEVEL;
                                                 * the selected track in the accent; MUTE */
        if (page == PG_HOME && ui_th->tiles) {
            if (k == 1u) hz_text(S->val, trk[sel].cut, trk[sel].ftype);
            else if (k == 3u) put_s(put_u(S->val, (uint32_t)clamp(trk[sel].fx, 0, 200)), "%");
            else ui_3(S->val, ui_pc(k ? trk[sel].res : trk[sel].level));
            return;
        }
        put_s(put_s(put_u(put_s(S->lab, "T"), k + 1u), " "), SRC_CODE[clamp(trk[k].eng, 0, NENG - 1)]);
        S->warn = (uint8_t)(trk_closed(k) ? 1u : trk_dry(k) ? 2u : 0u);   /* (rc9: its filter closed, "CUT"; its FX 0
                                                 * with a send up, "DRY": under its label, while so) */
        if (trk[k].chord) S->warn |= 4u;        /* (V3.0: its chord mode on: "CHD", first of the tags under the label) */
        S->fill = (uint8_t)((clamp(trk[k].level, 0, 127) * 8 + 63) / 127);
        ui_3(S->val, ui_pc(trk[k].level));
        if (trk_quiet >> k & 1u) { put_s(S->val, "MUTE"); S->dim = 1; }
        S->acc = page == PG_HOME && k == sel;
        return;
    case PG_MIX2:                               /* PAN; (V2) the track filter's TYPE, POS */
        if (k == 1u) put_s(S->val, FT_NAME[clamp(v, 0, NFTYPE - 1)]);
        else if (k == 2u) put_s(S->val, v ? "POST" : "PRE");
        else if (v == 64) put_s(S->val, "C");
        else put_u(put_s(S->val, v < 64 ? "L" : "R"), (uint32_t)(v < 64 ? 64 - v : v - 64));
        return;
    case PG_MASTER:                             /* (V2) CUTOFF ("2.4K", "OPEN"), RESONANCE, TYPE, POSITION */
        if (k == 0u) { hz_text(S->val, v, mf_type); return; }
        if (k == 2u) { put_s(S->val, FT_NAME[clamp(v, 0, NFTYPE - 1)]); return; }
        if (k == 3u) { put_s(S->val, MP_SHORT[clamp(v, 0, NMPOS - 1)]); return; }
        break;
    case PG_DRIVE:                              /* (V2) AMOUNT ("OFF": 0), TYPE, TONE ("OPEN"), MIX */
        if (k == 0u && !v) { put_s(S->val, "OFF"); return; }
        if (k == 1u) { put_s(S->val, DT_NAME[clamp(v, 0, NDTYPE - 1)]); return; }
        if (k == 2u && v >= 127) { put_s(S->val, "OPEN"); return; }
        break;
    case PG_GRAIN:
        if (k == 0u) { put_s(put_u(S->val, (pow2_q16(clamp(v, 0, 127) * 8) * 10u + 32768u) >> 16), "MS"); return; }
        if (k == 1u) { uint32_t i = gr_iv(v); put_s(put_u(S->val, (44100u + i / 2u) / (i ? i : 1u)), "/S"); return; }
        break;
    case PG_DELAY:
        if (k == 0u) { ui_time(S->val, DL_MS[clamp(v, 0, 127)] << 16); return; }
        if (k == 1u) { ui_3(S->val, ((uint32_t)v * 110u + 63u) / 127u); return; }
        break;
    case PG_SPACE:
        if (k == 0u) {
            if (v >= RV_INF) put_s(S->val, "INF");
            else { put_x10(S->val, RV_RT60_X10[clamp(v, 0, 126)]); put_s(S->val + ui_len(S->val), "S"); }
            return;
        }
        if (k == 3u) { put_s(put_u(S->val, ((uint32_t)v * 250u + 63u) / 127u), "MS"); return; }
        break;
    default: break;
    }
    ui_3(S->val, ui_pc(v));
}
static void ui_slab_draw(void)
{
    const slab_t *S = &ui_sl[ui_k];
    int32_t x = 3 + (int32_t)ui_k * 59, j, n = ui_len(S->val);
    uint16_t fc = S->acc ? ui_acc : UI_L;
    ui_rect(x, 165, 56, 72, UI_D);
    ui_text(x + 4, 170, S->lab, 1, UI_L);
    if (S->warn & 4u) ui_text(x + 4, 180, "CHD", 1, ui_acc);   /* (V3.0: chord mode on: first under the label) */
    if (S->warn & 3u) ui_text(x + 4, S->warn & 4u ? 188 : 180, (S->warn & 3u) == 1u ? "CUT" : "DRY", 1, ui_acc);   /* (rc10: small, red, under the
                                                 * label; the label as ever; V3.0: under CHD when both: a line lower) */
    for (j = 0; j < 8; j++)                     /* 8 segments: light (the accent) filled, black empty; two tags: 8 px lower */
        ui_rect(x + 4 + j * 6, (S->warn & 4u) && (S->warn & 3u) ? 198 : 190, 5, 14, j < S->fill ? fc : UI_K);
    if (n <= 3) ui_text(x + 4, 214, S->val, 2, S->dim ? UI_M : S->acc ? ui_acc : UI_L);
    else ui_text(x + 4, 222, S->val, 1, S->dim ? UI_M : UI_L);
}

/* ---- the pictures */
static void ui_caption(const char *l, const char *r)
{
    ui_text(PX0, 31, l, 1, UI_M);
    if (r) ui_text(PX0 + 216 - 8 * ui_len(r), 31, r, 1, UI_M);
}
static const char *const EYE[8] = {"....llllllll....", "..llmmmmmmmmll..", ".lmmmmaaaammmml.", "lmmmmaawkaammmml",
                                   "lmmmmaakkaammmml", ".lmmmmaaaammmml.", "..llmmmmmmmmll..", "....llllllll...."};
static uint16_t ui_col(char ch)
{
    switch (ch) {
    case 'k': return UI_K;
    case 'd': return UI_D;
    case 'm': return UI_M;
    case 'l': return UI_L;
    case 'w': return UI_W;
    default: return ui_acc;
    }
}
static void ui_sprite(int32_t x, int32_t y, int32_t s, const char *const *rows, int32_t nr)   /* '.': none */
{
    int32_t r, c;
    for (r = 0; r < nr; r++)
        for (c = 0; rows[r][c]; c++)
            if (rows[r][c] != '.') ui_rect(x + c * s, y + r * s, s, s, ui_col(rows[r][c]));
}
static int ui_in(int32_t x, int32_t y, int32_t w, int32_t h)   /* does (x, y, w, h) reach into the region being drawn */
{
    x += ui_dx, y += ui_dy;
    return x < ui_ox + (int32_t)cv_w && x + w > ui_ox && y < -cv_oy + (int32_t)cv_h && y + h > -cv_oy;
}
/* the eye at (x, y), 5 px a cell: its lids k open (4: wide, 0: shut; the lid's edge a light row), the iris dx, dy cells
 * off the middle (inside the white only) */
static int32_t ui_eye_tiny;                     /* (V2: the boot's startled eye: its pupil shrunk to a point) */
static const char *const ui_iris[2][4] = {{".aaaa.", "aawkaa", "aakkaa", ".aaaa."}, {".aaaa.", "aawaaa", "aaakaa", ".aaaa."}};   /* the iris, a pupil and a startled one */
static void ui_eye(int32_t x, int32_t y, int32_t k, int32_t dx, int32_t dy)
{
    const char *const *IRIS = ui_iris[ui_eye_tiny ? 1 : 0];
    int32_t r, c;
    if (!ui_in(x, y, 80, 40)) return;
    for (r = 0; r < 8; r++) {
        int32_t d = r < 4 ? 3 - r : r - 4;      /* (rows from the middle) */
        for (c = 0; c < 16; c++) {
            char ch = EYE[r][c];
            if (ch == '.' || d > k) continue;
            if (d == k && k < 4) ch = 'l';
            else if (ch != 'l') {
                int32_t ir = r - 2 - dy, ic = c - 5 - dx;
                ch = ir >= 0 && ir < 4 && ic >= 0 && ic < 6 && IRIS[ir][ic] != '.' ? IRIS[ir][ic] : 'm';
            }
            ui_rect(x + c * 5, y + r * 5, 5, 5, ui_col(ch));
        }
    }
}

/* ---- HOME's moving picture (Main), a frame every UI_ANIM_MS while it is shown and the screen lit, from the main loop:
 * what the audio ISR left in vis_pk, vis_lr (its peaks) and the notes on (their pitch). Only what changed is drawn.
 *   candles (V2): a flame only while the track sounds, as tall as its sound now after its LEVEL (as MIXER 1's meter, up
 *   to 10 rows: at once up, down over ~0.5 .. 0.8 s), out when it has faded (muted, LEVEL 0: out), the wick alone; lit,
 *   it dances (a row up or down) and flickers (three shapes, uneven)
 *   stars: the fog's pixels, a few at a time brighten to light and fade back; more of them the louder it is (as 1.0:
 *   its 46, where they were, but none on a web or the eye)
 *   webs (V2): two spider webs in the top corners, their threads' cells a few at a time brighten to light and fade
 *   back (dew catching the light); more of them the louder it is
 *   the eye: its iris goes towards the sound (left, right: the output's balance; up, down: high, low notes), a cell at
 *   a time; it blinks now and then, and at a sudden loud hit; silent ~4 s, it half-closes and drifts (dozing); the
 *   first sound wakes it with a blink */
#define NSTAR 46u
#define NWEB (330u + NSTAR)
static uint8_t sk_x[NWEB], sk_y[NWEB], sk_b[NWEB], sk_ph[NWEB], sk_ok;   /* a web's cell, then a star (3 px, from y 27):
                                                 * where, M (a ring, a bright star; else D), its sparkle's frame (0:
                                                 * none) */
static uint32_t sk_n, sk_nw;                    /* the cells: the webs' and the stars'; the webs' */
#define CN_ROWS 10                              /* (V2) a flame's rows at the most (3 px each) */
#define CN_Y 98                                 /* (V2) a candle's top: 6 px lower than it was, room for the flame under the eye */
static uint8_t cn_h[NT], cn_s[NT], cn_n[NT];    /* a candle: its flame's rows (0: out), shape, frames to its next shape */
static int32_t ey_k = 4, ey_dx, ey_dy, ey_tx, ey_ty, ey_bl, ey_doze;   /* the eye: lids, iris, its target, the blink's
                                                 * frame (0: none), dozing */
static uint32_t an_rng = 0x2545F491u, an_e[NT], an_avg, an_n, an_sound_t, an_blink_t, an_next, an_drift_t;
static int32_t ey_look = -1;                    /* (V3.0) the track the eye looks at (-1: none: its own animation) .. */
static uint32_t ey_look_end, ey_sel;            /* .. until this time (~2 s after the last change); the track selected when last looked */
static uint8_t ey_lv[NT], ey_ok;                /* (the tracks' VOLUMEs when last looked; a first look taken) */
static void ey_watch(int home)                  /* (V3.0) the eye looks at the track you work on: a track's VOLUME changed (KNOB 1, a MIDI-learned CC) or the selected track did: on HOME
                                                 * (the EYE theme's), its pupil goes to that track's candle (ui_home_frame) for ~2 s after the last change. Seen from the values (the
                                                 * main loop's, nothing in the audio): kept up to date on every page, so what was changed elsewhere is no news on HOME; a project or
                                                 * a slot coming in changes several VOLUMEs at once: no hand's doing */
{
    uint32_t t, n = 0, who = 0;
    int32_t look = -1;
    for (t = 0; t < NT; t++) {
        int32_t v = clamp(trk[t].level, 0, 127);
        if (ey_ok && v != (int32_t)ey_lv[t]) n++, who = t;
        ey_lv[t] = (uint8_t)v;
    }
    if (ey_ok && n == 1u) look = (int32_t)who;
    else if (ey_ok && !n && sel != ey_sel) look = (int32_t)(sel & 3u);
    ey_ok = 1, ey_sel = sel;
    if (look < 0 || !home) return;
    ey_look = look, ey_look_end = fm1_ms + 2000u;
    if (ey_doze) ey_doze = 0, ey_bl = 1;        /* (as a note does: it wakes, with a blink) */
    an_sound_t = fm1_ms;
}
static uint32_t an_rnd(uint32_t n)
{
    an_rng ^= an_rng << 13, an_rng ^= an_rng >> 17, an_rng ^= an_rng << 5;
    return an_rng % n;
}
static uint16_t sk_col(uint32_t i)              /* a star's colour now: D or M; sparkling, M, L, M */
{
    uint32_t p = sk_ph[i];
    return !p ? (sk_b[i] ? UI_M : UI_D) : p >= 4u && p <= 9u ? UI_L : UI_M;
}
static void sk_add(int32_t x, int32_t y, uint32_t ring)   /* a web's cell (once; a ring's is M), or a star (ring 2 | b:
                                                 * none on a web's cell or the eye) */
{
    uint32_t i;
    if (x < 0 || x > 78 || y < 0 || y > 43) return;
    if ((ring & 2u) && x >= 25 && x <= 54 && y >= 3 && y <= 18) return;   /* (the eye: 80 .. 160, 39 .. 79 px) */
    for (i = 0; i < sk_n; i++)
        if (sk_x[i] == x && sk_y[i] == y) {
            if (!(ring & 2u)) sk_b[i] |= (uint8_t)ring;
            return;
        }
    ring &= 1u;
    if (sk_n >= NWEB) return;
    sk_x[sk_n] = (uint8_t)x, sk_y[sk_n] = (uint8_t)y, sk_b[sk_n] = (uint8_t)ring, sk_ph[sk_n] = 0, sk_n++;
}
static void sk_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t ring)   /* (Bresenham) */
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sx = x1 > x0 ? 1 : -1, sy = y1 > y0 ? 1 : -1,
            e = dx + dy, e2;
    for (;;) {
        sk_add(x0, y0, ring);
        if (x0 == x1 && y0 == y1) return;
        e2 = 2 * e;
        if (e2 >= dy) e += dy, x0 += sx;
        if (e2 <= dx) e += dx, y0 += sy;
    }
}
static void sk_init(void)                       /* (V2) the webs: in each top corner five threads out from it, four
                                                 * rings across them, sagging towards the corner between threads (each web ~150 cells) */
{
    static const int8_t TH[5][2] = {{18, 0}, {17, 7}, {13, 13}, {7, 17}, {0, 18}};   /* (0, 22.5 .. 90 degrees) */
    static const int8_t WEB_R[3] = {6, 11, 16};
    int32_t c, k, r;
    sk_n = 0;
    for (c = 0; c < 2; c++) {
        int32_t ox = c ? 78 : 0, sx = c ? -1 : 1;
        for (k = 0; k < 5; k++) sk_line(ox, 0, ox + sx * TH[k][0], TH[k][1], 0);
        for (r = 0; r < 3; r++)
            for (k = 0; k < 4; k++) {
                int32_t x0 = TH[k][0] * WEB_R[r] / 18, y0 = TH[k][1] * WEB_R[r] / 18;
                int32_t x1 = TH[k + 1][0] * WEB_R[r] / 18, y1 = TH[k + 1][1] * WEB_R[r] / 18;
                int32_t mx = (x0 + x1) * 9 / 20, my = (y0 + y1) * 9 / 20;   /* (the sag: the middle a tenth in) */
                sk_line(ox + sx * x0, y0, ox + sx * mx, my, 1);
                sk_line(ox + sx * mx, my, ox + sx * x1, y1, 1);
            }
    }
    sk_nw = sk_n;
    ui_rnd_s = 7;                               /* (the stars as 1.0 had them: the concepts' random, seed 7) */
    for (k = 0; k < (int32_t)NSTAR; k++) {
        int32_t x = (int32_t)ui_rnd(79), y = (int32_t)ui_rnd(44);
        sk_add(x, y, 2u | (ui_rnd(100) >= 65u));
    }
    sk_ok = 1;
}
static void ui_flame(int32_t x, int32_t y, int32_t n, uint32_t s)   /* (V2) a flame n rows tall (1 .. CN_ROWS) on the
                                                 * wick (columns 2, 3 of 6 from x, as the flame was), its lowest row at
                                                 * y: a drop, widest low down, its tip leaning with the shape s (0
                                                 * straight, 1 right, 2 left); the edge the accent, the inside light */
{
    static const char *const W[CN_ROWS] = {"2", "12", "122", "1242", "12442", "112442", "1124442", "11224442",
                                           "112244442", "1112244442"};   /* (each row's width, from the tip) */
    int32_t i, c, w, c0;
    for (i = 0; i < n; i++) {
        w = W[n - 1][i] - '0';
        c0 = (6 - w) / 2;
        if (w == 1) c0 = s == 1u ? 3 + (i == 0 && n > 5) : s == 2u ? 1 : 2;   /* (the tip) */
        for (c = 0; c < w; c++)
            ui_rect(x + (c0 + c) * 3, y - (n - 1 - i) * 3, 3, 3,
                    ui_col((w > 2 && c && c < w - 1) || (w == 2 && !c && i == n - 1 && n > 2) ? 'l' : 'a'));
    }
}
static void pic_home(void)                      /* Main: the webs, the stars, the eye, a candle a track */
{
    static const char *const BODY[9] = {"...m..", ".wlll.", ".wlll.", ".llll.", ".llll.", "lllll.", ".llll.", ".llll.",
                                        "dddddd"};
    uint32_t i;
    int32_t t;
    if (!sk_ok) sk_init();
    for (i = 0; i < sk_n; i++) ui_rect(sk_x[i] * 3, 27 + sk_y[i] * 3, 3, 3, sk_col(i));
    ui_eye(80, 39, ey_k, ey_dx, ey_dy);
    for (t = 0; t < (int32_t)NT; t++) {         /* four candles, 27 px apart, centred */
        int32_t x = 43 + t * 45, y = CN_Y, h = cn_h[t];
        char lab[2] = {(char)('1' + t), 0};
        if (!ui_in(x, y + 12 - 3 * CN_ROWS, 18, 3 * CN_ROWS + 43)) continue;
        if (h) ui_flame(x, y + 9, h, cn_s[t] % 3u);   /* (V2: out, the wick alone) */
        ui_sprite(x, y + 12, 3, BODY, 9);
        ui_text(x + 5, y + 43, lab, 1, UI_M);
    }
}
static void ui_pic_draw(void);
static void ui_home_part(int32_t x, int32_t y, int32_t w, int32_t h) { ui_regionp(x, y, w, h, UI_K, ui_th->pic); }
static void ui_home_frame(int draw)             /* a frame of HOME's picture (draw: what changed, drawn) */
{
    static const int8_t BLINK[6] = {4, 2, 0, 0, 2, 3};   /* (a blink's lids, a frame each) */
    uint32_t pk[NT], l = vis_lr[0], r = vis_lr[1], loud, t, i, sum = 0, n = 0, sound;
    int32_t k, dx, dy;
    an_n++;
    for (t = 0; t < NT; t++) pk[t] = vis_pk[t], vis_pk[t] = 0;
    vis_lr[0] = vis_lr[1] = 0;
    loud = (l > r ? l : r) >> 7;                /* (0 .. 256: the output's peak, full scale) */
    loud = loud > 256u ? 256u : loud;
    for (i = 0; i < nlat && i < NV; i++) sum += lat_note[i], n++;
    sound = loud > 2u || n;
    if (!sk_ok) sk_init();

    for (t = 0; t < NT; t++) {                  /* the candles (V2: the track's sound after its LEVEL, as MIXER 1's) */
        static const uint8_t ROW[CN_ROWS] = {3, 5, 8, 12, 18, 27, 40, 60, 90, 135};   /* (a row lit from: ~-38 ..
                                                 * -5.6 dB of full) */
        uint32_t e = pk[t] / 96u, h, s = cn_s[t];
        e = e > 256u ? 256u : e;
        e = trk_quiet >> t & 1u ? 0u : e * (uint32_t)clamp(trk[t].level, 0, 127) / 127u;
        an_e[t] = e >= an_e[t] ? e : an_e[t] - (an_e[t] * 67u + 255u) / 256u;   /* (up at once, down ~2.6 dB a frame:
                                                 * from full to out ~0.8 s) */
        for (h = 0; h < CN_ROWS && an_e[t] >= ROW[h]; h++)
            ;
        if (h) {                                /* (lit: the dance; a new shape, at uneven times) */
            if (!an_rnd(3) && h < CN_ROWS) h++;
            else if (!an_rnd(4) && h > 1u) h--;
            if (!cn_n[t] || !--cn_n[t]) s = (s + 1u + an_rnd(2)) % 3u, cn_n[t] = (uint8_t)(1u + an_rnd(3));
        }
        if (h != cn_h[t] || (s != cn_s[t] && h > 1u)) {   /* (shapes differ from 2 rows up) */
            cn_h[t] = (uint8_t)h, cn_s[t] = (uint8_t)s;
            if (draw) ui_home_part(43 + (int32_t)t * 45, CN_Y + 12 - 3 * CN_ROWS, 18, 3 * CN_ROWS);
        }
        cn_s[t] = (uint8_t)s;
    }

    for (i = 0; i < sk_n; i++)                  /* the webs: the sparkling cells on; new ones (louder: more) */
        if (sk_ph[i]) {
            uint16_t c = sk_col(i);
            sk_ph[i] = sk_ph[i] >= 12u ? 0u : (uint8_t)(sk_ph[i] + 1u);
            if (draw && sk_col(i) != c) ui_home_part(sk_x[i] * 3, 27 + sk_y[i] * 3, 3, 3);
        }
    for (t = 0; t < 1u + loud / 96u; t++)       /* (the webs, the stars each as often as 1.0's stars) */
        for (k = 0; k < 2; k++)
            if (an_rnd(64) < 3u + loud / 12u) {
                i = k ? sk_nw + an_rnd(sk_n - sk_nw) : an_rnd(sk_nw);
                if (!sk_ph[i]) sk_ph[i] = 1;
            }

    if (sound) {                                /* the eye: awake (the first sound: a blink), or dozing */
        if (ey_doze) ey_doze = 0, ey_bl = 1;
        an_sound_t = fm1_ms;
    } else if (fm1_ms - an_sound_t > 4000u)
        ey_doze = 1;
    if (!ey_doze) {
        ey_tx = l + r > 64u ? ((int32_t)r - (int32_t)l) * 3 / (int32_t)(l + r) : 0;   /* (the balance: -3 .. 3) */
        ey_ty = !n ? 0 : sum / n >= 72u ? -1 : sum / n < 50u ? 1 : 0;   /* (high notes up, low down) */
        if (loud > 48u && loud > 3u * an_avg + 24u && fm1_ms - an_blink_t > 600u) ey_bl = 1;   /* (a sudden hit) */
    } else if (fm1_ms >= an_drift_t) {          /* (dozing: somewhere else now and then) */
        ey_tx = (int32_t)an_rnd(5) - 2, ey_ty = (int32_t)an_rnd(2);
        an_drift_t = fm1_ms + 1200u + an_rnd(1500);
    }
    if (ey_look >= 0) {                         /* (V3.0) looking at a track's candle (T1 far left .. T4 far right, a little down), a cell at a time as ever;
                                                 * after the time the targets above are the eye's own again, and the iris goes back to them the same way */
        static const int8_t LOOK_X[NT] = {-3, -1, 1, 3};
        if ((int32_t)(ey_look_end - fm1_ms) > 0) ey_tx = LOOK_X[ey_look & 3], ey_ty = 1;
        else ey_look = -1;
    }
    an_avg = (an_avg * 7u + loud) / 8u;
    if (!ey_bl && fm1_ms >= an_next) ey_bl = 1; /* (now and then) */
    if (ey_bl) {
        if (ey_bl == 1) an_next = fm1_ms + 2500u + an_rnd(5000);
        an_blink_t = fm1_ms;
        k = ey_bl < 6 ? BLINK[ey_bl] : ey_doze ? 2 : 4;
        ey_bl = ey_bl >= 6 ? 0 : ey_bl + 1;
    } else
        k = ey_doze ? (ey_k > 2 && !(an_n % 9u) ? ey_k - 1 : ey_k < 2 ? ey_k + 1 : ey_k) : ey_k < 4 ? ey_k + 1 : 4;   /* (dozing:
                                                 * the lids down slowly) */
    dx = ey_dx, dy = ey_dy;
    if (!(an_n % (ey_doze ? 5u : 2u))) {        /* (the iris: a cell at a time) */
        dx += ey_tx > dx ? 1 : ey_tx < dx ? -1 : 0;
        dy += ey_ty > dy ? 1 : ey_ty < dy ? -1 : 0;
    }
    if (k != ey_k || dx != ey_dx || dy != ey_dy) {
        ey_k = k, ey_dx = dx, ey_dy = dy;
        if (draw) ui_home_part(80, 39, 80, 40);
    }
}
static int32_t ui_oct;                          /* (the octave: SEL's keys) */

static int32_t va_saw(int32_t x, int32_t y, int32_t p, int32_t o)   /* EditVA's saw */
{
    int32_t ph = (x + o) % p, v = 26 - ph * 23 / p;
    return y == v || (ph == 0 && y >= 3 && y <= 26);
}
static int32_t va_sqr(int32_t x, int32_t y, int32_t p, int32_t o)
{
    int32_t ph = (x + o) % p, v = ph < p / 2 ? 4 : 25;
    return y == v || ((ph == 0 || ph == p / 2) && y >= 4 && y <= 25);
}
static void pic_va(void)                        /* EditVA: the waveform of WAVE (SUPERSAW: three detuned saws) */
{
    const volatile int32_t *p = trk[sel].p[ENG_VA];
    int32_t x, y, w = p[0], dt = clamp(p[1], 0, 127) / 16;
    ui_caption(w == WAVE_SUPER ? "SUPERSAW X7" : w == WAVE_SQR ? "SQUARE X2" : "SAW X2", 0);
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            uint16_t c = 0;
            if (y == 29 && !(x & 1)) c = UI_D;
            if (w == WAVE_SUPER) {
                if (va_saw(x, y, 19, 11)) c = UI_D;
                if (va_saw(x, y, 17, 5)) c = UI_M;
                if (va_saw(x, y, 18, 0)) c = UI_L;
            } else if (w == WAVE_SQR) {
                if (va_sqr(x, y, 18 + dt, 3)) c = UI_M;
                if (va_sqr(x, y, 18, 0)) c = UI_L;
            } else {
                if (va_saw(x, y, 18 + dt, 3)) c = UI_M;
                if (va_saw(x, y, 18, 0)) c = UI_L;
            }
            if (c) ui_cell(x, y, c);
        }
}

/* EditFM: an algorithm's operators as wired (FM6_ALG, the core's own table): a modulator a dark block above what it
 * modulates (a line to each), a carrier an accent frame on the OUT line, the operator sel (-1: none) light / filled,
 * the feedback a hook on the operator it comes into */
static void fm_wiring(uint32_t alg, uint8_t *tg, uint32_t *car, int32_t *fbin, int32_t *fbout)
{
    uint32_t bus[3] = {0, 0, 0}, k, j;
    *car = 0, *fbin = *fbout = -1;
    for (k = 0; k < 6u; k++) {                  /* (the sixth first, as the core runs them) */
        uint32_t f = FM6_ALG[alg & 31u][k], o = 5u - k, ib = f >> 4 & 3u, ob = f & 3u;
        tg[o] = 0;
        if (ib)
            for (j = 0; j < 6u; j++)
                if (bus[ib] >> j & 1u) tg[j] |= (uint8_t)(1u << o);   /* (j modulates o) */
        if (f & FM6_FBIN) *fbin = (int32_t)o;
        if (f & FM6_FBOUT) *fbout = (int32_t)o;
        if (ob) bus[ob] = (f & FM6_OADD ? bus[ob] : 0u) | 1u << o;
        else *car |= 1u << o;
    }
}
static int32_t fm_slot;
static void fm_place(const uint8_t *tg, int32_t *x2, uint32_t o)   /* operator o and what it is the first target of:
                                                 * their columns (x2: half columns) */
{
    uint32_t j;
    int32_t lo = 999, hi = -1;
    for (j = 0; j < 6u; j++) {
        uint32_t first = 0;
        while (first < 6u && !(tg[j] >> first & 1u)) first++;
        if (first != o || x2[j] >= 0) continue;
        fm_place(tg, x2, j);
        lo = x2[j] < lo ? x2[j] : lo, hi = x2[j] > hi ? x2[j] : hi;
    }
    x2[o] = hi < 0 ? 2 * fm_slot++ : (lo + hi) / 2;
}
static int32_t fm_layout(uint32_t alg, uint8_t *tg, uint32_t *car, int32_t *fbin, int32_t *fbout, int32_t *x2, int32_t *dep)   /* the operators' places: x2 (half
                                                 * columns), dep (the rows above the carriers); -> the columns */
{
    uint32_t o, j, r;
    fm_wiring(alg, tg, car, fbin, fbout);
    for (o = 0; o < 6u; o++) x2[o] = -1, dep[o] = 0;
    for (r = 0; r < 6u; r++)                    /* (a modulator a row above the highest it modulates) */
        for (o = 0; o < 6u; o++)
            for (j = 0; j < 6u; j++)
                if (tg[o] >> j & 1u && dep[j] + 1 > dep[o]) dep[o] = dep[j] + 1;
    fm_slot = 0;
    for (o = 0; o < 6u; o++)
        if (*car >> o & 1u) fm_place(tg, x2, o);
    for (o = 0; o < 6u; o++) {                  /* (one over several: between them) */
        int32_t a = 999, b = -1, n = 0;
        for (j = 0; j < 6u; j++)
            if (tg[o] >> j & 1u) a = x2[j] < a ? x2[j] : a, b = x2[j] > b ? x2[j] : b, n++;
        if (n > 1) x2[o] = (a + b) / 2;
        if (x2[o] < 0) x2[o] = 2 * fm_slot++;
    }
    return fm_slot ? fm_slot : 1;
}
static void fm_algo_draw(uint32_t alg, int32_t sel_op)
{
    uint8_t tg[6];
    uint32_t car, o, j;
    int32_t fbin, fbout, x2[6], dep[6], w, bw, lo = 999, hi = -1;
    w = 216 / fm_layout(alg, tg, &car, &fbin, &fbout, x2, dep), bw = w - 6 < 28 ? w - 6 : 28;
#define FMX(o) (PX0 + w / 2 + x2[o] * w / 2)
#define FMY(o) (106 - dep[o] * 22)
    for (o = 0; o < 6u; o++)                    /* the lines: down, across, down */
        for (j = 0; j < 6u; j++)
            if (tg[o] >> j & 1u) {
                int32_t xa = FMX(o), xb = FMX(j), ym = FMY(j) - 4, xl = xa < xb ? xa : xb;
                ui_rect(xa - 1, FMY(o) + 14, 2, ym - FMY(o) - 14, UI_M);
                ui_rect(xl - 1, ym, (xa > xb ? xa - xb : xb - xa) + 2, 2, UI_M);
                ui_rect(xb - 1, ym, 2, 4, UI_M);
            }
    for (o = 0; o < 6u; o++) {
        int32_t x = FMX(o) - bw / 2, y = FMY(o), c = (int32_t)(car >> o & 1u), s = (int32_t)o == sel_op;
        char n[2] = {(char)('1' + o), 0};
        if (c) {
            lo = FMX(o) < lo ? FMX(o) : lo, hi = FMX(o) > hi ? FMX(o) : hi;
            ui_rect(FMX(o) - 1, y + 14, 2, 8, UI_L);
            ui_rect(x, y, bw, 14, ui_acc);
            if (!s) ui_rect(x + 2, y + 2, bw - 4, 10, UI_K);
        } else
            ui_rect(x, y, bw, 14, s ? UI_L : UI_D);
        ui_text(FMX(o) - 4, y + 3, n, 1, s ? UI_K : c ? ui_acc : UI_L);
        if ((int32_t)o == fbin) {               /* (the feedback: a hook on its right) */
            ui_rect(x + bw, y + 6, 4, 2, UI_M);
            ui_rect(x + bw + 2, y - 4, 2, 10, UI_M);
            ui_rect(FMX(o), y - 4, x + bw + 4 - FMX(o), 2, UI_M);
            ui_rect(FMX(o), y - 4, 2, 4, UI_M);
        }
    }
    ui_rect(lo - 1, 128, hi - lo + 2, 2, UI_L); /* OUT */
    ui_text(120 - 12, 133, "OUT", 1, UI_M);
    ui_rect(PX0, 150, 7, 7, UI_D);              /* (the key) */
    ui_text(PX0 + 11, 149, "MODULATOR", 1, UI_M);
    ui_rect(PX0 + 100, 150, 7, 7, ui_acc), ui_rect(PX0 + 102, 152, 3, 3, UI_K);
    ui_text(PX0 + 111, 149, "CARRIER", 1, UI_M);
#undef FMX
#undef FMY
}
static void fm_algo_caption(const char *r)
{
    char s[24];
    put_u(put_s(s, "ALGORITHM "), (uint32_t)clamp(trk[sel].fm_alg, 0, 31) + 1u);
    ui_caption(s, r);
}
static void pic_fmalgo(void)                    /* EditFM (FM ALGO): the track's algorithm, the operator OP selects */
{
    uint8_t tg[6];
    uint32_t car;
    int32_t fbin, fbout;
    char s[24], *e;
    fm_wiring((uint32_t)clamp(trk[sel].fm_alg, 0, 31), tg, &car, &fbin, &fbout);
    if (!trk[sel].fm_fb || fbin < 0) put_s(s, "NO FB");
    else {
        e = put_u(put_s(s, "FB "), (uint32_t)clamp(trk[sel].fm_fb, 0, 7));   /* ("FB 3 ON OP6", "FB 3 OP4>OP6") */
        if (fbout >= 0 && fbout != fbin) e = put_s(put_u(put_s(e, " OP"), (uint32_t)fbout + 1u), ">OP");
        else e = put_s(e, " ON OP");
        put_u(e, (uint32_t)fbin + 1u);
    }
    fm_algo_caption(s);
    fm_algo_draw((uint32_t)clamp(trk[sel].fm_alg, 0, 31), clamp(fm_op, 0, 5));
}
static void pic_fmop(void)                      /* EditFM (FM OP): the operator's envelope (ATTACK, DECAY; the rest the
                                                 * PATCH's), scaled by LEVEL; its ratio */
{
    const uint8_t *op = FM_PATCH[clamp(trk[sel].p[ENG_FM][0], 0, FM_NPATCH - 1)] + (5u - (uint32_t)clamp(fm_op, 0, 5)) * FP_OP;
    const volatile int32_t *f = trk[sel].fmo[clamp(fm_op, 0, 5)];
    uint8_t tg[6];
    uint32_t car;
    int32_t fbin, fbout, lv = clamp(f[FO_LEVEL], 0, 99), wa = 2 + clamp(f[FO_ATK], 0, 99) * 16 / 99;
    int32_t wd = 2 + clamp(f[FO_DEC], 0, 99) * 14 / 99, wr = 2 + (99 - op[FP_R1 + 3] % 100) * 12 / 99, ws = 53 - wa - wd - wr;
    int32_t y1 = 28 - op[FP_L1] % 100 * 25 * lv / 9801, y2 = 28 - op[FP_L1 + 2] % 100 * 25 * lv / 9801;
    int32_t y4 = 28 - op[FP_L1 + 3] % 100 * 25 * lv / 9801, x, y, ev[55];
    char s[24];
    fm_wiring((uint32_t)clamp(trk[sel].fm_alg, 0, 31), tg, &car, &fbin, &fbout);
    fm_ratio_text(put_s(put_u(put_s(s, "OP "), (uint32_t)clamp(fm_op, 0, 5) + 1u), " RATIO "), (uint32_t)clamp(fm_op, 0, 5));
    ui_caption(s, car >> clamp(fm_op, 0, 5) & 1u ? "CARRIER" : "MODULATOR");
    for (x = 0; x <= 54; x++) {                 /* (the level a column: 28 none, 3 full) */
        if (x <= wa) ev[x] = 28 - (28 - y1) * x / wa;
        else if (x <= wa + wd) ev[x] = y1 + (y2 - y1) * (x - wa) / wd;
        else if (x <= wa + wd + ws) ev[x] = y2;
        else ev[x] = y2 + (y4 - y2) * (x - wa - wd - ws) / wr;
        ev[x] = clamp(ev[x], 3, 28);
    }
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            int32_t n = x < 53 ? ev[x + 1] : ev[x], a = ev[x] < n ? ev[x] : n, b = ev[x] < n ? n : ev[x];
            uint16_t c = 0;
            if (y > ev[x] && y <= 28 && !((x + y) & 1)) c = UI_D;
            if (y >= a && y <= b) c = UI_L;
            if (y == 29 && !(x & 1)) c = UI_D;
            if (c) ui_cell(x, y, c);
        }
    ui_cell(wa - 1, y1, ui_acc), ui_cell(wa, y1, ui_acc);
}
static void pic_fm(void)                        /* EditFM (SOUND): the track's algorithm as wired, the PATCH it is from */
{
    uint32_t pt = (uint32_t)clamp(trk[sel].p[ENG_FM][0], 0, FM_NPATCH - 1);
    fm_algo_caption(FM_PATCH_NAME[pt]);
    fm_algo_draw((uint32_t)clamp(trk[sel].fm_alg, 0, 31), -1);
}
static uint8_t smp_pk[SMP_SLOTS][54];           /* a slot's peaks, a column of the picture each (0..13) */
static const uint8_t *smp_pk_data[SMP_SLOTS];
static uint32_t smp_pk_n[SMP_SLOTS];
static void smp_peaks(uint32_t slot)            /* (decoded once a slot, when it is first shown) */
{
    const smp_slot_t *s = &smp[slot];
    uint32_t i, col = 0, per;
    int32_t pred = 0, idx = 0, pk = 0;
    if (smp_pk_data[slot] == s->data && smp_pk_n[slot] == s->n) return;
    per = s->n / 54u + 1u;
    for (i = 0; i < s->n && col < 54u; i++) {
        int32_t y = ima_dec(s->data, i, &pred, &idx);
        y = y < 0 ? -y : y;
        pk = y > pk ? y : pk;
        if ((i + 1u) % per == 0u) {
            smp_pk[slot][col++] = (uint8_t)((pk * 13 + 16383) >> 15);
            pk = 0;
        }
    }
    while (col < 54u) smp_pk[slot][col++] = (uint8_t)((pk * 13 + 16383) >> 15), pk = 0;
    smp_pk_data[slot] = s->data;
    smp_pk_n[slot] = s->n;
}
static void pic_sample(void)                    /* the slot's sample, the loop (START, LENGTH) marked */
{
    const volatile int32_t *p = trk[sel].p[ENG_SAMPLE];
    uint32_t slot = sp_slot(p);
    sp_loop_t L;
    char s[32], r[12];
    int32_t x, y, x0, x1;
    put_u(put_s(s, "SLOT "), slot + 1u);
    if (!smp[slot].ready) {
        put_s(s + ui_len(s), smp[slot].state == SS_SCAN ? " / CHECKING" : " / EMPTY");
        ui_caption(s, 0);
        ui_text(120 - 4 * 5, 96, "EMPTY", 1, UI_M);
        return;
    }
    if (smp[slot].name[0]) put_s(put_s(s + ui_len(s), " / "), smp[slot].name);
    sp_loop(p, &L);
    x = (int32_t)(L.len * 100u / 22050u);
    put_s(put_s(put_x10(r, (uint32_t)(x + 5) / 10u), " S"), L.rev ? " REV" : "");
    ui_caption(s, r);
    smp_peaks(slot);
    x0 = (int32_t)((uint64_t)L.l0 * 54u / smp[slot].n);
    x1 = (int32_t)((uint64_t)(L.l0 + L.len) * 54u / smp[slot].n);
    for (x = 0; x < 54; x++) {
        int32_t a = smp_pk[slot][x] ? smp_pk[slot][x] : 1, in = x >= x0 && x <= x1;
        for (y = 0; y < 30; y++) {
            int32_t dy = y - 15 < 0 ? 15 - y : y - 15;
            if (dy <= a) ui_cell(x, y, dy == a ? (in ? UI_L : UI_M) : (in ? UI_M : UI_D));
        }
    }
    for (y = 0; y < 30; y++) {                  /* the loop's ends */
        ui_cell(x0, y, ui_acc);
        ui_cell(x1 > 53 ? 53 : x1, y, ui_acc);
    }
}

static void pic_voice(void)                     /* a mouth singing VOWEL: A open, E wide, I narrow, O round, U small;
                                                 * (V2) two fangs from its upper lip, the longer the more it is open */
{
    static const int8_t RX[5] = {14, 17, 18, 9, 6}, RY[5] = {10, 6, 3, 10, 6};
    const volatile int32_t *p = trk[sel].p[ENG_VOICE];
    int32_t v = clamp(p[0], 0, 127) * 4 * 256 / 127, i = v >> 8, f = v & 255, x, y, rx, ry, sh = clamp(p[1], 0, 24) - 12;
    char s[24], t[12];
    if (i >= 4) i = 3, f = 256;
    rx = (RX[i] * (256 - f) + RX[i + 1] * f) / 256 + sh / 4;
    ry = (RY[i] * (256 - f) + RY[i + 1] * f) / 256;
    formant_text(p, 0, t);
    put_s(put_s(s, "VOWEL "), t);
    formant_text(p, 1, t);
    {
        char r[16];
        put_s(put_s(r, "SHIFT "), t);
        ui_caption(s, r);
    }
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            int32_t dx = x - 27, dy = y - 15, o = (dx * dx) * (ry + 3) * (ry + 3) + (dy * dy) * (rx + 3) * (rx + 3),
                    oo = (rx + 3) * (rx + 3) * (ry + 3) * (ry + 3), n = (dx * dx) * ry * ry + (dy * dy) * rx * rx,
                    nn = rx * rx * ry * ry;
            int32_t fd = dx < 0 ? -dx : dx, fx = rx / 2 > 2 ? rx / 2 : 2, fl = ry * 2 / 3;   /* (a fang: at +-fx,
                                                 * fl cells long, a cell narrower its last third) */
            int32_t fang = fd >= fx - 1 && fd <= fx + 1 && dy < 0 && dy <= -ry + fl - (fd != fx ? fl / 3 : 0);
            if (o <= oo) ui_cell(x, y, n <= nn ? (fang ? UI_W : dy > ry / 2 && dy * 3 > ry && n * 4 <= nn * 3 ? ui_acc : UI_K) :
                                 UI_L);
        }
}

static void pic_wheel(void)                     /* the nine drawbars of the registration (PERC: its bar's tip) */
{
    static const char FOOT[9] = {'M', 'M', 'L', 'L', 'D', 'L', 'D', 'D', 'L'};   /* brown, white, black as greys */
    const volatile int32_t *p = trk[sel].p[ENG_WHEEL];
    uint32_t reg = (uint32_t)clamp(p[0], 0, 15), perc = (uint32_t)clamp(p[1], 0, 6), k;
    int32_t pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : -1, y;
    ui_caption(N_DRW_REG[reg], perc ? N_DRW_PERC[perc] : "PERC OFF");
    for (k = 0; k < 9u; k++) {
        int32_t lv = DRW_REG[reg][k] - '0', x = 5 + (int32_t)k * 5;
        uint16_t c = FOOT[k] == 'M' ? UI_M : FOOT[k] == 'L' ? UI_L : UI_D;
        if (perc && k == 8u) lv = 0;            /* (PERC on: the 1' bar is off) */
        ui_rect(PX0 + x * 4, PY0, 16, 2, UI_D);
        for (y = 0; y < lv * 3; y++)
            ui_rect(PX0 + x * 4 + 2, PY0 + 2 + y * 4, 12, 4, c);
        ui_rect(PX0 + x * 4, PY0 + 2 + lv * 12, 16, 6, (int32_t)k == pk ? ui_acc : c);
    }
}

static void pic_phys(void)                      /* the model's body: a bar, a string (and its sympathetic ones), a drum */
{
    const volatile int32_t *p = trk[sel].p[ENG_PHYS];
    uint32_t md = phys_model(p);
    int32_t x, y, st = clamp(p[1], 0, 127), bw = clamp(p[3], 0, 127);
    char r[16];
    phys_text(p, 3, r);
    ui_caption(N_PHYS_MODEL[md], r);
    if (md == PM_MODAL) {                       /* a bar on two cords (its nodes), struck or bowed at its end */
        for (x = 6; x < 48; x++)
            for (y = 12; y < 18; y++) ui_cell(x, y, y == 12 ? UI_L : UI_M);
        for (x = 0; x < 3; x++) ui_cell(15 + x * (12 + st / 32), 19, UI_D);   /* (STRUCTURE spreads the partials) */
        ui_cell(15, 9, UI_D), ui_cell(15, 10, UI_D), ui_cell(15, 11, UI_D);
        ui_cell(38, 9, UI_D), ui_cell(38, 10, UI_D), ui_cell(38, 11, UI_D);
        ui_cell(47, bw ? 15 : 21, ui_acc), ui_cell(48, bw ? 15 : 22, ui_acc);
    } else if (md == PM_MEMB) {                 /* a drum head and its rings */
        for (y = 0; y < 30; y++)
            for (x = 0; x < 54; x++) {
                int32_t dx = x - 27, dy = (y - 15) * 2, d = dx * dx + dy * dy;
                if (d <= 22 * 22) ui_cell(x, y, d >= 20 * 20 ? UI_L : (d >= 11 * 11 && d < 13 * 13) || d < 4 * 4 ? UI_M : UI_D);
            }
        ui_cell(27 + st / 16, 15, ui_acc);
    } else {                                    /* a string, its swing (and SYMPATH's three strings below) */
        for (x = 4; x < 50; x++) {
            int32_t a = (sine_i((uint32_t)(x - 4) * 46684427u) * (2 + bw / 32)) >> 15;   /* (half a sine over 46) */
            ui_cell(x, 12 - (a < 0 ? -a : a), UI_L);
            ui_cell(x, 12, UI_D);
        }
        ui_cell(4, 11, UI_M), ui_cell(4, 12, UI_M), ui_cell(4, 13, UI_M);
        ui_cell(49, 11, UI_M), ui_cell(49, 12, UI_M), ui_cell(49, 13, UI_M);
        ui_cell(4 + 46 * clamp(st, 0, 127) / 254, 14, ui_acc);
        if (md == PM_SYMP)
            for (y = 0; y < 3; y++)
                for (x = 8; x < 46; x++) ui_cell(x, 20 + y * 3, UI_M);
    }
}

static void pic_phase(void)                     /* the bent waveform of WAVE at DCW (WAVE2: the next cycle, darker) */
{
    const volatile int32_t *p = trk[sel].p[ENG_PHASE];
    uint32_t w1 = (uint32_t)clamp(p[0], 0, 7), w2 = (uint32_t)clamp(p[1], 0, 8), dcw;
    int32_t x, y0 = -1, c;
    pd_t b;
    char s[24], t[8];
    dcw = ((uint32_t)clamp(p[2], 0, 127) * 65535u / 127u * 56000u) >> 16;
    phase_text(p, 0, t);
    put_s(put_s(s, "WAVE "), t);
    {
        char r[20], u[8];
        phase_text(p, 1, u);
        put_s(put_s(r, "WAVE2 "), u);
        ui_caption(s, r);
    }
    for (c = 0; c < 2; c++) {                   /* two cycles: WAVE, then WAVE2 (or WAVE again) */
        pd_setup(&b, c && w2 ? w2 - 1u : w1, dcw);
        for (x = 0; x < 27; x++) {
            int32_t yy = 15 - pd_wave(&b, (uint32_t)x * 65535u / 26u) * 13 / 32767, a = y0 < 0 ? yy : y0, z;
            for (z = a < yy ? a : yy; z <= (a < yy ? yy : a); z++) ui_cell(c * 27 + x, z, c ? UI_M : UI_L);
            y0 = yy;
        }
        ui_cell(c * 27 + (int32_t)(b.x * 26u / 65535u), 29, ui_acc);   /* the bend's point */
    }
}

static void pic_pdline(void)                    /* (V2) LINE 2: line 1 (light) beside line 2 (mid: its WAVE, DCW), how
                                                 * they meet */
{
    const volatile int32_t *p = trk[sel].p[ENG_PHASE];
    int32_t x, c, y0, w2 = clamp(trk[sel].pd_wav, 0, 8), d2 = clamp(trk[sel].pd_dcw, 0, 127);
    pd_t b;
    ui_caption("LINE 1", "LINE 2");
    for (c = 0; c < 2; c++) {
        pd_setup(&b, c && w2 ? (uint32_t)w2 - 1u : (uint32_t)clamp(p[0], 0, 7), pd_dcw(c && d2 ? d2 : p[2]));
        for (y0 = -1, x = 0; x < 26; x++) {
            int32_t yy = 11 - pd_wave(&b, (uint32_t)x * 65535u / 25u) * 9 / 32767, a = y0 < 0 ? yy : y0, z;
            for (z = a < yy ? a : yy; z <= (a < yy ? yy : a); z++) ui_cell(c * 28 + x, z, c ? UI_M : UI_L);
            y0 = yy;
        }
    }
    ui_text(PX0 + 4, PY0 + 96, trk[sel].pd_ring ? "RING  1 X 2" : p[3] || trk[sel].pd_noise || w2 || d2 ? "MIX  1 + 2" :
            "LINE 1 ALONE", 1,
            trk[sel].pd_ring ? ui_acc : UI_M);
    ui_text(PX0 + 124, PY0 + 96, trk[sel].pd_noise ? "NOISE ON" : "NOISE OFF", 1, trk[sel].pd_noise ? ui_acc : UI_M);
}

static void pic_pdenv(void)                     /* (V2) PHASE ENV: the two envelopes, DCW (light: up from the floor),
                                                 * PITCH (mid: up or down from the middle; 24 ST: all the way), each
                                                 * over ~1.2 s */
{
    int32_t c, x, y0;
    ui_caption("DCW", "PITCH");
    for (c = 0; c < 2; c++) {
        int32_t d = c ? clamp(trk[sel].pd_pe, -64, 63) : clamp(trk[sel].pd_de, 0, 127);
        uint32_t k = env_k(10u * pow2_q16(clamp(c ? trk[sel].pd_pd : trk[sel].pd_dd, 0, 127) * 15)), l = 65536u, j;
        int32_t base = c ? 11 : 20, span = c ? clamp(9 * d / 24, -9, 9) : 18 * d / 127;
        for (y0 = -1, x = 0; x < 26; x++) {
            int32_t yy = base - (int32_t)(((int64_t)span * l) >> 16), a = y0 < 0 ? yy : y0, z;
            for (z = a < yy ? a : yy; z <= (a < yy ? yy : a); z++) ui_cell(c * 28 + x, z, c ? UI_M : UI_L);
            y0 = yy;
            for (j = 0; j < 64u; j++) l -= (uint32_t)mulq16((int32_t)l, k);   /* (a column: 64 control steps, ~46 ms) */
        }
    }
    ui_text(PX0 + 4, PY0 + 96, trk[sel].pd_de ? "DCW ENV ON" : "DCW ENV OFF", 1, trk[sel].pd_de ? ui_acc : UI_M);
    ui_text(PX0 + 124, PY0 + 96, trk[sel].pd_pe ? "PITCH ON" : "PITCH OFF", 1, trk[sel].pd_pe ? ui_acc : UI_M);
}

static void pic_source(void)                    /* the seven sources, the track's in the accent; LATCH */
{
    int32_t i, e = (int32_t)sel_eng();
    ui_caption("SOURCE", 0);
    for (i = 0; i < (int32_t)NENG; i++) {
        int32_t y = 44 + i * 16;
        if (i == e) ui_rect(PX0, y - 3, 108, 14, UI_D);
        ui_text(PX0 + 4, y, i == e ? ">" : " ", 1, ui_acc);
        ui_text(PX0 + 16, y, ENGINES[i]->name, 1, i == e ? ui_acc : UI_M);
    }
    ui_text(140, 60, "LATCH", 1, UI_M);
    ui_rect(140, 74, 64, 24, trk[sel].latch ? ui_acc : UI_D);
    ui_text(140 + (trk[sel].latch ? 16 : 8), 78, trk[sel].latch ? "ON" : "OFF", 2, trk[sel].latch ? UI_K : UI_L);
    {                                           /* (V2) GLIDE */
        char g[12];
        ui_text(140, 140, "GLIDE", 1, UI_M);
        if (trk[sel].glide) ui_time(g, 10u * pow2_q16(clamp(trk[sel].glide, 0, 127) * 12)); else put_s(g, "OFF");
        ui_text(140, 152, g, 1, trk[sel].glide ? UI_L : UI_M);
    }
    if (e == ENG_VOICE) {                       /* (V2) VOICE's TYPE: one singer, or a choir a note */
        ui_text(140, 112, "TYPE", 1, UI_M);
        ui_text(140, 126, VT_NAME[clamp(trk[sel].vty, 0, NVT - 1)], 1, trk[sel].vty ? ui_acc : UI_L);
    }
}

static void pic_env(void)                       /* Env: the shape of the track's ATTACK, DECAY, SUSTAIN, RELEASE */
{
    const volatile int32_t *e = trk[sel].env;
    int32_t wa = 2 + clamp(e[0], 0, 127) * 18 / 127, wd = 2 + clamp(e[1], 0, 127) * 12 / 127;
    int32_t wr = 2 + clamp(e[3], 0, 127) * 14 / 127, ws = 53 - wa - wd - wr, ys = 28 - clamp(e[2], 0, 127) * 25 / 127;
    int32_t x, y, ev[55];
    for (x = 0; x <= 54; x++) {                 /* the level a column (28: 0, 3: full) */
        if (x <= wa) ev[x] = 28 - 25 * x / wa;
        else if (x <= wa + wd) ev[x] = 3 + (ys - 3) * (x - wa) / wd;
        else if (x <= wa + wd + ws) ev[x] = ys;
        else ev[x] = ys + (28 - ys) * (x - wa - wd - ws) / wr;
        if (ev[x] > 28) ev[x] = 28;
    }
    ui_text(PX0 + (wa / 2) * 4, 31, "A", 1, UI_M);
    ui_text(PX0 + (wa + wd / 2) * 4, 31, "D", 1, UI_M);
    ui_text(PX0 + (wa + wd + ws / 2) * 4, 31, "S", 1, UI_M);
    ui_text(PX0 + (wa + wd + ws + wr / 2) * 4, 31, "R", 1, UI_M);
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            int32_t n = x < 53 ? ev[x + 1] : ev[x], lo = ev[x] < n ? ev[x] : n, hi = ev[x] < n ? n : ev[x];
            uint16_t c = 0;
            if (y > ev[x] && y <= 28 && !((x + y) & 1)) c = UI_D;
            if (y >= lo && y <= hi) c = UI_L;
            if (y == 29 && !(x & 1)) c = UI_D;
            if (c) ui_cell(x, y, c);
        }
    ui_cell(wa - 1, 3, ui_acc), ui_cell(wa, 3, ui_acc), ui_cell(wa - 1, 4, ui_acc), ui_cell(wa, 4, ui_acc);
}

/* (V2) MIXER 1's LEVEL meter: each track's sound now (its peak, as HOME's candles, after its LEVEL: up at once, down
 * over ~0.3 s; muted: none), its colour the LEVEL set (mid .. white); a frame every UI_ANIM_MS, the selected track's
 * segments drawn when they moved */
static uint8_t mx_h[NT];                        /* each track's level now: cells lit, 0 .. 8 */
static uint32_t mx_e[NT];
#define MXT_X0 3                                /* MIXER 1's tiles: the first's corner, a tile's size, from one to the */
#define MXT_Y0 26                               /* next (three a row, two rows: MX_'s order) */
#define MXT_W 76
#define MXT_H 104
#define MXT_DX 79
#define MXT_DY 107
static uint16_t mx_col(int32_t lv)              /* LEVEL 0 .. 127: UI_M .. UI_W (the theme's ramp) */
{
    int32_t a = clamp(lv, 0, 127);
    const uint8_t *p = ui_pal->ma, *q = ui_pal->mb;
    return RGB(p[0] + (q[0] - p[0]) * a / 127, p[1] + (q[1] - p[1]) * a / 127, p[2] + (q[2] - p[2]) * a / 127);
}
static void ui_pic_draw(void);
static int ui_meter_step(uint32_t t)            /* track t's meter, a frame: its part of the mix since the last (vis_tk: after LEVEL,
                                                 * PAN, its filter, TAPE and DRIVE sends), up at once, down over ~0.3 s; 1 if the cells lit
                                                 * moved (shared by MIXER 1's LEVEL and LEVELS) */
{
    uint32_t e, h;
    e = vis_tk[t], vis_tk[t] = 0;
    e = e > 65535u ? 65535u : trk_quiet >> t & 1u ? 0u : e;
    mx_e[t] = e >= mx_e[t] ? e : mx_e[t] - (mx_e[t] + 5u) / 6u;
    for (h = 0; h < 8u && mx_e[t] >= UI_METER_FROM[h]; h++)
        ;
    if (h == mx_h[t]) return 0;
    mx_h[t] = (uint8_t)h;
    return 1;
}
static void bp_meter_region(uint32_t t);        /* (brutalp.c: where a meter moved, BRUTAL's) */
static void bp_dot_region(uint32_t col);        /* (.. and the LFO's dot) */
static void bp_sys2_region(void);               /* (.. and SYSTEM 2's rows) */
static void ui_mix_frame(int draw)              /* a frame of MIXER 1's LEVEL columns (draw: what moved, drawn) */
{
    uint32_t t;
    for (t = 0; t < NT; t++)
        if (ui_meter_step(t) && draw && t == sel) {
            if (ui_th->bfin && ui_th->native()) bp_meter_region(t);
            else ui_regionp(MXT_X0 + 6, MXT_Y0 + 28, 63, 30, UI_K, ui_th->pic);
        }
}
/* (V3.0) LEVELS: a track's column is two halves side by side, the LEVEL set on the left, the sound now on the right (this
 * meter); a frame every UI_ANIM_MS redraws only the meters that moved */
#define LV_X(t) (PX0 + (int32_t)(t) * 54 + 7)   /* the left half; the meter is LV_DX on, each LV_W wide */
#define LV_DX 24
#define LV_W 20
#define LV_Y(j) (132 - (int32_t)(j) * 9)        /* segment j's top; 7 high */
static void ui_levels_frame(int draw)
{
    uint32_t t;
    for (t = 0; t < NT; t++)
        if (ui_meter_step(t) && draw) {
            if (ui_th->bfin && ui_th->native()) bp_meter_region(t);
            else ui_regionp(LV_X(t) + LV_DX, LV_Y(7) - 1, LV_W, 9 * 8, UI_K, ui_th->pic);
        }
}
/* (V2) MIXER 1: the whole page six tiles as the knobs' slabs (no slabs under them), LEVEL DELAY REVERB over TAPE
 * GRAIN DRIVE, the selected track's: the name, 8 segments, the value; the one SELECT picks outlined in the accent, its
 * segments and value too. LEVEL's segments: the sound now (ui_mix_frame; the top two in the accent, the rest in
 * LEVEL's colour), a notch under them where LEVEL is set */
static void pic_mix1(void)
{
    static const char *const LAB[MX_N] = {"LEVEL", "DELAY", "REVERB", "TAPE", "GRAIN", "DRIVE"};
    uint32_t i;
    int32_t j;
    for (i = 0; i < MX_N; i++) {
        int32_t x = MXT_X0 + (int32_t)(i % 3u) * MXT_DX, y = MXT_Y0 + (int32_t)(i / 3u) * MXT_DY;
        int32_t v = clamp(*mx_tile(sel, i), 0, 127), on = (int32_t)i == mx_sq, f = i == MX_LEVEL ? mx_h[sel] : (v * 8 + 63) / 127;
        int32_t dry = i != MX_LEVEL && trk[sel].fx <= 0;   /* (rc9: FX 0 on HOME: the sends do nothing; dim, "FX0") */
        uint16_t fc = dry ? UI_M : on ? ui_acc : UI_L, lc = mx_col(v);
        char s[4];
        ui_rect(x, y, MXT_W, MXT_H, on ? ui_acc : UI_D);
        if (on) ui_rect(x + 2, y + 2, MXT_W - 4, MXT_H - 4, UI_D);
        ui_text(x + 6, y + 8, LAB[i], 1, UI_L);
        for (j = 0; j < 8; j++)
            ui_rect(x + 6 + j * 8, y + 28, 7, 30, j >= f ? UI_K : i != MX_LEVEL ? fc : on || j >= 6 ? ui_acc : lc);
        if (i == MX_LEVEL) ui_rect(x + 6 + v * 60 / 127, y + 60, 3, 5, fc);
        ui_3(s, ui_pc(v));
        if (dry) put_s(s, "FX0");
        ui_text(x + 6, y + 76, s, 2, dry ? ui_acc : fc);
    }
}
static void pic_levels(void)                   /* (V3.0) LEVELS: each track's column in two halves: the LEVEL set (white, a muted
                                                 * track's dim) and the sound now (the live meter, coloured by height) */
{
    int32_t t, j;
    ui_caption("LEVELS", 0);
    for (t = 0; t < (int32_t)NT; t++) {
        int32_t f = (clamp(trk[t].level, 0, 127) * 8 + 63) / 127;
        char lab[3] = {'T', (char)('1' + t), 0};
        for (j = 0; j < 8; j++) {
            ui_rect(LV_X(t), LV_Y(j), LV_W, 7, j >= f ? UI_D : trk_quiet >> t & 1u ? UI_M : UI_L);
            ui_rect(LV_X(t) + LV_DX, LV_Y(j), LV_W, 7, j >= mx_h[t] ? UI_D : ui_meter_col(j));
        }
        ui_text(LV_X(t) + 14, 145, lab, 1, UI_L);
    }
}
static void pic_mix(void)                       /* FxTrack: the four tracks' columns, PAN, the filter's TYPE and POS */
{
    int32_t t, j;
    if (page == PG_MIX1) { pic_mix1(); return; }
    ui_caption("PAN  FILTER", 0);
    for (t = 0; t < (int32_t)NT; t++) {
        int32_t x0 = PX0 + t * 54 + 4, pp = (clamp(trk[t].pan, 0, 127) * 6 + 63) / 127;
        char lab[3] = {'T', (char)('1' + t), 0};
        for (j = 0; j < 7; j++)
            ui_rect(x0 + j * 7, 64, 6, 20, j == pp ? UI_L : j == 3 ? UI_M : UI_D);
        ui_text(x0 + 16, 100, FT_NAME[clamp(trk[t].ftype, 0, NFTYPE - 1)], 1, UI_L);   /* (V2: its TYPE, POS) */
        ui_text(x0 + 8 + (trk[t].fpos ? 0 : 4), 116, trk[t].fpos ? "POST" : "PRE", 1, UI_M);
        ui_text(x0 + 14, 145, lab, 1, t == (int32_t)sel ? ui_acc : UI_M);
    }
}

static void pic_tape(void)                      /* EditTape: the reels and the tape, its wobble WOW */
{
    static const int16_t SPK[2][3][2] = {{{183, 123}, {107, 141}, {130, 66}}, {{408, 154}, {358, 94}, {435, 81}}};
    static const int8_t RC[2][2] = {{14, 11}, {40, 11}};
    int32_t x, y, r, k, amp = (clamp(tf_wow, 0, 127) * 3 + 63) / 127;
    char on[16] = "ON:", *e = on + 3;
    for (k = 0; k < (int32_t)NT; k++)           /* (V2: the tracks on it: their TAPE tile up, and FX) */
        if (trk[k].tap > 0 && trk[k].fx > 0) *e++ = ' ', *e++ = 'T', *e++ = (char)('1' + k), *e = 0;
    ui_caption(e > on + 3 ? on : "OFF: TURN UP A TAPE TILE", 0);
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            uint16_t c = 0;
            for (r = 0; r < 2; r++) {
                int32_t dx = x - RC[r][0], dy = y - RC[r][1], d = dx * dx + dy * dy;
                if (d < 58) c = UI_D;
                if (d >= 58 && d < 88) c = UI_L;
                if (d < 4) c = UI_L;
                for (k = 0; k < 3; k++) {
                    int32_t sx = x * 10 - SPK[r][k][0], sy = y * 10 - SPK[r][k][1];
                    if (sx * sx + sy * sy < 256) c = UI_M;
                }
            }
            if (y == 21 && x >= 14 && x <= 40) c = UI_L;
            if (x >= 6 && x <= 48 && y == 26 + ((sine_i((uint32_t)x * 341782637u) * amp + 16384) >> 15)) c = UI_M;
            if (x >= 25 && x <= 29 && y >= 22 && y <= 24) c = ui_acc;
            if (c) ui_cell(x, y, c);
        }
}

static void pic_grain(void)                     /* EditGrain: the cloud, its grains scattered by SCATTER, DENSITY */
{
    static const uint8_t AMP[54] = {2, 5, 4, 6, 7, 5, 8, 7, 9, 10, 9, 12, 9, 12, 12, 12, 13, 10, 13, 11, 11, 11, 9, 10,
                                    7, 9, 7, 6, 7, 3, 6, 4, 4, 4, 2, 4, 2, 3, 3, 2, 3, 1, 3, 2, 2, 3, 1, 3, 1, 2, 2, 1,
                                    3, 1};
    int32_t x, y, i, n = 8 + clamp(ge_dens, 0, 127) * 30 / 127, sp = 2 + clamp(ge_scat, 0, 127) * 40 / 127;
    char r[12];
    put_s(put_u(r, (pow2_q16(clamp(ge_size, 0, 127) * 8) * 10u + 32768u) >> 16), " MS");
    ui_caption("BUFFER 1.25 S", ge_freeze ? "FREEZE" : r);
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            int32_t dy = y < 15 ? 15 - y : y - 15;
            if (dy <= AMP[x]) ui_cell(x, y, dy == AMP[x] ? UI_M : UI_D);
            if (x == 21) ui_cell(x, y, ui_acc);
        }
    ui_rnd_s = 11;
    for (i = 0; i < n; i++) {
        int32_t gx = 21 + (int32_t)ui_rnd((uint32_t)sp + 1u) - sp / 2, gy = (int32_t)ui_rnd(30);
        if (gx >= 0 && gx < 54) ui_cell(gx, gy, UI_L);
    }
    if (ge_freeze) {
        ui_rect(180, 29, 56, 12, ui_acc);
        ui_text(184, 31, "FREEZE", 1, UI_K);
    }
}

static void pic_delay(void)                     /* Space: the echoes, smaller each time (FEEDBACK), apart by TIME */
{
    static const int8_t SZ[7] = {24, 20, 17, 14, 11, 8, 5};
    int32_t n = 1 + clamp(dl_fb, 0, 127) * 6 / 127, gap = 2 + clamp(dl_time, 0, 127) * 8 / 127, w = 0, i, x;
    char r[12];
    ui_time(r, DL_MS[clamp(dl_time, 0, 127)] << 16);
    ui_caption("DELAY", r);
    for (i = 0; i < n; i++) w += SZ[i] + (i ? gap : 0);
    for (i = 0, x = 120 - w / 2; i < n; x += SZ[i] + gap, i++)
        ui_rect(x, 110 - SZ[i], SZ[i], SZ[i], i < 2 ? UI_L : i < 4 ? UI_M : UI_D);
}
static void pic_space(void)                     /* Space: the reverb's tail, as long as SIZE (INF: it never falls) */
{
    int32_t v = clamp(rv_size, 0, 127), i, j, tl = 2 + v * 14 / 127;
    ui_caption("REVERB", 0);
    for (i = 0; i < 37; i++) {
        int32_t h = v >= RV_INF ? 18 : (int32_t)((18u * pow2_q16(-(i * 192) / tl) + 32768u) >> 16);
        h += (i * 7) % 3 - 1;
        h = h < 1 ? 1 : h > 18 ? 18 : h;
        for (j = 0; j < h; j++)
            ui_rect(9 + i * 6, 156 - (h - j) * 4, 3, 3, j == 0 ? UI_L : j < h / 2 ? UI_M : UI_D);
    }
    if (v >= RV_INF) {
        ui_rect(180, 29, 56, 12, ui_acc);
        ui_text(184, 31, "FREEZE", 1, UI_K);
    }
}
static void pic_master(void)                    /* (V2) Master: the filter's curve, as SPACE's bars: the cutoff where it
                                                 * bends, RESONANCE its peak there; open: flat, "OPEN" */
{
    int32_t c = clamp(mf_cut, 0, 127), r = clamp(mf_res, 0, 127), ty = clamp(mf_type, 0, NFTYPE - 1), i, j;
    int open = ty == FT_LP ? c >= 127 : ty == FT_HP && c <= 0;
    ui_caption(FT_NAME[ty], MP_NAME[clamp(mf_pos, 0, NMPOS - 1)]);
    for (i = 0; i < 37; i++) {
        int32_t f = i * 127 / 36, d = ty == FT_HP ? c - f : f - c, h;
        if (ty == FT_BP) d = d < 0 ? -d : d;
        h = open ? 14 : d <= 0 ? 14 : 14 - d * 3 / 8;   /* (~-12 dB an octave past the cutoff) */
        if (!open && d > -5 && d < 5) h += r * 5 / 127 * (5 - (d < 0 ? -d : d)) / 5;   /* (the peak) */
        h = h < 1 ? 1 : h > 18 ? 18 : h;
        for (j = 0; j < h; j++)
            ui_rect(9 + i * 6, 156 - (h - j) * 4, 3, 3, j == 0 ? UI_L : j < h / 2 ? UI_M : UI_D);
    }
    if (open) {
        ui_rect(196, 44, 40, 12, ui_acc);
        ui_text(200, 46, "OPEN", 1, UI_K);
    }
}
static void pic_drive(void)                     /* (V2) Drive: a sine through it (AMOUNT, TYPE, TONE left out), the clean
                                                 * one dim behind it; AMOUNT 0: "OFF". (V3.0) A line under it says what is heard: the
                                                 * tracks whose DRIVE send is up, or why nothing is (AMOUNT 0, MIX 0, no send up) */
{
    static const int16_t SIN37[37] = {0, 5690, 11207, 16384, 21063, 25102, 28378, 30792, 32270, 32767, 32270, 30792,
                                      28378, 25102, 21063, 16384, 11207, 5690, 0, -5690, -11207, -16384, -21063, -25102,
                                      -28378, -30792, -32270, -32767, -32270, -30792, -28378, -25102, -21063, -16384,
                                      -11207, -5690, 0};
    uint32_t ty = (uint32_t)clamp(dr_type, 0, NDTYPE - 1);
    int32_t a = clamp(dr_amt, 0, 127), g = dr_gain(ty, a), lv = dr_level(ty, a), i;
    char r[8];
    ui_3(r, ui_pc(a));
    ui_caption(DT_NAME[ty], a ? r : "OFF");
    for (i = 0; i < 37; i++) {
        int32_t x = SIN37[i] * 3 / 4, y = a ? (dr_shape(ty, (x * g) >> 8) * lv) >> 12 : x;
        ui_rect(9 + i * 6, 98 - x * 40 / 32768, 3, 3, UI_D);
        ui_rect(9 + i * 6, 98 - y * 40 / 32768, 3, 3, a ? UI_L : UI_M);
    }
    ui_rect(9, 99, 219, 1, UI_D);
    {
        char m[28] = "DRIVEN:", *e = m + 7;
        int32_t k;
        for (k = 0; k < (int32_t)NT; k++)
            if (trk[k].drv > 0 && trk[k].fx > 0) *e++ = ' ', *e++ = 'T', *e++ = (char)('1' + k), *e = 0;
        if (!a) put_s(m, "AMOUNT 0: NO DRIVE HEARD");
        else if (clamp(dr_mix, 0, 127) == 0) put_s(m, "MIX 0: NO DRIVE HEARD");
        else if (e == m + 7) put_s(m, "NO DRIVE SEND UP (MIXER 1)");
        ui_text(9, 146, m, 1, e > m + 7 && a && dr_mix > 0 ? UI_L : UI_M);
    }
}

static void pic_grid(void)                      /* Seq: the 64 steps of the track's pattern, 8 rows of 8 */
{
    static const char DOT[5][6] = {".XXX.", "XXXXX", "XXXXX", "XXXXX", ".XXX."}, BAR[5][6] = {".....", "XXXXX", "XXXXX",
                                                                                              "XXXXX", "....."};
    const seq_trk_t *S = &seq[sel];
    const seq_pat_t *P = &S->pat[clamp(S->cur, 0, SEQ_NPAT - 1)];
    int32_t n = seq_steps(S), cur = clamp(S->cursor, 0, SEQ_N - 1), pos = S->pos, i, j, x, y;
    uint8_t tie[SEQ_N];
    char st[12];
    for (i = 0; i < (int32_t)SEQ_N; i++) tie[i] = 0;
    for (i = 0; i < n; i++)                     /* a note longer than a step: its tie over the next ones */
        if (P->st[i].note)
            for (j = 1; j < clamp(P->st[i].len, 1, SEQ_N) && i + j < n; j++) tie[i + j] = 1;
    for (i = 0; i < (int32_t)SEQ_N; i++) {
        const seq_step_t *s = &P->st[i];
        int32_t dx = 12 + (i & 7) * 16, dy = 32 + (i >> 3) * 16, bar = !s->note && tie[i] && i < n;
        for (y = 0; y < 5; y++)
            for (x = 0; x < 5; x++) {
                uint16_t c;
                if ((bar ? BAR : DOT)[y][x] != 'X') continue;
                if (i == pos && seq_on) c = UI_W;           /* NOW */
                else if (i >= n) c = UI_D;                  /* past STEPS */
                else if (bar) c = UI_L;                     /* a tie */
                else if (!s->note) c = UI_M;                /* OFF */
                else if (s->chance < 100) c = (x + y) & 1 ? UI_L : UI_M;   /* CHANCE */
                else if (s->ratchet > 1) c = x == 2 ? UI_K : UI_L;        /* RATCHET */
                else c = s->chord ? ui_acc : UI_L;          /* NOTE (a chord step: CHORD) */
                ui_rect(dx + x * 2, dy + y * 2, 2, 2, c);
            }
        if (s->lmask && s->note && i < n) ui_rect(dx + 11, dy + 4, 2, 2, UI_W);   /* (a step with locks: a mark) */
        if (i == cur) {                         /* the cursor: a ring */
            ui_rect(dx - 2, dy - 2, 14, 1, UI_W), ui_rect(dx - 2, dy + 11, 14, 1, UI_W);
            ui_rect(dx - 2, dy - 2, 1, 14, UI_W), ui_rect(dx + 11, dy - 2, 1, 14, UI_W);
        }
    }
    ui_text(148, 32, "STEP", 1, UI_M);          /* the right panel: STEP, PLAYING, BPM, STEPS, CHORD (later), the legend */
    st[0] = (char)('0' + (cur + 1) / 10), st[1] = (char)('0' + (cur + 1) % 10), st[2] = 0;
    ui_text(148, 41, st, 2, UI_L);
    ui_text(148, 61, "PLAYING", 1, UI_M);
    if (pos >= 0 && seq_on) put_u(put_s(put_u(st, (uint32_t)pos + 1u), "/"), (uint32_t)n);
    else put_u(put_s(st, "-/"), (uint32_t)n);
    ui_text(148, 71, st, 1, UI_L);
    tempo_text(st, "BPM ");
    ui_text(148, 83, st, 1, UI_L);
    put_u(put_s(st, "STEPS "), (uint32_t)n);
    ui_text(148, 93, st, 1, UI_L);
    if (P->st[cur].note && P->st[cur].chord) {   /* the selected step's chord: a chord step's own, "CHORD Cm7" */
        chord_name_tv(sel, P->st[cur].chord & 15, (uint32_t)P->st[cur].note, st);
        if (ui_len(st) <= 5) ui_text(196, 105, st, 1, ui_acc), ui_text(148, 105, "CHORD", 1, UI_M);
        else ui_text(148, 105, st, 1, ui_acc);
    } else if (!trk[sel].chord) ui_text(148, 105, "CHORD OFF", 1, UI_M);   /* (a note step: the track's chord mode) */
    else if (!P->st[cur].note) ui_text(148, 105, "CHORD -", 1, UI_M);
    else {
        chord_name(sel, (uint32_t)P->st[cur].note, st);
        if (ui_len(st) <= 5) ui_text(196, 105, st, 1, ui_acc), ui_text(148, 105, "CHORD", 1, UI_M);
        else ui_text(148, 105, st, 1, ui_acc);
    }
    {
        static const char *const LEG[4] = {"NOTE", "CHORD", "CHANCE", "NOW"};
        const uint16_t LC[5] = {UI_L, ui_acc, UI_M, UI_W, UI_D};
        for (i = 0; i < 5; i++) {
            ui_rect(148, 118 + i * 9, 5, 5, LC[i]);
            if (i < 4) ui_text(157, 117 + i * 9, LEG[i], 1, UI_M);
            else {
                put_u(put_s(st, "OFF >"), (uint32_t)n);
                ui_text(157, 117 + i * 9, st, 1, UI_M);
            }
        }
    }
}
static void pic_pattern(void)                   /* SeqSet: the patterns (A; B .. D: song mode, later), the settings */
{
    static const char *const ROW[4] = {"STEPS", "DIVISION", "SWING", "PLAY MODE"};
    const seq_trk_t *S = &seq[sel];
    int32_t i;
    char v[12];
    ui_caption("PATTERNS", 0);
    for (i = 0; i < 4; i++) {
        int32_t x = PX0 + i * 55;
        char nm[2] = {(char)('A' + i), 0};
        if (!i) {                               /* A: the one there is, playing or not */
            ui_rect(x, 40, 51, 32, ui_acc);
            ui_text(x + 18, 43, nm, 2, UI_K);
            if (seq_on) put_s(v, "PLAY");
            else put_s(put_u(v, (uint32_t)seq_steps(S)), "ST");
            ui_text(x + 26 - 4 * ui_len(v), 61, v, 1, UI_K);
        } else {
            ui_rect(x, 40, 51, 32, UI_D);
            ui_text(x + 18, 43, nm, 2, UI_M);
            ui_text(x + 6, 61, "EMPTY", 1, UI_M);
        }
    }
    for (i = 0; i < 4; i++) {
        int32_t y = 77 + i * 20;
        ui_rect(PX0, y, 216, 17, UI_D);
        ui_text(PX0 + 6, y + 5, ROW[i], 1, UI_L);
        if (i == 0) put_u(v, (uint32_t)seq_steps(S));
        else if (i == 1) put_s(v, SEQ_DIV_NAME[clamp(S->div, 0, 7)]);
        else if (i == 2) ui_3(v, ui_pc(S->swing));
        else put_s(v, SEQ_MODE_NAME[clamp(S->mode, 0, SEQ_NMODE - 1)]);
        ui_text(PX0 + 210 - 8 * ui_len(v), y + 5, v, 1, UI_L);
    }
}

static void pic_sel(void)                       /* Scale: the keys (the scale's light, the chord's in the accent), the
                                                 * chord of the note last played (none: ROOT's first) and its name */
{
    static const int8_t WI[12] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6};   /* (from F: a white key's place) */
    uint32_t base = KEY0 + (uint32_t)(12 * ui_oct), r, n, i, k, lit = 0;
    uint8_t ns[CH_MAX];
    char l[32], rg[12], *e;
    int32_t x;
    r = ch_last >= (int32_t)base && ch_last < (int32_t)base + 27 ? (uint32_t)ch_last :
        base + (uint32_t)(sc_rt(sel) + 12 - (int32_t)(base % 12u)) % 12u;
    n = chord_notes(sel, r, ns);
    for (i = 0; i < n; i++)
        if (ns[i] >= base && ns[i] < base + 27u) lit |= 1u << (ns[i] - base);
    e = put_s(put_s(l, SC_NOTE[sc_rt(sel)]), " ");   /* (V3.0: SOLO: the selected track's own scale) */
    put_s(e, SC_NAME[sc_st(sel)]);
    ui_note(put_s(ui_note(rg, base), "-"), base + 26u);   /* (the keys' range: "F3-G5") */
    ui_caption(l, rg);
    for (k = 0; k < 27u; k++)                   /* the white keys, then the black ones over them */
        if (WI[k % 12u] >= 0) {
            x = 12 + ((int32_t)(k / 12u) * 7 + WI[k % 12u]) * 27 / 2;
            ui_rect(x, 42, 12, 72, lit >> k & 1u ? ui_acc : sc_in_t(sel, (int32_t)(base + k)) ? UI_L : UI_M);
        }
    for (k = 0; k < 27u; k++)
        if (WI[k % 12u] < 0) {
            x = 12 + (((int32_t)(k / 12u) * 7 + WI[(k - 1u) % 12u] + 1) * 27 - 10) / 2;
            ui_rect(x, 42, 9, 43, UI_K);
            ui_rect(x + 1, 42, 7, 42, lit >> k & 1u ? ui_acc : sc_in_t(sel, (int32_t)(base + k)) ? UI_M : UI_D);
        }
    chord_name(sel, r, l);
    x = ui_text(12, 124, l, 2, trk[sel].chord ? ui_acc : UI_M) + 8;
    if (!trk[sel].chord) put_s(l, "OFF: HOLD SEL");
    else {
        for (i = 0, k = 1; i < n; i++) k &= (uint32_t)sc_in_t(sel, ns[i]);   /* (all of them in the scale: IN KEY) */
        put_s(put_s(put_u(l, n), n == 1u ? " NOTE" : " NOTES"), k && sc_st(sel) > 0 ? " IN KEY" : "");
    }
    if (x + 8 * ui_len(l) > 228) {              /* (a long name: the short of it) */
        if (trk[sel].chord) put_s(put_u(l, n), " NOTES");
        else put_s(l, "OFF");
    }
    ui_text(x, 128, l, 1, UI_M);
    ui_rect(12, 147, 6, 6, UI_L), ui_text(22, 146, "IN SCALE", 1, UI_M);
    ui_rect(98, 147, 6, 6, ui_acc), ui_text(108, 146, "CHORD", 1, UI_M);
}

static void pic_arp(void)                       /* Arp: what it holds, its steps (13 at most) as bars, their height
                                                 * the note, the step playing in the accent */
{
    const arp_t *A = &arp[sel];
    uint8_t p[ARP_PN];
    uint32_t oct = (uint32_t)clamp(trk[sel].arp_oct, 1, 4), n, i, k, ids = 0, un = 0, lo = 127, hi = 0, from = 0, cnt;
    int32_t now = A->last, chord = clamp(trk[sel].arp_mode, 0, NARPMODE - 1) == ARP_CHORD, x, y;
    char l[48], *e;
    n = arp_pattern(sel, p, oct);
    cnt = A->n < ARP_N ? A->n : ARP_N;
    for (i = 0; i < cnt; i++) {                 /* the keys it holds (one: its name; its chord's, chord mode on), the
                                                 * notes (each once) */
        for (k = 0; k < i && A->id[k] != A->id[i]; k++)
            ;
        ids += k == i;
        for (k = 0; k < i && A->note[k] != A->note[i]; k++)
            ;
        un += k == i;
    }
    e = put_s(l, "HELD: ");
    if (!trk[sel].arp) e = put_s(e, "ARP OFF");
    else if (!ids) e = put_s(e, "-");
    else if (ids == 1u) e = trk[sel].chord ? chord_name(sel, A->root[0], e) : ui_note(e, A->root[0]);
    else e = put_s(put_u(e, un), " NOTES");
    put_s(put_u(put_s(e, " / "), oct), oct == 1u ? " OCTAVE" : " OCTAVES");
    ui_caption(l, 0);
    if (!trk[sel].arp || !n) {
        const char *m = trk[sel].arp ? "PLAY KEYS" : "HOLD ARP: ON";
        ui_text(120 - 4 * ui_len(m), 96, m, 1, UI_M);
        return;
    }
    if (chord) n = oct;                         /* (CHORD: a step an octave, all its notes) */
    for (i = 0; i < n; i++) {
        uint32_t v = chord ? i : p[i];
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    if (now >= (int32_t)n) now = -1;
    if (n > 13u && now > 6) from = (uint32_t)now - 6u < n - 13u ? (uint32_t)now - 6u : n - 13u;
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54; x++) {
            uint32_t st = from + (uint32_t)x / 4u, v, lv, top;
            uint16_t c = 0;
            if (y == 29 && !(x & 1)) c = UI_D;
            if (st < n && st < from + 13u && x % 4 < 3) {
                v = chord ? st : p[st];
                lv = hi > lo ? (v - lo) * 7u / (hi - lo) : 3u;
                top = 26u - lv * 3u - 2u;
                if ((uint32_t)y >= top && (uint32_t)y <= top + 2u) c = (int32_t)st == now ? ui_acc : UI_L;
                else if ((uint32_t)y > top + 2u && y < 29 && (int32_t)st == now) c = UI_D;
                else if (chord && (uint32_t)y > top + 2u && y < 29) c = UI_M;   /* (a chord: a full column) */
            }
            if (c) ui_cell(x, y, c);
        }
}

static uint32_t lfo_dot(void) { return (uint32_t)(((uint64_t)lfo_ph[sel] * 54u) >> 32); }   /* the dot's column */
static int32_t lfo_val(uint32_t sh, uint32_t x)  /* the picture's SHAPE at column x (0..53, a cycle): its value (Q15) */
{
    static const int16_t R[7] = {9000, -20000, 26000, -6000, 15000, -28000, 9000};   /* (RANDOM, DRIFT: an example) */
    int32_t v;
    if (sh == LS_RND) v = R[x / 9u];
    else if (sh == LS_DRIFT) v = lfo_shape(LS_DRIFT, (x % 9u) * 477218588u, R[x / 9u], R[x / 9u + 1u]);
    else v = lfo_shape(sh, x * 79536431u, 0, 0);   /* (2^32 / 54) */
    return v;
}
static int32_t lfo_row(uint32_t sh, uint32_t x) { return 15 - lfo_val(sh, x) * 11 / 32767; }   /* .. its row */
static void pic_lfo(void)                       /* Lfo: a cycle of SHAPE, the dot where the LFO is (at its rate), a
                                                 * cycle's time */
{
    uint32_t sh = (uint32_t)clamp(trk[sel].lfo_shape, 0, NLFOSHAPE - 1), dx = lfo_dot(), x;
    uint32_t ms = 3932160000u / lfo_hz_q16(trk[sel].lfo_rate);
    int32_t y, row[54];
    uint16_t lc = trk[sel].lfo_depth > 0 ? UI_L : UI_M;   /* (DEPTH 0: the shape dim) */
    char l[32];
    lfo_rate_text(put_s(l, ms >= 995u ? "1 CYCLE = " : ""), trk[sel].lfo_rate, " ");
    put_s(l + ui_len(l), " / FREE");
    ui_caption(l, 0);
    for (x = 0; x < 54u; x++) row[x] = lfo_row(sh, x);
    for (y = 0; y < 30; y++)
        for (x = 0; x < 54u; x++) {
            int32_t n = row[x < 53u ? x + 1u : x], lo = row[x] < n ? row[x] : n, hi = row[x] < n ? n : row[x];
            int32_t mx = 5 * (int32_t)x - 248, my = 5 * y - 20;
            uint16_t c = 0;
            if (y == 15 && x % 3u == 0u) c = UI_D;
            if (y >= lo && y <= hi) c = lc;
            if (((int32_t)x - 48) * ((int32_t)x - 48) + (y - 5) * (y - 5) <= 10 && mx * mx + my * my > 200) c = UI_L;
            if ((x == dx || x == dx + 1u) && y >= row[dx] - 1 && y <= row[dx]) c = ui_acc;   /* the dot */
            if (c) ui_cell((int32_t)x, y, c);
        }
}

static void song_cell(int32_t c, int32_t r, const char *t, uint16_t bg, uint16_t fg)   /* Song: a cell of the grid */
{
    int32_t x = 35 + c * 39, y = 31 + r * 21;
    if (bg) ui_rect(x, y, 36, 18, bg);
    ui_text(x + 18 - 4 * ui_len(t), y + 5, t, 1, fg);
}
static void pic_song(void)                      /* Song: five of the chain's steps (the one playing in the accent), a
                                                 * lane a track (its slot's letter; no notes in it: -), the REPEATS
                                                 * (playing: left / of) */
{
    int32_t cur = song_cur(), len = (int32_t)song_length(), from = clamp(cur - 2, 0, SONG_N - 5), c, r;
    char b[8];
    for (r = 0; r < 4; r++) {
        b[0] = 'T', b[1] = (char)('1' + r), b[2] = 0;
        ui_text(10, 31 + (r + 1) * 21 + 5, b, 1, UI_M);
    }
    ui_text(10, 31 + 5 * 21 + 5, "REP", 1, UI_M);
    for (c = 0; c < 5; c++) {
        int32_t i = from + c, on = i == cur, p = song_pat[i];
        put_u(b, (uint32_t)i + 1u);
        song_cell(c, 0, b, 0, on ? ui_acc : i <= len ? UI_M : UI_D);
        if (i > len) continue;
        if (i == len) { song_cell(c, 5, "END", 0, UI_M); continue; }
        for (r = 0; r < 4; r++) {
            int has = slot_has((uint32_t)p, (uint32_t)r);
            b[0] = has ? (char)('A' + p) : '-', b[1] = 0;
            song_cell(c, r + 1, b, !has ? UI_K : on ? ui_acc : UI_D, !has ? UI_M : on ? UI_K : UI_L);
        }
        if (i == song_at && song_rec != 2u) put_u(put_s(put_u(b, song_left), "/"), (uint32_t)clamp(song_rep[i], 1, 16));
        else put_u(put_s(b, "X"), (uint32_t)clamp(song_rep[i], 1, 16));
        song_cell(c, 5, b, 0, on ? ui_acc : UI_M);
    }
}

static uint32_t gen_fl;                         /* (V2) GENERATE's tiles flashing (bit t: a note played ~0.12 s ago) */
static uint32_t gen_flash(void)                 /* main loop: the tiles' flashes now (from gen_hit, the audio's) */
{
    static uint8_t seen[NT];
    static uint32_t until[NT];
    uint32_t t, f = 0;
    for (t = 0; t < NT; t++) {
        if (gen_hit[t] != seen[t]) seen[t] = gen_hit[t], until[t] = fm1_ms + 120u;
        f |= (uint32_t)((int32_t)(until[t] - fm1_ms) > 0) << t;
    }
    return gen_fl = f;
}
static void pic_perform(void)                   /* FxLayer: the eight tricks (FX held + the white keys), on in the
                                                 * accent (its mutes: GLO's); (V2) GENERATE's four tracks under them */
{
    static const char *const KEY[8] = {"F3", "G3", "A3", "B3", "C4", "D4", "E4", "F4"};
    static const char *const NM[8][2] = {{"FREEZE", ""}, {"REV", "THROW"}, {"ECHO", "THROW"}, {"TAPE", "STOP"},
                                         {"REVER-", "SE"}, {"FILTER", "DOWN"}, {"FILTER", "UP"}, {"STUT-", "TER"}};
    int32_t i;
    for (i = 0; i < 8; i++) {
        int32_t x = 12 + (i & 3) * 55, y = 31 + (i >> 2) * 42;
        int on = i ? (int)(pf_held >> (i - 1) & 1u) : (int)(ge_freeze & 1u);
        ui_rect(x, y, 51, 38, on ? ui_acc : UI_D);
        ui_text(x + 3, y + 3, KEY[i], 1, on ? UI_K : UI_M);
        ui_text(x + 2, y + 18, NM[i][0], 1, on ? UI_K : UI_L);
        ui_text(x + 2, y + 28, NM[i][1], 1, on ? UI_K : UI_L);
    }
    for (i = 0; i < (int32_t)NT; i++) {         /* (V2) GENERATE, a tile a track (its black key's): on in the accent,
                                                 * its MODE, its range, a square flashing as it plays a note */
        int32_t x = 12 + i * 55, y = 117;
        int on = (int)(gen_on >> i & 1u);
        char r[12];
        ui_rect(x, y, 51, 44, on ? ui_acc : UI_D);
        put_u(put_s(r, "T"), (uint32_t)i + 1u);
        ui_text(x + 3, y + 3, r, 1, on ? UI_K : UI_M);
        ui_rect(x + 41, y + 3, 7, 7, gen_fl >> i & 1u ? UI_W : UI_K);
        ui_text(x + 3, y + 17, GM_NAME[gen_md[i] % NGM], 1, on ? UI_K : UI_L);
        ui_note(put_s(ui_note(r, gen_low((uint32_t)i)), "-"), gen_high((uint32_t)i));
        ui_text(x + 3, y + 31, r, 1, on ? UI_K : UI_M);
    }
}

static void ui_row(int32_t i, int sel_row, const char *l, const char *r, uint16_t lc)   /* Save: a row of the list */
{
    int32_t y = 31 + i * 21;
    ui_rect(PX0, y, 216, 18, sel_row ? UI_L : UI_D);
    ui_text(PX0 + 6, y + 5, l, 1, sel_row ? UI_K : lc);
    ui_text(PX0 + 210 - 8 * ui_len(r), y + 5, r, 1, sel_row ? UI_K : UI_M);
}
static void pic_sounds(void)                    /* Save: the sound slots (TYPE's list), the selected one light */
{
    int32_t list[SND_N], n = 0, i, at = -1, from;
    for (i = 0; i < (int32_t)SND_N; i++)
        if (sv_shown((uint32_t)i)) {
            if (i == sv_slot) at = n;
            list[n++] = i;
        }
    if (!n) { ui_text(120 - 4 * 9, 96, "NO SOUNDS", 1, UI_M); return; }
    from = clamp((at < 0 ? 0 : at) - 1, 0, n > 6 ? n - 6 : 0);
    for (i = 0; i < 6 && from + i < n; i++) {
        const uint8_t *r = snd_rec((uint32_t)list[from + i]);
        char l[24], *e = ui_3(l, (uint32_t)list[from + i] + 1u);
        *e++ = ' ';
        if (r) snd_name((uint32_t)list[from + i], e); else put_s(e, "---");
        ui_row(i, from + i == at, l, r ? ENGINES[r[3]]->name : "EMPTY", r ? UI_L : UI_M);
    }
}
static void pic_projects(void)                  /* Save: the slots A..D, used or not (the one in use in the accent) */
{
    int32_t i;
    for (i = 0; i < 4; i++) {
        char l[12];
        put_s(l, "SLOT A");
        l[5] = (char)('A' + i);
        ui_row(i, i == (pj_slot & 3), l, seq_recall == i ? "NEXT BAR" : slot_used((uint32_t)i) ? "USED" : "EMPTY",
               i == slot_cur ? ui_acc : slot_used((uint32_t)i) ? UI_L : UI_M);
    }
}

static char *gs_tracks(char *s, uint32_t t0)    /* (V3.0) the tracks a generative slot switches on: "T1 T3", or "ALL OFF" */
{
    uint32_t t, n = 0;
    for (t = 0; t < NT; t++)
        if (gsl_rec[1u + 4u * t0 + t] & 1u) {
            if (n++) s = put_s(s, " ");
            s = put_u(put_s(s, "T"), t + 1u);
        }
    return n ? s : put_s(s, "ALL OFF");
}
static void pic_gensave(void)                   /* (V3.0) SAVE's GENERATE page: the generative slots A..D: the tracks each switches on, or EMPTY */
{
    int32_t i;
    for (i = 0; i < 4; i++) {
        char l[12], v[24];
        put_s(l, "GEN A");
        l[4] = (char)('A' + i);
        if (gs_used((uint32_t)i)) gs_tracks(v, (uint32_t)i); else put_s(v, "EMPTY");
        ui_row(i, i == (gs_slot & 3), l, v, gs_used((uint32_t)i) ? UI_L : UI_M);
    }
}

/* System (halved): COLOUR's four swatches (the chosen one ringed), then a row a setting; SYSTEM 2: MIDI LEARN's links,
 * the newest first */
static void sys_row(int32_t i, const char *l, const char *v)
{
    int32_t y = 74 + i * 17;
    ui_rect(PX0, y, 216, 15, UI_D);
    ui_text(PX0 + 6, y + 4, l, 1, UI_L);
    ui_text(PX0 + 210 - 8 * ui_len(v), y + 4, v, 1, UI_W);
}
static void pic_system(void)
{
    int32_t i;
    char v[24];
    ui_caption("COLOUR (MATCH YOUR FM-1)", 0);
    for (i = 0; i < 4; i++) {
        int32_t x = PX0 + i * 55;
        if (i == (int32_t)set.col) ui_rect(x - 4, 42, 58, 28, UI_W), ui_rect(x - 2, 44, 54, 24, UI_K);
        ui_rect(x, 46, 50, 20, UI_ACCENTS[i]);
        ui_text(x + 2, 55, COL_NAME[i], 1, UI_K);
    }
    sys_row(0, "MIDI CHANNEL", (mch_text(v, set.mch), v));
    tune_text(v, set.tune);
    sys_row(1, "TUNE", v);
    sys_row(2, "SCREEN OFF", SCR_NAME[set.scr % 5u]);
    put_s(put_u(v, set.nlk), set.nlk == 1u ? " LINK" : " LINKS");
    sys_row(3, "MIDI LEARN", v);
    sys_row(4, "SEQ MIDI OUT", set.out ? "ON" : "OFF");
}
static void sys2_cpu(void)                      /* SYSTEM 2's last row: CPU NOW, PEAK (OCT- + OCT+: PEAK to 0) */
{
    char l[16], r[16];
    put_s(put_x10(put_s(l, "CPU NOW "), pct10(cpu_now)), "%");
    put_s(put_x10(put_s(r, "PEAK "), pct10(cpu_peak)), "%");
#ifdef GRIMM_LEVEL_TEST
    put_u(put_s(put_u(put_s(l, "M"), (uint32_t)lt_m), " G"), (uint32_t)lt_g);   /* (a test build: MASTER, its gain; the
                                                 * peaks in and out) */
    put_u(put_s(put_u(put_s(r, "I"), (uint32_t)lt_in), " O"), (uint32_t)lt_out);
#endif
    ui_rect(PX0, 144, 216, 15, UI_D);
    ui_text(PX0 + 6, 148, l, 1, UI_L);
    ui_text(PX0 + 210 - 8 * ui_len(r), 148, r, 1, UI_W);
}
static char *voices_text(char *s)               /* (V3.0) SYSTEM 2's VOICES row: the voices in use of NV ("VOICES 4/6": held, latched, releasing) */
{
    return put_u(put_s(put_u(put_s(s, "VOICES "), voices_used()), "/"), NV);
}
static void sys2_voices(void)                   /* (V3.0) the row over USB REC DROPS's (CPU's rows) */
{
    char l[16];
    voices_text(l);
    ui_rect(PX0, 110, 216, 15, UI_D);
    ui_text(PX0 + 6, 114, l, 1, UI_L);
}
static uint32_t sys2_drops(void)                /* (rc9) the USB recording's dropouts since PEAK was set to 0 */
{
    static uint32_t base, seen;
    if (seen != cpu_reset) seen = cpu_reset, base = usb_drops();
    return usb_drops() - base;
}
static void sys2_usb(void)                      /* (rc9) the row over CPU's: USB REC DROPS (the computer recording the
                                                 * FM-1 over USB: frames repeated or dropped; OCT- + OCT+: to 0 too) */
{
    char r[12];
    put_u(r, sys2_drops());
    ui_rect(PX0, 127, 216, 15, UI_D);
    ui_text(PX0 + 6, 131, "USB REC DROPS", 1, UI_L);
    ui_text(PX0 + 210 - 8 * ui_len(r), 131, r, 1, UI_W);
}
static void pic_sys2(void)
{
    int32_t i, n = set.nlk;
    char l[8], v[24];
    put_s(put_u(v, (uint32_t)n), "/32");
    ui_caption("MIDI LEARN: LINKS", v);
    sys2_cpu();
    sys2_usb();
    sys2_voices();
    if (!n) { ui_text(120 - 4 * 8, 84, "NO LINKS", 1, UI_M); return; }
    for (i = 0; i < 4 && i < n; i++) {         /* (V3.0: four links, the VOICES row under them) */
        int32_t y = 42 + i * 17;
        const uint8_t *L = set.lk[n - 1 - i];
        ui_rect(PX0, y, 216, 15, UI_D);
        if (i == 3 && n > 4) {                  /* (more than four: how many more) */
            put_s(put_u(put_s(v, "+"), (uint32_t)(n - 3)), " MORE");
            ui_text(PX0 + 6, y + 4, v, 1, UI_M);
            break;
        }
        put_u(put_s(l, "CC "), L[0]);
        ui_text(PX0 + 6, y + 4, l, 1, UI_L);
        link_name(v, L);
        ui_text(PX0 + 210 - 8 * ui_len(v), y + 4, v, 1, UI_W);
    }
}

static void pic_sys3(void)                      /* (V2) SYSTEM 3: LATCH, VELOCITY, what they do */
{
    ui_caption("SOUNDS AND MIDI", 0);
    sys_row(0, "LATCH", set.latch & 1u ? "ALWAYS OFF" : "FROM SOUND");
    sys_row(1, "VELOCITY", set.latch & 2u ? "ON" : "OFF");
    sys_row(2, "THEME", THEME_NAME[(set.latch >> 4 & 3u) % THEME_N]);   /* (V3.0) */
    ui_text(PX0 + 6, 132, set.latch & 1u ? "A SOUND LOADED: LATCH OFF" : "A SOUND BRINGS ITS LATCH", 1, UI_M);
    ui_text(PX0 + 6, 144, set.latch & 2u ? "MIDI NOTES: AS HARD AS" : "MIDI NOTES: ALL AT FULL", 1, UI_M);
    ui_text(PX0 + 6, 156, set.latch & 2u ? "PLAYED (THE KEYS: FULL)" : "VOLUME (AS GR!MM 1.0)", 1, UI_M);
}

static void pic_notbuilt(void) { ui_text(120 - 4 * 13, 96, "NOT BUILT YET", 1, UI_M); }

static void ui_pic_draw(void)
{
    switch (page) {
    case PG_HOME: pic_home(); return;
    case PG_FMALGO: pic_fmalgo(); return;
    case PG_FMOP: pic_fmop(); return;
    case PG_PDLINE: pic_pdline(); return;
    case PG_PDENV: pic_pdenv(); return;
    case PG_SOUND:
        switch (sel_eng()) {
        case ENG_VA: pic_va(); return;
        case ENG_FM: pic_fm(); return;
        case ENG_SAMPLE: pic_sample(); return;
        case ENG_VOICE: pic_voice(); return;
        case ENG_WHEEL: pic_wheel(); return;
        case ENG_PHYS: pic_phys(); return;
        default: pic_phase(); return;
        }
    case PG_SOURCE: pic_source(); return;
    case PG_ENV: pic_env(); return;
    case PG_MIX1: case PG_MIX2: pic_mix(); return;
    case PG_LEVELS: pic_levels(); return;
    case PG_TAPE: pic_tape(); return;
    case PG_GRAIN: pic_grain(); return;
    case PG_DELAY: pic_delay(); return;
    case PG_SPACE: pic_space(); return;
    case PG_MASTER: pic_master(); return;
    case PG_DRIVE: pic_drive(); return;
    case PG_GRID: pic_grid(); return;
    case PG_PATTERN: pic_pattern(); return;
    case PG_SCALE: case PG_CHORD: pic_sel(); return;
    case PG_ARP: pic_arp(); return;
    case PG_LFO: pic_lfo(); return;
    case PG_SONG: pic_song(); return;
    case PG_PERFORM: pic_perform(); return;
    case PG_SOUNDS: pic_sounds(); return;
    case PG_PROJECTS: pic_projects(); return;
    case PG_GENSAVE: pic_gensave(); return;
    case PG_SYSTEM: pic_system(); return;
    case PG_SYS2: pic_sys2(); return;
    case PG_SYS3: pic_sys3(); return;
    default: pic_notbuilt(); return;
    }
}

/* what the picture shows: a hash of everything it is drawn from (a change: redrawn) */
static uint32_t ui_pic_key(void)
{
    uint32_t h = 2166136261u, k, t;
#define UI_H(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    UI_H(page), UI_H(sel), UI_H(sel_eng()), UI_H(ge_freeze), UI_H(ui_acc), UI_H(mx_sq);
    if (page == PG_HOME && ui_th->bfin == 2)    /* (MINIMAL's HOME: each track's first 16 steps, and the one playing) */
        for (t = 0; t < NT; t++) {
            const seq_pat_t *Pt = &seq[t].pat[clamp(seq[t].cur, 0, SEQ_NPAT - 1)];
            UI_H(seq_on ? seq[t].pos : -1), UI_H(seq_steps(&seq[t]));
            for (k = 0; k < 16u; k++) UI_H(Pt->st[k].note != 0);
        }
    for (k = 0; k < 4u; k++) {
        volatile int32_t *p = knob_param(page, k);
        UI_H(p ? *p : -1);
    }
    for (t = 0; t < NT; t++)
        UI_H(trk[t].level), UI_H(trk[t].dly), UI_H(trk[t].rev), UI_H(trk[t].grn), UI_H(trk[t].pan), UI_H(trk[t].eng),
            UI_H(trk[t].drv), UI_H(trk[t].tap), UI_H(trk[t].vty), UI_H(trk[t].pd_ring), UI_H(trk[t].pd_noise), UI_H(trk[t].pd_wav), UI_H(trk[t].pd_dcw), UI_H(trk[t].pd_de), UI_H(trk[t].pd_dd), UI_H(trk[t].pd_pe),
            UI_H(trk[t].pd_pd), UI_H(trk[t].glide), UI_H(trk[t].fx), UI_H(trk[t].cut),   /* (rc9: HOME's CUT, DRY;
                                                 * MIXER 1's FX0) */
            UI_H(trk[t].ftype), UI_H(trk[t].fpos), UI_H(trk[t].chord);
    UI_H(trk[sel].fm_alg), UI_H(trk[sel].fm_fb), UI_H(fm_op), UI_H(trk[sel].p[ENG_FM][0]);
    UI_H(trk[sel].latch), UI_H(trk[sel].chord), UI_H(trk[sel].ch_type), UI_H(trk[sel].ch_voice), UI_H(sc_root), UI_H(sc_scale), UI_H(sc_mode), UI_H(trk[sel].sc_has), UI_H(trk[sel].sc_or), UI_H(trk[sel].sc_os);
    if (PAGES[page].btn == BTN_SEL) UI_H(ch_last), UI_H(ui_oct);
    UI_H(trk_quiet);
    if (page == PG_PERFORM) {                   /* (V2: GENERATE's tiles too) */
        UI_H(pf_held), UI_H(ge_freeze), UI_H(gen_on), UI_H(gen_flash());
        for (t = 0; t < NT; t++) UI_H(gen_md[t]), UI_H(gen_oc[t]), UI_H(gen_rg[t]);
    }
    if (page == PG_SONG) {                      /* the chain, the step playing, the slots' notes */
        UI_H(song_at), UI_H(song_left), UI_H(song_rec), UI_H(song_ri);
        for (k = 0; k < SONG_N; k++) UI_H(song_pat[k]), UI_H(song_rep[k]);
        for (k = 0; k < 16u; k++) UI_H(slot_has(k >> 2, k & 3u));
    }
    if (page == PG_ARP) {                       /* the list, the step playing */
        UI_H(trk[sel].arp), UI_H(arp[sel].n), UI_H(arp[sel].last), UI_H(trk[sel].latch);
        for (k = 0; k < ARP_N; k++) UI_H(arp[sel].note[k]), UI_H(arp[sel].id[k]);
    }
    if (PAGES[page].btn == BTN_SAVE) {
        UI_H(sv_slot), UI_H(sv_type), UI_H(pj_slot), UI_H(slot_cur), UI_H(st_gen), UI_H(seq_recall);
        for (t = 0; t < 4u; t++) UI_H(slots[t][0]);
        UI_H(gs_slot);                          /* (V3.0: GENERATE's slots: the SLOT, what each holds) */
        for (t = 0; t < GSL_LEN; t++) UI_H(gsl_rec[t]);
    }
    if (page == PG_SOUND && sel_eng() == ENG_SAMPLE) {
        k = sp_slot(trk[sel].p[ENG_SAMPLE]);
        UI_H(smp[k].state), UI_H(smp[k].ready), UI_H(smp[k].n);
    }
    if (page == PG_TAPE) {                      /* (V2: and the tracks on it) */
        UI_H(tf_wow), UI_H(tf_sat), UI_H(tf_tone), UI_H(tf_hiss);
        for (t = 0; t < NT; t++) UI_H(trk[t].fx);
    }
    if (page == PG_SYSTEM || page == PG_SYS2 || page == PG_SYS3) {   /* the settings, the links */
        UI_H(set.col), UI_H(set.mch), UI_H(set.tune), UI_H(set.scr), UI_H(set.out), UI_H(set.nlk), UI_H(set.latch);
        for (k = 0; k < NLINK * 5u; k++) UI_H(set.lk[k / 5u][k % 5u]);
    }
    if (PAGES[page].btn == BTN_SEQ) {           /* the pattern, its settings, the cursor, the step playing */
        const seq_trk_t *S = &seq[sel];
        const seq_pat_t *P = &S->pat[clamp(S->cur, 0, SEQ_NPAT - 1)];
        UI_H(S->steps), UI_H(S->div), UI_H(S->swing), UI_H(S->mode), UI_H(S->cursor), UI_H(seq_on), UI_H(S->pos);
        UI_H(seq_bpm);
        for (k = 0; k < SEQ_N; k++)
            UI_H(P->st[k].note), UI_H(P->st[k].chance), UI_H(P->st[k].ratchet), UI_H(P->st[k].len),
                UI_H(P->st[k].chord), UI_H(P->st[k].lmask);
    }
#undef UI_H
    return h;
}

/* ---- the screen: the boot, then the page, only what changed */
/* Boot, UI_BOOT_MS at power-on (the project loaded before): (V2) stars twinkle round the eye, shut; a swarm of bats
 * flies past it (~0.4 .. 2.6 s, near ones big, far ones small), and the first across it startles it: it snaps wide
 * open (~0.9 s), jolts up, trembles, its pupil shrunk, its iris after the bats; when they are gone it blinks and
 * settles (~3 s; the times below are half these: bt_e). The drips run down from the bar over the whole boot; only what
 * moved drawn again, a frame every UI_ANIM_MS */
static const int8_t DRIP[30] = {0, 3, 0, 0, 6, 0, 2, 0, 0, 0, 8, 0, 0, 1, 0, 0, 4, 0, 0, 0, 7, 0, 0, 2, 0, 0, 5, 0, 0, 0};
static uint32_t ui_boot_t, bt_d, bt_e;          /* from when; the drips' time (0 .. UI_BOOT_MS), everything else's
                                                 * (V2: half of it: the bats, the eye and the stars at half speed) */
#define NBAT 10u
static const int16_t BAT_T[NBAT] = {180, 260, 330, 380, 440, 500, 560, 620, 700, 780};   /* a bat: from when (ms), */
static const int16_t BAT_MS[NBAT] = {520, 460, 500, 420, 480, 520, 440, 480, 460, 520};  /* across in this long, */
static const uint8_t BAT_Y[NBAT] = {40, 60, 28, 70, 50, 22, 78, 44, 32, 64};             /* at what height, */
static const uint8_t BAT_S[NBAT] = {2, 3, 2, 3, 3, 2, 2, 3, 2, 2};                       /* how big (px a cell), */
#define BAT_LEFT 0x2E6u                         /* (flying left: bit i; bats 1, 2, 5, 6, 7, 9) */
static int32_t bat_x(uint32_t i, uint32_t e)    /* bat i's left edge at e (ms), or -999 not flying */
{
    int32_t d = (int32_t)e - BAT_T[i], w = 9 * BAT_S[i];
    if (d < 0 || d >= BAT_MS[i]) return -999;
    d = d * (240 + w) / BAT_MS[i];
    return BAT_LEFT >> i & 1u ? 240 - d : d - w;
}
static int32_t bat_y(uint32_t i, uint32_t e)    /* its top: bobbing 3 px up and down as it flies */
{
    int32_t b = ((int32_t)e - BAT_T[i]) % 220;
    return BAT_Y[i] + (b < 110 ? b * 6 / 110 : (220 - b) * 6 / 110) - 3;
}
static void bat_draw(uint32_t e)                /* the bats flying at e: grey, a light body, red eyes, wings beating */
{
    static const char *const BAT_UP[5] = {"m.......m", "mm.....mm", ".mmm.mmm.", "..lalal..", "...lll..."};
    static const char *const BAT_DN[5] = {"...l.l...", "..lalal..", ".mmlllmm.", "mm.....mm", "m.......m"};
    uint32_t i;
    for (i = 0; i < NBAT; i++) {
        int32_t x = bat_x(i, e);
        if (x == -999) continue;
        ui_sprite(x, bat_y(i, e), BAT_S[i], ((int32_t)e - BAT_T[i]) / 90 % 2 ? BAT_DN : BAT_UP, 5);
    }
}
/* the eye at e: its lids (k), where it is (jolted, trembling: jx, jy px), its iris (dx, dy), its pupil (startled:
 * small) */
typedef struct { int32_t k, jx, jy, dx, dy, tiny; } bt_eye_t;
static bt_eye_t bt_eye(uint32_t e)
{
    bt_eye_t y = {0, 0, 0, 0, 0, 0};
    if (e < 450u) y.k = e >= 330u && e < 385u ? 1 : 0;   /* (shut; a flutter as the bats come) */
    else if (e < 1000u) {                       /* (startled: wide open, jolted up, trembling; its iris after them) */
        y.k = 4, y.tiny = 1;
        y.jy = e < 505u ? -4 : e < 560u ? -2 : 0;
        y.jx = e >= 560u && e < 780u ? (e / UI_ANIM_MS & 1u ? 2 : -2) : 0;
        y.dx = e < 560u ? 0 : e < 780u ? -2 : 2;
    } else if (e < 1350u) y.k = 4, y.dx = e < 1200u ? -1 : 0, y.dy = e < 1200u ? -1 : 0;   /* (after the last ones) */
    else if (e < 1515u) y.k = e < 1405u || e >= 1460u ? 2 : 0;   /* (a blink) */
    else y.k = 4;
    return y;
}
static int bt_eye_same(bt_eye_t a, bt_eye_t b)
{
    return a.k == b.k && a.jx == b.jx && a.jy == b.jy && a.dx == b.dx && a.dy == b.dy && a.tiny == b.tiny;
}
/* the stars round the eye (as HOME's: 3 px, dark or mid), each now and then sparkling: mid, light, a white cross,
 * light, mid; where they are: the concepts' random, seed 13, none on the eye or within 10 px of another */
#define NBSTAR 26u
static uint8_t bs_x[NBSTAR], bs_y[NBSTAR], bs_p[NBSTAR], bs_o[NBSTAR];   /* where (px), its period, offset (x 8 ms) */
static void bs_init(void)
{
    uint32_t s = ui_rnd_s, i, j, tries = 0;
    ui_rnd_s = 13;
    for (i = 0; i < NBSTAR && tries < 2000u; tries++) {
        int32_t x = 6 + (int32_t)ui_rnd(229), y = 14 + (int32_t)ui_rnd(80);
        if (x > 68 && x < 170 && y > 34) continue;   /* (the eye, jolted and trembling: 72 .. 166, 40 .. 92 px) */
        for (j = 0; j < i; j++) {
            int32_t ddx = x - bs_x[j], ddy = y - bs_y[j];
            if (ddx > -10 && ddx < 10 && ddy > -10 && ddy < 10) break;
        }
        if (j < i) continue;
        bs_x[i] = (uint8_t)x, bs_y[i] = (uint8_t)y;
        bs_p[i] = (uint8_t)(90 + ui_rnd(110)), bs_o[i] = (uint8_t)ui_rnd(200);
        i++;
    }
    ui_rnd_s = s;
}
static uint32_t bs_st(uint32_t i, uint32_t e)   /* star i at e: 0 at rest (dark, or mid: every third), 1 mid, 2 light,
                                                 * 3 the cross */
{
    uint32_t p = (e / 8u + bs_o[i]) % bs_p[i];
    return p < 7u ? 1u : p < 14u ? 2u : p < 28u ? 3u : p < 35u ? 2u : p < 41u ? 1u : 0u;
}
static void bs_draw(uint32_t e)
{
    uint32_t i;
    for (i = 0; i < NBSTAR; i++) {
        int32_t x = bs_x[i], y = bs_y[i];
        uint32_t s = bs_st(i, e);
        if (s == 3u) {
            ui_rect(x - 3, y, 9, 3, UI_L), ui_rect(x, y - 3, 3, 9, UI_L);
            ui_rect(x, y, 3, 3, UI_W);
        } else
            ui_rect(x, y, 3, 3, s == 2u ? UI_L : s == 1u || i % 3u == 0u ? UI_M : UI_D);
    }
}
static const char *boot_line(char *b)           /* the intro's line (in b, 40 characters at most): "FM-1 / DEATHDREAM / V3.0": the version as far as the build's stamp (3.0-d1234 is "3.0"; the stamp is on the SYSTEM pages) */
{
    char *e = put_s(b, "FM-1 / DEATHDREAM / V");
    const char *v = APP_VER;
    for (; *v && *v != '-' && e < b + 38; v++) *e++ = *v;
    *e = 0;
    return b;
}
static const char *bt_note;                     /* the boot screen's last line, if not the version ("INSTALLING SAMPLES") */
static int32_t bt_len(uint32_t x) { return DRIP[x] * (int32_t)bt_d / (int32_t)UI_BOOT_MS; }   /* a drip's cells now */
static void ui_boot_draw(void)                  /* Boot: the stars, the eye, the bats, GR!MM, the drips */
{
    int32_t x, y;
    bt_eye_t ey = bt_eye(bt_e);
#ifdef DINGHY_HOST
    if (!host_boot_plain)                       /* (tests/brutal_test.py: EYE's intro with the eye alone, to hold BRUTAL's eye against) */
#endif
        bs_draw(bt_e);
    ui_eye_tiny = ey.tiny;
    ui_eye(80 + ey.jx, 48 + ey.jy, ey.k, ey.dx, ey.dy);
    ui_eye_tiny = 0;
#ifdef DINGHY_HOST
    if (!host_boot_plain)
#endif
        bat_draw(bt_e);
    ui_text(120 - 12 * 5, 100, APP_NAME, 3, UI_L);
    for (y = 0; y < 10; y++)
        for (x = 0; x < 30; x++)
            if (!y || y <= bt_len((uint32_t)x)) ui_rect(60 + x * 4, 128 + y * 4, 4, 4, y ? ui_acc : UI_M);
    {
        char vb[40];
        const char *l = bt_note ? bt_note : boot_line(vb);
        ui_text(120 - 4 * ui_len(l), 210, l, 1, bt_note ? ui_acc : UI_M);
    }
}
/* ---- (V3.0) BRUTAL's boot: a concrete door (UI_BOOT_MS in all, 5.6 s; EYE's is the eye and the bats above). 0 .. 0.8 s two slabs slide in from the top and the
 * bottom, faster and faster, and slam shut at the middle, a 2 px shake and a thin red seam where they meet; then EYE's eye opens in the seam (the seam is its eyelid:
 * shut it is the seam, open it covers it), looks around and blinks with EYE's own motion, frame for frame (its clock starts at BD_EYE, 15 frames in, at EYE's half
 * speed; so frame n of this is frame n - 15 of EYE's); 3.6 .. 4.6 s GR!MM is stamped onto the door (red a moment, then black), the version line under it; the eye shuts
 * and the door slides open, top up, bottom down, on HOME already drawn behind it (the stamp goes down with the bottom slab). A frame is drawn only where it moved:
 * a region each for a slab's edge, the eye, the stamp; the shake the whole screen. No bats, no stars, no drips; no buffer of its own */
#define BD_SLAM 800u                            /* the slabs meet */
#define BD_EYE 825u                             /* the eye's own time starts (15 x UI_ANIM_MS: its frames are EYE's) */
#define BD_SHUT 4350u                           /* the eye half shuts, */
#define BD_STAMP 3600u                          /* GR!MM is stamped, */
#define BD_OPEN 4600u                           /* the door opens */
typedef struct { int32_t yt, yb, sh, wm, wo, eye; bt_eye_t ey; } bd_t;   /* the top slab's edge and the bottom's, the shake, the stamp (0 none, 1 red, 2 black) and its
                                                 * place, the eye there (and how it is) */
static bd_t bd_at(uint32_t e)
{
    bd_t s;
    int32_t x, f;
    s.sh = e < BD_SLAM ? 0 : e < 855u ? 2 : e < 910u ? -2 : e < 965u ? 1 : 0;
    if (e < BD_SLAM) f = (int32_t)(120u * e * e / (BD_SLAM * BD_SLAM)), s.yt = f, s.yb = 240 - f;
    else if (e < BD_OPEN) s.yt = s.yb = 120;
    else {
        x = (int32_t)(e - BD_OPEN > 1000u ? 1000u : e - BD_OPEN);
        f = 120 * x * x / 1000000;
        s.yt = 120 - f, s.yb = 120 + f;
    }
    s.wm = e < BD_STAMP ? 0 : e < 3655u ? 1 : 2;
    s.wo = s.yb - 120;
    s.eye = e >= BD_EYE && e < BD_OPEN;
    memset(&s.ey, 0, sizeof s.ey);              /* (the eye's pose: bd_frame) */
    return s;
}
static int bd_same(bd_t a, bd_t b)
{
    return a.yt == b.yt && a.yb == b.yb && a.sh == b.sh && a.wm == b.wm && a.wo == b.wo && a.eye == b.eye && bt_eye_same(a.ey, b.ey);
}
static uint32_t bd_e, br_boot_run, br_boot_keep;   /* the time the scene is drawn at; the door is running; HOME is behind it: not to be cleared */
static bd_t bd_last, bd_cur;                    /* what was drawn last; what is being drawn (the eye: the pose that is on the screen) */
static uint32_t bd_bt;                          /* the eye's half-speed time of the last frame (EYE's bt_e) */
static void bd_reveal(void)                     /* HOME as it is, as ui_update will draw it (the header, the tiles, the blocks): behind the door as it opens */
{
    uint32_t k;
    ui_head_text();
    br_head_draw();
    br_home();
    for (k = 0; k < 4u; k++) {
        ui_slab_make(k, &ui_sl[k]);
        ui_k = k;
        br_knob_draw();
    }
}
#define BD_H 120                                /* a slab's height: half the screen, so its outer edge is at the screen's edge when the door is shut */
static void bd_slab(int32_t top)                /* a slab: the top one (rows 0 .. yt - 1, its closing edge the lower) or the bottom one (yb .. 239, its closing edge the upper): concrete, the faint
                                                 * lines (the mockup's picture ground), a heavy closing edge (a 6 px black band, the darker concrete's 2 px line just inside it), the thin red
                                                 * seam in the band's edge row (from the slam on: shut, the two bands are one, the red line in the middle), a 2 px dark line along the outer edge
                                                 * where that is on the screen */
{
    bd_t *s = &bd_cur;
    int32_t y0 = top ? 0 : s->yb, y1 = top ? s->yt : 240, y, e = top ? s->yt : s->yb;   /* e: the closing edge's row (the first past a top slab, the first of a bottom one) */
    int32_t band = top ? e - 6 : e, line = top ? e - 8 : e + 6, outer = top ? e - BD_H : e + BD_H - 2;
    if (y1 <= y0) return;
    ui_rect(0, y0, 240, y1 - y0, BR_C1);
    for (y = 10; y < 240; y += 11)
        if (y >= y0 && y < y1 && (y < line || y >= line + 2) && (y < band || y >= band + 6)) ui_rect(0, y, 240, 1, BR_C2);
    ui_rect(0, line, 240, 2, UI_M);
    ui_rect(0, band, 240, 6, UI_K);
    if (bd_e >= BD_SLAM) ui_rect(0, top ? e - 1 : e, 240, 1, ui_acc);
    if (outer >= 0 && outer + 2 <= 240) ui_rect(0, outer, 240, 2, UI_M);
}
static void bd_eye_outline(int32_t x, int32_t y, int32_t k)   /* a 2 px black outline round the eye as ui_eye draws it at (x, y), lids k open: a row of cells at a time, 2 px wider each way and
                                                 * 2 px higher and lower (the eye's own pixels are drawn over it, as they are) */
{
    int32_t r, c0, c1;
    if (!ui_in(x - 2, y - 2, 84, 44)) return;
    for (r = 0; r < 8; r++) {
        int32_t d = r < 4 ? 3 - r : r - 4;
        if (d > k) continue;
        for (c0 = 0; EYE[r][c0] == '.'; c0++)
            ;
        for (c1 = 15; EYE[r][c1] == '.'; c1--)
            ;
        ui_rect(x + c0 * 5 - 2, y + r * 5 - 2, (c1 - c0 + 1) * 5 + 4, 9, UI_K);
    }
}
static void bd_draw(void)                      /* the whole picture at bd_e, as far as the region being drawn reaches */
{
    bd_t s = bd_cur;
    int32_t wx = 120 - br_len(&BRF24, APP_NAME, 1) / 2;
    if (bd_e >= BD_OPEN) bd_reveal();
    ui_dy = s.sh;                               /* (the shake: the door, not what is behind it) */
    bd_slab(1);
    bd_slab(0);
    if (s.eye) {
        bd_eye_outline(80 + s.ey.jx, 100 + s.ey.jy, s.ey.k);
        ui_eye_tiny = s.ey.tiny;
        ui_eye(80 + s.ey.jx, 100 + s.ey.jy, s.ey.k, s.ey.dx, s.ey.dy);
        ui_eye_tiny = 0;
        if (!s.ey.k) ui_rect(0, 119, 240, 2, ui_acc);   /* (shut: the seam all the way, over the lid and its outline) */
    }
    if (s.wm && ui_in(wx, 150 + s.wo, br_len(&BRF24, APP_NAME, 1), 22))
        br_text(wx, 170 + s.wo - br_cap(&BRF24) - br_capy(&BRF24), APP_NAME, &BRF24, 1, s.wm == 1 ? ui_acc : UI_K);   /* (GR!MM stamped: red a moment, then black) */
    if (s.wm && ui_in(0, 184 + s.wo, 240, 14)) {
        char vb[40];
        const char *l = bt_note ? bt_note : boot_line(vb);
        br_tt(120 - br_tlen(&BRT12, l) / 2, 187 + s.wo - BRT12.capy, l, &BRT12, bt_note ? ui_acc : UI_K);
    }
    if (bt_note && !s.wm && ui_in(0, 110, 240, 16))   /* (the factory samples going in: said on the black) */
        br_tt(120 - br_tlen(&BRT14, bt_note) / 2, 112 - BRT14.capy, bt_note, &BRT14, ui_acc);
    ui_dy = 0;
}
static void bd_start(void)
{
    bd_e = 0, bd_last = bd_cur = bd_at(0), bd_bt = 0, br_boot_run = 1;
    ui_region(0, 0, 240, 240, UI_K, bd_draw);
}
static void bd_frame(uint32_t e)                /* a frame at e: where it moved */
{
    bd_t a = bd_last, b = bd_at(e);
    int32_t lo, hi;
    bd_e = e;
    if (b.eye) {                                /* the eye's pose, by EYE's own rule: it is drawn again when the pose a frame before it (EYE's e0 against the elapsed time, whole) is not the pose
                                                 * then: so its frames, one-frame lag at the blink's start and all, are EYE's; shutting it: when it changes */
        uint32_t eb = e - BD_EYE;
        bt_eye_t now = bt_eye(eb / 2u);
        if (e >= BD_SHUT) now = (bt_eye_t){e < 4430u ? 2 : 0, 0, 0, 0, 0, 0};
        b.ey = !a.eye || (e >= BD_SHUT ? !bt_eye_same(a.ey, now) : !bt_eye_same(bt_eye(bd_bt), bt_eye(eb))) ? now : a.ey;
        bd_bt = eb / 2u;
    }
    bd_cur = b;
    if (bd_same(a, b)) return;
    if (a.sh || b.sh) ui_region(0, 0, 240, 240, UI_K, bd_draw);
    else {
        if (a.yt != b.yt) {                     /* the top slab's edge: from where it was to where it is */
            lo = (a.yt < b.yt ? a.yt : b.yt) - 10, hi = (a.yt < b.yt ? b.yt : a.yt) + 2;
            ui_region(0, lo < 0 ? 0 : lo, 240, (hi > 240 ? 240 : hi) - (lo < 0 ? 0 : lo), UI_K, bd_draw);
        }
        if (a.yb != b.yb) {
            lo = (a.yb < b.yb ? a.yb : b.yb) - 2, hi = (a.yb < b.yb ? b.yb : a.yb) + 10;
            ui_region(0, lo < 0 ? 0 : lo, 240, (hi > 240 ? 240 : hi) - (lo < 0 ? 0 : lo), UI_K, bd_draw);
        }
        if (a.eye != b.eye || !bt_eye_same(a.ey, b.ey)) ui_region(66, 90, 108, 62, UI_K, bd_draw);   /* (the eye and its outline, wherever it jolts and trembles) */
        if ((a.yt == BD_H) != (b.yt == BD_H)) ui_region(0, 0, 240, 3, UI_K, bd_draw), ui_region(0, 237, 240, 3, UI_K, bd_draw);   /* (the outer edges: on the screen when the door is shut) */
        if (a.wm != b.wm || a.wo != b.wo) {     /* the stamp (and the line), where it was and is */
            lo = 148 + (a.wo < b.wo ? a.wo : b.wo), hi = 198 + (a.wo < b.wo ? b.wo : a.wo);
            ui_region(16, lo < 0 ? 0 : lo, 208, (hi > 240 ? 240 : hi) - (lo < 0 ? 0 : lo), UI_K, bd_draw);
        }
    }
    bd_last = b;
}
static void bd_end(void)                        /* the door out: HOME alone (the first frame after the intro; ui_update draws it again as it goes on) */
{
    bd_e = UI_BOOT_MS, bd_cur = bd_at(UI_BOOT_MS);
    ui_region(0, 0, 240, 240, UI_K, bd_draw);
    br_boot_run = 0, br_boot_keep = 1;
}
#include "minimal.c"                          /* (V3.0) the MINIMAL theme, and its boot */
static void ui_boot(void)
{
    ui_boot_t = fm1_ms, bt_d = bt_e = 0;
    if (ui_th->bfin == 1) { bd_start(); return; }
    if (ui_th->bfin == 2) { mb_start(); return; }
    bs_init();
    ui_region(0, 0, 240, 240, UI_K, ui_boot_draw);
}
static void ui_boot_frame(void)
{
    static uint32_t t;
    uint32_t e = fm1_ms - ui_boot_t, e0 = bt_e, x, i, was = 0, now = 0;   /* (e0: the time last drawn) */
    if (ui_th->bfin == 2 && fm1_ms - mb_td >= 33u) { mb_td = fm1_ms; mb_dots(e); }   /* (MINIMAL's dots: their own clock, 33 ms; its eye keeps EYE's grid) */
    if (fm1_ms - t < UI_ANIM_MS) return;
    t = fm1_ms;
    if (ui_th->bfin == 1) { bd_frame(e); return; }
    if (ui_th->bfin == 2) { mb_frame(e); return; }
    bt_e = e / 2u;                              /* (what each region shows: as at e; V2: at half speed) */
    if (!bt_eye_same(bt_eye(e0), bt_eye(e)))
        ui_region(72, 40, 96, 52, UI_K, ui_boot_draw);   /* (the eye, wherever it jolts and trembles) */
    for (i = 0; i < NBAT; i++) {                /* the bats: where each was and is now drawn again */
        int32_t a = bat_x(i, e0), b = bat_x(i, e), w = 9 * BAT_S[i], x0, x1, y0;
        if (a == -999 && b == -999) continue;
        if (a == -999) a = b;
        if (b == -999) b = a;
        x0 = a < b ? a : b, x1 = (a < b ? b : a) + w;   /* (where it was and is: on the screen only) */
        x0 = x0 < 0 ? 0 : x0, x1 = x1 > 240 ? 240 : x1, y0 = BAT_Y[i] - 3;
        if (x1 > x0) ui_region(x0, y0, x1 - x0, 5 * BAT_S[i] + 7, UI_K, ui_boot_draw);
    }
    for (i = 0; i < NBSTAR; i++)                /* the stars that changed */
        if (bs_st(i, e0) != bs_st(i, e)) ui_region(bs_x[i] - 3, bs_y[i] - 3, 9, 9, UI_K, ui_boot_draw);
    for (x = 0; x < 30u; x++) was += (uint32_t)bt_len(x);
    bt_d = e;
    for (x = 0; x < 30u; x++) now += (uint32_t)bt_len(x);
    if (now != was) ui_region(60, 132, 120, 36, UI_K, ui_boot_draw);   /* (a drip a cell longer) */
}

#include "brutalp.c"                          /* (V3.0) BRUTAL's pictures */
static int ui_native_all(void) { return 1; }   /* (EYE: every picture is its own) */
static const ui_theme_t UI_THEMES[] = {         /* (THEME 0, 1 ..: SYSTEM 3's knob; firmware/src/grimm.c sys_sync) */
    {&UI_PAL_EYE, 24, 0, 240, 24, 141, 24, 216, 165, 72, 56, 0, 0, 0, 1, 1, 0, 0, ui_head_draw, ui_slab_draw, ui_pic_draw, ui_native_all},   /* EYE */
    {&UI_PAL_BRUTAL, 29, 0, 240, 32, 160, 29, 211, 195, 42, 56, 0, 8, 3, 0, 0, 1, 1, br_head_draw, br_knob_draw, br_pic, br_native},   /* BRUTAL (the header: the top 29 rows: the bar's 3 + 26) */
    {&UI_PAL_MINIMAL, 29, 0, 240, 32, 160, 29, 211, 195, 42, 59, 0, 8, 3, 0, 0, 2, 1, mn_head_draw, mn_knob_draw, mn_pic, mn_native},   /* MINIMAL (BRUTAL's frame: the header's rule at row 27) */
};
#define NTHEME (sizeof UI_THEMES / sizeof UI_THEMES[0])
static void ui_theme_set(uint32_t i)            /* the theme i on (its palette; the accent: sys_sync, after it) */
{
    ui_th = &UI_THEMES[i < NTHEME ? i : 0];
    ui_pal = ui_th->pal;
}
static void ui_update(int32_t oct)
{
    static uint32_t shown_page = 0xFFFFFFFFu, pic_key, pic_t, stat_key, dot_shown, shown_acc;
    static const ui_theme_t *shown_th;
    static int32_t shown_bat = -2;
    static char hb[12], hl[24], hr[12];
    uint32_t k, key, st;
    static uint32_t an_t;
    static uint32_t shown_glow;
    int all, nat;
    if (!ui_th) ui_theme_set(0);
    all = page != shown_page || ui_acc != shown_acc || ui_th != shown_th || (uint32_t)MN_GLOW != shown_glow;   /* (a new COLOUR, THEME, GLOW: everything again) */
    if (fm1_ms - ui_boot_t < UI_BOOT_MS) {      /* (the boot screen still) */
        ui_boot_frame();
        return;
    }
    if (br_boot_run) bd_end();                  /* (BRUTAL's door: out, HOME behind it) */
    if (all) {
        if ((shown_page == 0xFFFFFFFFu && !br_boot_keep) || (ui_th != shown_th && shown_page != 0xFFFFFFFFu))
            lcd_fill(0, 0, 240, 240, UI_K);     /* (after the boot screen, or a new theme: all of it cleared once; not after BRUTAL's door: HOME is there) */
        else if (shown_page == PG_MIX1 && page != PG_MIX1) {
            lcd_fill(0, ui_th->sy, 240, (int32_t)(240 - ui_th->sy), UI_K);   /* (V2: MIXER 1's tiles where the slabs and their gaps come) */
            if (ui_th->py > ui_th->pyf) lcd_fill(0, ui_th->pyf, 240, (int32_t)(ui_th->py - ui_th->pyf), UI_K);   /* (V3.0: and where its page began above the picture's) */
            if (ui_th->sy > ui_th->py + ui_th->ph) lcd_fill(0, ui_th->py + ui_th->ph, 240, (int32_t)(ui_th->sy - ui_th->py - ui_th->ph), UI_K);   /* (.. and the gap above the blocks) */
        }
        br_boot_keep = 0;
        shown_page = page, shown_acc = ui_acc, shown_th = ui_th, shown_glow = (uint32_t)MN_GLOW;
        for (k = 0; k < 4u; k++) ui_slab_shown[k].lab[0] = '\x01';
        pic_key = ~ui_pic_key();
    }
    ui_head_text();
    if (all || !same(hb, ui_hb) || !same(hl, ui_hl) || !same(hr, ui_hr) || ui_bat != shown_bat) {
        put_s(hb, ui_hb), put_s(hl, ui_hl), put_s(hr, ui_hr), shown_bat = ui_bat;
        ui_region(0, 0, 240, ui_th->hh, UI_K, ui_th->head);
    }
    ui_oct = oct;
    nat = ui_th->native();                      /* (a picture the theme draws itself: at the screen's coordinates; EYE's in another's frame: moved) */
    ui_dx = nat ? 0 : ui_th->dx, ui_dy = nat ? 0 : page == PG_MIX1 ? ui_th->dyf : ui_th->dy;
    ey_watch(page == PG_HOME && ui_th->anim);
    if (page == PG_HOME && ui_th->anim && fm1_ms - an_t >= UI_ANIM_MS) {   /* HOME: a frame of its moving picture (what moved drawn,
                                                 * unless all of it is about to be) */
        an_t = fm1_ms;
        ui_home_frame(!all);
    }
    if (page == PG_MIX1 && fm1_ms - an_t >= UI_ANIM_MS) {   /* (V2) MIXER 1: its LEVEL meter, the sound now */
        an_t = fm1_ms;
        ui_mix_frame(!all);
    }
    if (page == PG_LEVELS && fm1_ms - an_t >= UI_ANIM_MS) {   /* (V3.0) LEVELS: the four meters, the sounds now */
        an_t = fm1_ms;
        ui_levels_frame(!all);
    }
    key = ui_pic_key();
    if (key != pic_key && (all || fm1_ms - pic_t >= UI_PIC_MS)) {
        pic_key = key;
        pic_t = fm1_ms;
        stat_key = 0xFFFFFFFFu;
        dot_shown = page == PG_LFO ? lfo_dot() : 0xFFFFFFFFu;
        ui_region(ui_th->px, page == PG_MIX1 ? ui_th->pyf : ui_th->py, ui_th->pw, page == PG_MIX1 ? ui_th->phf : ui_th->ph, UI_K, ui_th->pic);   /* (V2: MIXER 1, the whole page) */
    }
    if (page == PG_LFO && lfo_dot() != dot_shown) {   /* LFO: the dot moved: its two columns where it was, and where
                                                 * it is, drawn again */
        if (dot_shown < 54u) {
            if (ui_th->bfin && ui_th->native()) bp_dot_region(dot_shown);
            else ui_regionp(PX0 + (int32_t)dot_shown * 4, PY0, 8, 120, UI_K, ui_th->pic);
        }
        dot_shown = lfo_dot();
        if (ui_th->bfin && ui_th->native()) bp_dot_region(dot_shown);
        else ui_regionp(PX0 + (int32_t)dot_shown * 4, PY0, 8, 120, UI_K, ui_th->pic);
    }
    if (page == PG_SYS2) {                      /* SYSTEM 2's CPU row (every ~0.5 s) */
        st = pct10(cpu_now) << 16 ^ pct10(cpu_peak) ^ sys2_drops() * 2654435761u ^ voices_used() * 40503u;   /* (rc9: and USB's drops; V3.0: and the voices) */
#ifdef GRIMM_LEVEL_TEST
        st ^= (uint32_t)lt_m * 2654435761u ^ (uint32_t)lt_g << 3 ^ (uint32_t)lt_in * 40503u ^ (uint32_t)lt_out << 11;
#endif
        if (st != stat_key) {
            stat_key = st;
            if (ui_th->bfin && ui_th->native()) bp_sys2_region();
            else ui_regionp(PX0, 110, 216, 49, UI_K, ui_th->pic);   /* (rc9: USB's row too; V3.0: the VOICES row over it) */
        }
    }
    ui_dx = ui_dy = 0;                          /* (the knob blocks, the header: the theme's own) */
    for (k = 0; k < 4u && page != PG_MIX1; k++) {   /* (V2: MIXER 1 none: its tiles) */
        ui_slab_make(k, &ui_sl[k]);
        if (!same(ui_sl[k].lab, ui_slab_shown[k].lab) || !same(ui_sl[k].val, ui_slab_shown[k].val) ||
            ui_sl[k].fill != ui_slab_shown[k].fill || ui_sl[k].acc != ui_slab_shown[k].acc ||
            ui_sl[k].warn != ui_slab_shown[k].warn || ui_sl[k].sel != ui_slab_shown[k].sel) {
            ui_slab_shown[k] = ui_sl[k];
            ui_k = k;
            ui_region(3 + (int32_t)k * 59, ui_th->sy, ui_th->kw, ui_th->sh, UI_K, ui_th->slab);
        }
    }
}
