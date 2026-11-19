/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments; GR!MM changes (the sample and save sectors; the chip's id by FL_JEDEC_OK) Copyright (C) 2026 GR!MM */
/* The app's storage in the flash (included by platform.c; tests/flash_chip_test.c runs it on a simulated chip): read, the settings, the sample area, the saves. flash_ok: the chip is one this firmware
 * knows (FL_JEDEC_OK: both the Puya P25Q80 and the UC25HQ80); without it nothing is written or read from the flash (the saves stay in RAM, store.c; the updater is not started). */

static int st_read(uint32_t off, void *dst, uint32_t n)
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}

static int fs_write(uint32_t off, const uint8_t *src, uint32_t n)   /* fl_write, a page at a time (as it programs them), the pages that are all 0xFF left out */
{
    while (n) {
        uint32_t k = 256u - (off & 0xFFu);
        int rc;
        if (k > n) k = n;
        if (!fl_blank(src, k) && (rc = fl_write(off, src, k)) != 0) return rc;
        off += k, src += k, n -= k;
    }
    return 0;
}

static void flash_probe(void)                    /* at power-on, interrupts off: is this a chip we know */
{
    flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)()) ? 1 : 0;
}
/* ---- settings: [magic][length][crc32] then the bytes; settings_save erases the sector (~50 ms with
 * the interrupts off: the sound drops out), so save when nothing plays, not on every knob step */
#define SETTINGS_MAGIC 0x59474E44u              /* "DNGY" */
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return ~c;
}
/* (V3.0) the generative slots (SAVE's GENERATE page, grimm.c gs_*): a second record in the settings' sector, 256 bytes in: [magic][length][crc32] then GSL_LEN bytes in one write (the crc says whether a cut
 * write is whole): byte 0 the slots in use (bit s), then slot s's four tracks' GENERATE codes at 1 + 4 s + t (store.c gen_code). A settings save erases the whole sector, so it writes this record again
 * from RAM (gsl_rec); a generative save erases the sector and writes the settings as last loaded or saved (set_img: what is in the flash, not an unsaved change) and this record. Costs no sector: 32 bytes of
 * the sector's 3.8 KB spare; a flash write of ~24 ms (the erase ~17 ms, three page programs ~2.3 ms) */
#define GSL_MAGIC 0x4C534747u                   /* "GGSL" */
#define GSL_AT (SETTINGS_AT + 256u)
#define GSL_LEN 20u
static uint8_t gsl_rec[GSL_LEN];                /* the slots in RAM (all empty: zeros) */
static uint8_t set_img[256];                    /* the settings' record as the flash holds it (loaded or saved), */
static uint32_t set_img_n;                      /* .. and its length (0: none) */
static int settings_load(void *p, uint32_t n)   /* 0: loaded; else p is untouched */
{
    static uint8_t buf[256];
    uint32_t h[3];
    if (!flash_ok || n > sizeof buf || st_read(SETTINGS_AT, h, sizeof h) || h[0] != SETTINGS_MAGIC || h[1] != n)
        return -1;
    if (st_read(SETTINGS_AT + sizeof h, buf, n) || crc32(buf, n) != h[2])
        return -1;
    memcpy(p, buf, n);
    memcpy(set_img, buf, n), set_img_n = n;
    return 0;
}
static int settings_put(const void *p, uint32_t n)   /* the settings' record into the erased sector */
{
    uint32_t h[3] = {SETTINGS_MAGIC, n, 0};
    int rc;
    h[2] = crc32(p, n);
    if ((rc = fs_write(SETTINGS_AT + sizeof h, p, n)) != 0)
        return rc;
    return fs_write(SETTINGS_AT, (const uint8_t *)h, sizeof h);   /* the header last: a cut save stays invalid */
}
static int gsl_put(void)                        /* the generative record into the erased sector (none when no slot is in use: the sector's erased bytes say so) */
{
    uint8_t b[12 + GSL_LEN];
    uint32_t h[3] = {GSL_MAGIC, GSL_LEN, crc32(gsl_rec, GSL_LEN)}, k;
    if (!gsl_rec[0])
        return 0;
    memcpy(b, h, sizeof h);
    for (k = 0; k < GSL_LEN; k++) b[12 + k] = gsl_rec[k];
    return fs_write(GSL_AT, b, sizeof b);
}
static void gsl_load(void)                      /* at power-on: the slots as the flash holds them (a bad or no record: all empty) */
{
    uint8_t b[12 + GSL_LEN];
    uint32_t h[3], k;
    for (k = 0; k < GSL_LEN; k++) gsl_rec[k] = 0;
    if (!flash_ok || st_read(GSL_AT, b, sizeof b))
        return;
    memcpy(h, b, sizeof h);
    if (h[0] != GSL_MAGIC || h[1] != GSL_LEN || crc32(b + 12, GSL_LEN) != h[2] || b[12] > 15u)
        return;
    for (k = 0; k < GSL_LEN; k++) gsl_rec[k] = b[12 + k];
}
static int settings_save(const void *p, uint32_t n)   /* p in RAM, n <= 256 */
{
    uint32_t took;
    int rc;
    if (!flash_ok || n > 256u)
        return -1;
    if ((rc = fl_erase4k(SETTINGS_AT, &took)) != 0)
        return rc;
    memcpy(set_img, p, n), set_img_n = n;
    if ((rc = settings_put(p, n)) != 0)
        return rc;
    return gsl_put();   /* (the generative slots: the erase took them) */
}
static int gsl_save(void)                       /* the generative slots (gsl_rec) to the flash: the sector erased, the settings as the flash had them, this record */
{
    uint32_t took;
    int rc;
    if (!flash_ok)
        return -1;
    if ((rc = fl_erase4k(SETTINGS_AT, &took)) != 0)
        return rc;
    if (set_img_n && (rc = settings_put(set_img, set_img_n)) != 0)
        return rc;
    return gsl_put();
}

/* ---- GR!MM: the sample area (samples.c) and SysEx for the app. An erase or a write stops everything (the
 * interrupts are off, ~50 ms an erase): only while nothing sounds */
static const uint8_t *sample_flash(void) { return flash_ok ? fm1_xip_ptr(SAMPLE_AREA) : 0; }   /* 0: no flash */
static int sample_flash_erase(uint32_t off)     /* the 4 KiB sector at off (in the area) */
{
    uint32_t took;
    if (!flash_ok || (off & 0xFFFu) || off >= SAMPLE_AREA_LEN)
        return -8;
    fm1_wdt_feed();                             /* (a slot is 18 erases, RESTORE 72: the watchdog fed between) */
    return fl_erase4k(SAMPLE_AREA + off, &took);
}
static int sample_flash_write(uint32_t off, const void *p, uint32_t n)   /* p in RAM; into erased flash */
{
    if (!flash_ok || off >= SAMPLE_AREA_LEN || n > SAMPLE_AREA_LEN - off)
        return -8;
    return fs_write(SAMPLE_AREA + off, (const uint8_t *)p, n);
}
/* GR!MM's saves (store.c): sector i of SAVE_SECT, read through XIP; an erase (~50 ms) or a write stops the audio a moment */
static const uint8_t *save_flash(uint32_t i) { return flash_ok && i < SAVE_NSECT ? fm1_xip_ptr(SAVE_SECT[i]) : 0; }
static int save_flash_erase(uint32_t i)
{
    uint32_t took;
    if (!flash_ok || i >= SAVE_NSECT) return -8;
    return fl_erase4k(SAVE_SECT[i], &took);
}
static int save_flash_write(uint32_t i, uint32_t off, const void *p, uint32_t n)   /* p in RAM; into erased flash */
{
    if (!flash_ok || i >= SAVE_NSECT || off >= 4096u || n > 4096u - off) return -8;
    return fs_write(SAVE_SECT[i] + off, (const uint8_t *)p, n);
}
