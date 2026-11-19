/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 GR!MM */
/* The two flash chips (tests/run_host.sh): the app's real storage code (firmware/src/flash_store.c: the settings, the samples, the saves, and flash_probe, the id check) on a simulated 1 MiB NOR chip
 * that reports a JEDEC id: 0xB36014 (UC25HQ80) saves, and loads after a power cycle, and the updater is allowed (the gate platform.c and recovery.c use: flash_ok); 0x856014 (Puya P25Q80) the same,
 * unchanged; an unknown id is refused (nothing written, nothing read, no update). The update loader's gate is the same macro, FL_JEDEC_OK (firmware/hal/fm1_flash_id.h, checked here too).
 * The loader's whole update flow runs only on the FM-1. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define FL_FAR(fn) (&(fn))
static uint32_t sim_id;
static uint8_t sim_mem[1u << 20];
static uint32_t fl_jedec_ram(void) { return sim_id; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static int fl_read_ram(uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, sim_mem + off, n); return 0; }
static void fm1_wdt_feed(void) {}
static const uint8_t *fm1_xip_ptr(uint32_t off) { return sim_mem + off; }
static uint32_t sim_erases;                     /* the sector erases made */
static int fl_erase4k(uint32_t off, uint32_t *took)             /* a 4 KiB sector to 0xFF (NOR) */
{
    sim_erases++;
    if ((off & 0xFFFu) || off >= sizeof sim_mem) return -1;
    memset(sim_mem + off, 0xFF, 4096);
    *took = 50000;
    return 0;
}
static uint32_t sim_progs;                      /* the page programs made (V3.0: the pages that are all 0xFF are not programmed) */
static int fl_write(uint32_t off, const uint8_t *src, uint32_t n)   /* a program can only clear bits: into erased flash */
{
    uint32_t i;
    if (off + n > sizeof sim_mem || n == 0 || (off & 0xFFu) + n > 256u) return -1;   /* (the real one: one page, no wrap) */
    sim_progs++;
    for (i = 0; i < n; i++) sim_mem[off + i] &= src[i];
    return 0;
}

#include "../firmware/hal/fm1_flash_id.h"
#include "../firmware/src/flash_map.h"
static uint8_t flash_ok;
#include "../firmware/src/flash_store.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("  %-4s  flash chip: %s\n", ok ? "ok" : "FAIL", what);
    bad += !ok;
}
static void power_cycle(void)                   /* RAM gone, the flash kept: the id read again at power-on */
{
    flash_ok = 0;
    set_img_n = 0;                              /* (the settings as the flash holds them: read again with settings_load) */
    flash_probe();
}
static int erased(void)
{
    uint32_t i;
    for (i = 0; i < sizeof sim_mem; i++)
        if (sim_mem[i] != 0xFF) return 0;
    return 1;
}
static int chip(uint32_t id, int known)
{
    uint8_t set[40], got[40], sv[100], *rd;
    uint32_t i, ok = 1;
    char what[160];
    memset(sim_mem, 0xFF, sizeof sim_mem);
    sim_id = id;
    for (i = 0; i < sizeof set; i++) set[i] = (uint8_t)(i * 7 + 3);
    for (i = 0; i < sizeof sv; i++) sv[i] = (uint8_t)(0xA0 ^ i);
    power_cycle();
    snprintf(what, sizeof what, "id 0x%06X: the chip is %s (flash_ok %u: the saves, the samples and the updater %s)", id, known ? "known" : "refused", flash_ok, known ? "allowed" : "not");
    check(what, flash_ok == (known ? 1u : 0u));
    ok &= settings_save(set, sizeof set) == (known ? 0 : -1);
    ok &= save_flash_erase(2) == (known ? 0 : -8);
    ok &= save_flash_write(2, 0, sv, sizeof sv) == (known ? 0 : -8);
    ok &= sample_flash_erase(0x1000) == (known ? 0 : -8);
    ok &= sample_flash_write(0x1000, sv, sizeof sv) == (known ? 0 : -8);
    snprintf(what, sizeof what, "id 0x%06X: settings, a save sector and a sample sector %s", id, known ? "written" : "refused (-1, -8: nothing written)");
    check(what, ok);
    power_cycle();                              /* power off and on */
    memset(got, 0, sizeof got);
    if (known) {
        rd = (uint8_t *)save_flash(2);
        snprintf(what, sizeof what, "id 0x%06X: after a power cycle the settings load, the save and the sample read back as written", id);
        check(what, settings_load(got, sizeof got) == 0 && !memcmp(got, set, sizeof got) && rd && !memcmp(rd, sv, sizeof sv) && sample_flash() && !memcmp(sample_flash() + 0x1000, sv, sizeof sv));
    } else {
        snprintf(what, sizeof what, "id 0x%06X: after a power cycle nothing loads (the saves were RAM's), no flash pointer, the chip untouched (all 0xFF)", id);
        check(what, settings_load(got, sizeof got) != 0 && !save_flash(0) && !sample_flash() && erased());
    }
    return ok;
}

static void skip_blank(void)                    /* V3.0: a sector's data with its end all 0xFF: only the pages with data are programmed, the sector reads back as written */
{
    static uint8_t img[4096], back[4096];
    uint32_t i, p0;
    sim_id = 0xB36014u;
    memset(sim_mem, 0xFF, sizeof sim_mem);
    power_cycle();
    memset(img, 0xFF, sizeof img);
    for (i = 0; i < 2592u; i++) img[i] = (uint8_t)(i * 13 + 5);          /* a project's size: 10 pages and 32 bytes of the 11th */
    save_flash_erase(2);
    p0 = sim_progs;
    check("a 4 KiB sector with 2592 bytes of data: 11 of its 16 pages are programmed", save_flash_write(2, 0, img, 4096) == 0 && sim_progs - p0 == 11);
    memcpy(back, save_flash(2), 4096);
    check("and it reads back as written (the 5 pages left out are erased: 0xFF)", !memcmp(back, img, 4096));
    save_flash_erase(2);
    p0 = sim_progs;
    check("a write that starts inside a page (offset 100, 2592 bytes of data, then 0xFF to the sector's end) programs the 11 pages the data touches (0 .. 10), not the 5 blank ones",
          save_flash_write(2, 100, img, 4096 - 100) == 0 && sim_progs - p0 == 11 && !memcmp(save_flash(2) + 100, img, 4096 - 100));
    save_flash_erase(2);
    memset(img, 0xFF, sizeof img);
    p0 = sim_progs;
    check("a write of nothing but 0xFF programs nothing", save_flash_write(2, 0, img, 4096) == 0 && sim_progs == p0);
    p0 = sim_progs;
    img[0] = 0x12;
    check("settings: the body and the header are the two programs (no blank page, no more)", (settings_save(img, 40), sim_progs - p0 == 2));
}

static void gen_slots(uint32_t id)              /* V3.0: the generative slots (SAVE's GENERATE page) share the settings' sector: neither save loses the other */
{
    uint8_t set[40], set2[40], got[40], keep[GSL_LEN];
    uint32_t i, p0, e0;
    char what[240];
    for (i = 0; i < sizeof set; i++) set[i] = (uint8_t)(i * 7 + 3), set2[i] = (uint8_t)(i * 5 + 9);
    memset(sim_mem, 0xFF, sizeof sim_mem);
    sim_id = id;
    power_cycle();
    memset(gsl_rec, 0, sizeof gsl_rec);
    gsl_rec[0] = 5, gsl_rec[1] = 0x59, gsl_rec[4] = 0x58, gsl_rec[9] = 0x71, gsl_rec[12] = 0xA2;      /* (slots A and C in use) */
    memcpy(keep, gsl_rec, sizeof keep);
    p0 = sim_progs, e0 = sim_erases;
    snprintf(what, sizeof what, "id 0x%06X: a generative save with no settings ever saved: one erase, one program, the slots come back after a power cycle, no settings", id);
    check(what, gsl_save() == 0 && sim_erases - e0 == 1 && sim_progs - p0 == 1 && (memset(gsl_rec, 0, sizeof gsl_rec), power_cycle(), gsl_load(), !memcmp(gsl_rec, keep, sizeof keep)) && settings_load(got, sizeof got) != 0);
    snprintf(what, sizeof what, "id 0x%06X: a settings save after it keeps the slots (the erase takes the sector: the record is written again from RAM): the settings, then the slots, after a power cycle", id);
    check(what, settings_save(set, sizeof set) == 0 && (power_cycle(), memset(gsl_rec, 0, sizeof gsl_rec), gsl_load(), !memcmp(gsl_rec, keep, sizeof keep)) && settings_load(got, sizeof got) == 0 && !memcmp(got, set, sizeof got));
    gsl_rec[1] = 0x5A, gsl_rec[0] |= 2, gsl_rec[5] = 0x60;
    memcpy(keep, gsl_rec, sizeof keep);
    p0 = sim_progs, e0 = sim_erases;
    snprintf(what, sizeof what, "id 0x%06X: a generative save after a settings save: one erase, three programs (the settings' two, the slots' one), the settings as the flash had them (also after a settings change in RAM that is not saved)", id);
    check(what, gsl_save() == 0 && sim_erases - e0 == 1 && sim_progs - p0 == 3 && (power_cycle(), memset(gsl_rec, 0, sizeof gsl_rec), gsl_load(), !memcmp(gsl_rec, keep, sizeof keep)) && settings_load(got, sizeof got) == 0 && !memcmp(got, set, sizeof got));
    check("a settings save and a settings load of another length (the old formats) leave the slots alone", settings_save(set2, sizeof set2) == 0 && settings_load(got, 39) != 0 && (power_cycle(), memset(gsl_rec, 0, sizeof gsl_rec), gsl_load(), !memcmp(gsl_rec, keep, sizeof keep)));
    memset(gsl_rec, 0, sizeof gsl_rec);
    settings_load(got, sizeof got);             /* (as the boot does: the settings' image is the flash's) */
    snprintf(what, sizeof what, "id 0x%06X: every slot erased: no record is written (the sector's erased bytes say so), the settings stay", id);
    check(what, gsl_save() == 0 && (power_cycle(), gsl_rec[0] = 9, gsl_load(), !gsl_rec[0]) && settings_load(got, sizeof got) == 0 && !memcmp(got, set2, sizeof got));
    memcpy(gsl_rec, keep, sizeof keep);
    gsl_save();
    sim_mem[GSL_AT + 12 + 3] ^= 0x04;           /* (a bit of the record flipped: its crc says no) */
    power_cycle();
    gsl_load();
    check("a damaged record (its crc fails) loads as all empty, the settings are not touched", !gsl_rec[0] && settings_load(got, sizeof got) == 0 && !memcmp(got, set2, sizeof got));
}

int main(void)
{
    check("FL_JEDEC_OK: 0x856014 (Puya P25Q80) and 0xB36014 (UC25HQ80) yes; 0, 0xFFFFFF, 0x856015, 0xB36013, 0x146014, 0xEF4014 (Winbond) no",
          FL_JEDEC_OK(0x856014u) && FL_JEDEC_OK(0xB36014u) && !FL_JEDEC_OK(0u) && !FL_JEDEC_OK(0xFFFFFFu) && !FL_JEDEC_OK(0x856015u) && !FL_JEDEC_OK(0xB36013u) && !FL_JEDEC_OK(0x146014u) &&
          !FL_JEDEC_OK(0xEF4014u));
    chip(0x856014u, 1);
    chip(0xB36014u, 1);
    chip(0x000000u, 0);
    chip(0xFFFFFFu, 0);
    chip(0xEF4014u, 0);
    skip_blank();
    gen_slots(0x856014u);
    gen_slots(0xB36014u);
    sim_id = 0xEF4014u;
    memset(sim_mem, 0xFF, sizeof sim_mem);
    power_cycle();
    check("an unknown chip: a generative save is refused (-1), nothing written", gsl_save() == -1 && erased());
    return bad ? 1 : 0;
}
