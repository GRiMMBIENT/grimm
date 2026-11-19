/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 GR!MM */
/* The flash driver's waits (tests/run_host.sh): the real RAM driver (firmware/hal/fm1_flash.h: fl_erase4k_ram, fl_prog_ram, fl_read_ram) on a simulated SPI NOR chip behind its
 * registers (FL_SIM: the chip's bytes, its busy time, its reset, a clock that moves as the driver reads it). Built twice: as the app (a stuck chip: reset, then the FM-1 restarts; the
 * restart is caught here) and as the update loader (-DLDR: a stuck chip: reset, -4). What it checks:
 *   - the Puya-like chip (17.4 ms an erase, 2.3 ms a page), 2x, 5x of it: every command succeeds, the data is there; a command past its normal limit (10 ms a page) is counted late
 *   - an erase of 1.9 s and a page of 49 ms (inside the extended limits) succeed, counted late with their time; a sequence of four such sectors (more than the watchdog's 8 s) never goes
 *     over 150 ms between two feeds of the watchdog
 *   - an erase of 2.1 s and a page of 60 ms are stuck: the chip gets 66h then 99h, and the app restarts the FM-1 with the XIP still OFF (never switched on over the chip), the loader returns -4
 *     with the chip idle again (the next command works)
 *   - a chip still busy when a command starts is waited for; one that never ends is stuck; a write enable that needs a retry works, one that never sets is -3 (no restart, the XIP back on)
 *   - an SPI byte that never completes is handled (stuck after 2 ms, not a hang)
 *   cc -O1 -Wall -fsanitize=address,undefined -I firmware/hal -o build/host/flash_wait_test tests/flash_wait_test.c && build/host/flash_wait_test
 *   cc ... -DLDR ... (the loader's) */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FL_SIM 1
static uint64_t sim_us;                         /* the clock: every read of TIMER4 is a microsecond, a byte on the SPI two */
static uint32_t r_sfc, r_spicon, r_spibuf, r_iomap, r_portd_out, r_portd_dir, r_cache, r_p33c, r_p33d, r_pwr;
static volatile uint32_t *sim_reg(uint32_t a)
{
    switch (a) {
    case 0x40200u: return &r_sfc;
    case 0x11C00u: return &r_spicon;
    case 0x11C08u: return &r_spibuf;
    case 0x5101Cu: return &r_iomap;
    case 0x500C0u: return &r_portd_out;
    case 0x500C8u: return &r_portd_dir;
    case 0x1EEE008u: return &r_cache;
    case 0x13E08u: return &r_p33c;
    case 0x13E0Cu: return &r_p33d;
    case 0x10000u: return &r_pwr;
    default: fprintf(stderr, "the driver touched register %#x\n", a); abort();
    }
}
#define REG32(a) (*sim_reg(a))
#define T4_CNT (sim_us += 1u, (uint32_t)(sim_us * 24u))
static jmp_buf restart_jb;
static uint32_t on_stuck_n;
#define FL_ON_STUCK() (on_stuck_n++)
#define FL_RESTART() longjmp(restart_jb, 1)
#ifdef LDR
#define FL_RESTART_ON_STUCK 0
#endif
#define FL_RANGE_OK(off, n) FL_IN(off, n, 0x97000u, 0xE0000u)
#include "../firmware/hal/fm1_flash.h"

/* ---- the chip */
static struct {
    int cs, wel, armed66, spi_dead, wel_ignore, hang_next, busy_forever, reset_works;
    uint32_t cmd, nbytes, addr, plen;
    uint64_t busy_until, erase_us, prog_us;
    uint8_t page[256];
    uint32_t erases, progs, resets, wens;
    uint8_t mem[1u << 20];
    char log[64];
    uint32_t logn;
} chip;
static uint64_t wdt_last, wdt_gap, wdt_n;
static int chip_busy(void) { return chip.busy_forever || sim_us < chip.busy_until; }
static void chip_log(char c) { if (chip.logn < sizeof chip.log - 1u) chip.log[chip.logn++] = c; chip.log[chip.logn] = 0; }
void FL_SIM_WDT(void)
{
    if (wdt_last && sim_us - wdt_last > wdt_gap) wdt_gap = sim_us - wdt_last;
    wdt_last = sim_us, wdt_n++;
}
void FL_SIM_CS(int high)
{
    if (!high) { chip.cs = 1, chip.cmd = 0, chip.nbytes = 0, chip.plen = 0; return; }
    chip.cs = 0;
    if (chip.nbytes == 0) return;
    if (chip.cmd == 0x06u && !chip_busy()) {
        chip.wens++;
        if (chip.wel_ignore > 0) chip.wel_ignore--; else chip.wel = 1;
    } else if (chip.cmd == 0x66u) {
        chip.armed66 = 1, chip_log('6');
    } else if (chip.cmd == 0x99u && chip.armed66) {
        chip.armed66 = 0, chip_log('9');
        if (chip.reset_works) chip.busy_until = 0, chip.busy_forever = 0, chip.wel = 0, chip.resets++;
    } else if (chip.cmd == 0x20u && chip.nbytes >= 4u && chip.wel && !chip_busy()) {
        memset(chip.mem + (chip.addr & ~0xFFFu), 0xFF, 4096);
        chip.erases++, chip.wel = 0, chip.busy_until = sim_us + chip.erase_us;
        if (chip.hang_next) chip.busy_forever = 1, chip.hang_next = 0;
    } else if (chip.cmd == 0x02u && chip.nbytes >= 4u && chip.wel && !chip_busy()) {
        uint32_t i;
        for (i = 0; i < chip.plen; i++) chip.mem[(chip.addr & ~0xFFu) + ((chip.addr + i) & 0xFFu)] &= chip.page[i];
        chip.progs++, chip.wel = 0, chip.busy_until = sim_us + chip.prog_us;
        if (chip.hang_next) chip.busy_forever = 1, chip.hang_next = 0;
    }
}
int FL_SIM_XFER(void)
{
    uint32_t b = r_spibuf & 0xFFu, rx = r_spicon & 0x1000u;
    sim_us += 2u;
    if (chip.spi_dead) return -1;
    if (!rx) {                                   /* a byte to the chip */
        if (chip.nbytes == 0) chip.cmd = b;
        else if (chip.nbytes <= 3u && (chip.cmd == 0x20u || chip.cmd == 0x02u || chip.cmd == 0x0Bu)) chip.addr = chip.addr << 8 | b;
        else if (chip.cmd == 0x02u && chip.plen < 256u) chip.page[chip.plen++] = (uint8_t)b;
        if (chip.nbytes == 1u) chip.addr = b;
        chip.nbytes++;
    } else {                                     /* a byte from it */
        uint32_t v = 0xFFu;
        if (chip.cmd == 0x05u) v = (chip_busy() ? 1u : 0u) | (chip.wel ? 2u : 0u);
        else if (chip.cmd == 0x9Fu) v = chip.nbytes == 1u ? 0xB3u : chip.nbytes == 2u ? 0x60u : 0x14u;
        else if (chip.cmd == 0x0Bu) v = chip_busy() ? 0x00u : chip.mem[(chip.addr + chip.nbytes - 5u) & 0xFFFFFu];
        chip.nbytes++;
        r_spibuf = v;
    }
    r_spicon |= 0x8000u;
    return 0;
}

static int bad;
static void check(const char *what, int ok)
{
#ifdef LDR
    printf("  %-4s  flash wait (loader): %s\n", ok ? "ok" : "FAIL", what);
#else
    printf("  %-4s  flash wait (app): %s\n", ok ? "ok" : "FAIL", what);
#endif
    bad += !ok;
}

static void reset_sim(uint64_t erase_us, uint64_t prog_us)
{
    memset(&chip, 0, sizeof chip);
    memset(chip.mem, 0xFF, sizeof chip.mem);
    chip.erase_us = erase_us, chip.prog_us = prog_us, chip.reset_works = 1;
    r_sfc = 0x0300u, r_spicon = 0x1234u, r_iomap = 0x20u, r_cache = 0x4000u, r_portd_out = 1u;
    sim_us = 1000, wdt_last = wdt_gap = wdt_n = 0, on_stuck_n = 0;
    fl_late_ops = fl_late_max_us = 0, fl_spi_err = 0;
}
enum { RES_OK, RES_RESTART };
/* the command as the driver is called (RAM entry points): RES_RESTART if the driver restarted the FM-1 (the app) */
static int erase(uint32_t off, int *rc)
{
    uint32_t took;
    if (setjmp(restart_jb)) return RES_RESTART;
    *rc = fl_erase4k_ram(off, &took);
    return RES_OK;
}
static int prog(uint32_t off, const uint8_t *p, uint32_t n, int *rc)
{
    uint32_t took;
    if (setjmp(restart_jb)) return RES_RESTART;
    *rc = fl_prog_ram(off, p, n, &took);
    return RES_OK;
}
/* a sector: erase, then its 16 pages of data */
static int sector(uint32_t off, int *rc)
{
    static uint8_t d[4096];
    uint32_t i;
    for (i = 0; i < sizeof d; i++) d[i] = (uint8_t)(i * 7 + off / 4096u);
    if (erase(off, rc) == RES_RESTART || *rc) return RES_RESTART + (*rc != 0) * 0;
    for (i = 0; i < 4096u; i += 256u)
        if (prog(off + i, d + i, 256, rc) == RES_RESTART || *rc) return *rc ? 2 : RES_RESTART;
    return RES_OK;
}
static int data_ok(uint32_t off)
{
    uint32_t i;
    for (i = 0; i < 4096u; i++)
        if (chip.mem[off + i] != (uint8_t)(i * 7 + off / 4096u)) return 0;
    return 1;
}

int main(void)
{
    int rc = 0, r;
    uint32_t i;
    char what[200];
    /* ---- chips of different speeds: all work, the data is there; a page past 10 ms is late */
    static const struct { uint64_t e, p; const char *nm; uint32_t late_progs; } SPEED[] = {
        {17400, 2300, "the Puya's (17.4 ms an erase, 2.3 ms a page)", 0}, {35000, 4600, "twice that (35 ms, 4.6 ms)", 0}, {87000, 11500, "five times (87 ms, 11.5 ms: the pages are past 10 ms)", 16},
        {400000, 3000, "an erase of 400 ms (the worst the datasheets of such parts say), a page of 3 ms", 0}};
    for (i = 0; i < sizeof SPEED / sizeof SPEED[0]; i++) {
        reset_sim(SPEED[i].e, SPEED[i].p);
        r = sector(0x98000u, &rc);
        snprintf(what, sizeof what, "a chip of %s: the sector erased and its 16 pages programmed, the data there, %u command(s) counted late", SPEED[i].nm, SPEED[i].late_progs);
        check(what, r == RES_OK && rc == 0 && data_ok(0x98000u) && fl_late_ops == SPEED[i].late_progs && chip.resets == 0 && on_stuck_n == 0 &&
              (SPEED[i].late_progs == 0 || (fl_late_max_us >= 11400 && fl_late_max_us <= 11700)));
    }
    /* ---- inside the extended limits: success, counted; the watchdog never starved */
    reset_sim(1900000, 49000);
    r = sector(0x98000u, &rc);
    check("an erase of 1.9 s and pages of 49 ms (past the normal limits, inside the extended ones): the sector is written, 17 commands counted late, the longest 1.9 s",
          r == RES_OK && rc == 0 && data_ok(0x98000u) && fl_late_ops == 17u && fl_late_max_us >= 1899000u && fl_late_max_us <= 1902000u && chip.resets == 0);
    reset_sim(1900000, 49000);
    wdt_last = sim_us;
    for (i = 0; i < 4u; i++)
        if ((r = sector(0x98000u + i * 4096u, &rc)) != RES_OK) break;
    check("four such sectors (a project, three slots): all written, more than 8 s of waiting, and never more than 150 ms between two feeds of the watchdog",
          r == RES_OK && data_ok(0x98000u + 3u * 4096u) && sim_us - 1000u > 10000000u && wdt_gap <= 150000u);
    /* ---- past the extended limits: stuck */
    for (i = 0; i < 2u; i++) {
        reset_sim(i ? 17400 : 2100000, i ? 60000 : 2300);
        {
            static uint8_t pg[256];
            memset(pg, 0x5A, sizeof pg);
            if (i == 0) {                        /* an erase of 2.1 s */
                r = erase(0x98000u, &rc);
            } else {                             /* a page of 60 ms */
                erase(0x98000u, &rc);
                r = prog(0x98000u, pg, 256, &rc);
            }
        }
#ifdef LDR
        snprintf(what, sizeof what, "%s: stuck: the chip got 66h then 99h and is idle again, the loader gets -4 (no restart), the XIP back as it was", i ? "a page of 60 ms" : "an erase of 2.1 s");
        check(what, r == RES_OK && rc == -4 && !strcmp(chip.log, "69") && chip.resets == 1 && !chip_busy() && r_sfc == 0x0300u && on_stuck_n == 1u);
        rc = 0, chip.erase_us = 17400, chip.prog_us = 2300;   /* (the chip is as it was: the stuck command was a fault of the one time) */
        r = erase(0x99000u, &rc);
        check("and the next command works (the chip is idle)", r == RES_OK && rc == 0);
#else
        snprintf(what, sizeof what, "%s: stuck: the chip got 66h then 99h, the FM-1 restarts (counted), and the XIP was never switched on over the chip (the SFC still off)", i ? "a page of 60 ms" : "an erase of 2.1 s");
        check(what, r == RES_RESTART && !strcmp(chip.log, "69") && chip.resets == 1 && r_sfc == 0u && on_stuck_n == 1u && !chip_busy());
#endif
    }
    /* ---- a chip busy when the command starts */
    reset_sim(17400, 2300);
    chip.busy_until = sim_us + 300000u;
    r = erase(0x98000u, &rc);
    check("a chip still busy with something (300 ms) when an erase starts is waited for, then the erase goes", r == RES_OK && rc == 0 && chip.erases == 1 && chip.resets == 0);
    reset_sim(17400, 2300);
    chip.busy_forever = 1;
    r = erase(0x98000u, &rc);
#ifdef LDR
    check("a chip that never leaves busy is stuck before anything is sent (reset; -4)", r == RES_OK && rc == -4 && chip.resets == 1 && chip.erases == 0);
#else
    check("a chip that never leaves busy is stuck before anything is sent (reset, the FM-1 restarts)", r == RES_RESTART && chip.resets == 1 && chip.erases == 0 && r_sfc == 0u);
#endif
    reset_sim(17400, 2300);
    chip.busy_until = sim_us + 100000u;
    {
        uint8_t buf[8];
        uint32_t took;
        int rr;
        memset(chip.mem + 0x98000, 0x3C, 8);
        rr = setjmp(restart_jb) ? -99 : fl_read_ram(0x98000u, buf, 8);
        (void)took;
        check("a read of a chip that is still busy (100 ms) waits for it and reads what is there", rr == 0 && buf[0] == 0x3C && buf[7] == 0x3C);
    }
    /* ---- the write enable */
    reset_sim(17400, 2300);
    chip.wel_ignore = 2;
    r = erase(0x98000u, &rc);
    check("a write enable the chip ignores twice is tried again: the erase goes (3 WREN sent)", r == RES_OK && rc == 0 && chip.erases == 1 && chip.wens == 3u);
    reset_sim(17400, 2300);
    chip.wel_ignore = 1000;
    r = erase(0x98000u, &rc);
    check("a write enable that never sets: -3 after four tries, no reset, no restart, the XIP back on as it was", r == RES_OK && rc == -3 && chip.erases == 0 && chip.resets == 0 && r_sfc == 0x0300u && on_stuck_n == 0);
    /* ---- the SPI */
    reset_sim(17400, 2300);
    chip.spi_dead = 1;
    {
        uint64_t t0 = sim_us;
        r = erase(0x98000u, &rc);
#ifdef LDR
        check("an SPI byte that never completes: handled (stuck after 2 ms, not 256 of them), -4 for the loader", r == RES_OK && rc == -4 && sim_us - t0 < 60000u);
#else
        check("an SPI byte that never completes: handled (stuck after 2 ms), the FM-1 restarts; the time spent is short", r == RES_RESTART && sim_us - t0 < 60000u);
#endif
    }
    printf("flash wait test (%s): %s\n",
#ifdef LDR
           "loader",
#else
           "app",
#endif
           bad ? "FAILED" : "passed");
    return bad ? 1 : 0;
}
