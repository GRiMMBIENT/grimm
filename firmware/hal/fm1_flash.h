/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments; GR!MM changes (V3.0: the waits, the stuck chip) Copyright (C) 2026 GR!MM */
/* FM-1 SPI NOR at runtime: erase / program / read. Used only when
 * FELUCCA_FLASH is 1.
 *
 * Everything that executes while the SFC (XIP) is switched off lives in
 * .ram_text and touches only SFRs, the stack and RAM buffers: no .rodata, no
 * libcalls, no XIP-resident helpers. Call the fl_*_ram() entry points with
 * interrupts disabled. Same sequence as the AC79 SDK flash driver
 * (enter_spi_code, norflash_erase, norflash_wait_ok, exit_spi_code).
 *
 * (GR!MM V3.0) The waits. The two chips (0x856014 Puya P25Q80, 0xB36014 UC25HQ80) are not equally fast, and a slower one must not be given up on
 * early: the XIP is switched back on only when the chip is idle (code fetched from a chip still erasing is garbage). Each command's time is counted
 * from the moment it is issued. Normal limits: 500 ms an erase, 10 ms a page program; a command that finishes after its normal limit but within
 * the extended one (2 s, 50 ms) succeeds and is counted (fl_late_ops, fl_late_max_us). A chip still busy at the extended limit (or an SPI byte that
 * never completes, 2 ms) is stuck: the chip is reset (66h, 99h, then 20 ms), and the app restarts the FM-1 (FL_RESTART_ON_STUCK 1: it never goes back
 * to XIP over a chip it has had to reset; FL_ON_STUCK() counts it), the update loader (which runs from RAM, FL_RESTART_ON_STUCK 0) returns -4:
 * its session fails, the host resumes. A command first waits for the chip to be idle (a chip left busy by a restart in the middle of an erase). The
 * write-enable is retried (a busy chip ignores it). The watchdog is fed from here (every 100 ms of a wait): however long the chip takes, within the
 * extended limits, a sequence of commands never starves it. tests/flash_wait_test.c runs this code on a simulated chip (FL_SIM).
 */
#pragma once
#include <stdint.h>
#include "fm1_xip.h"
#include "fm1_flash_id.h"                     /* (GR!MM V3.0: FL_JEDEC_OK: both chips) */

#define RAMFN  __attribute__((section(".ram_text"), noinline, used))
#define RAMINL static inline __attribute__((always_inline))

/* XIP (0x02xxxxxx) -> RAM (0x01C0xxxx) is beyond the 23-bit call range:
 * call RAM code through a pointer the compiler cannot fold back. */
static inline void *fl_far(void *p) { void *volatile q = p; return q; }
#define FL_FAR(fn) ((__typeof__(&fn))fl_far((void *)&fn))

#ifndef REG32
#define REG32(a) (*(volatile uint32_t *)(a))
#endif
#define SFC_CON         REG32(0x40200u)            /* bit31 busy; [11:8] read mode */
#define SFCENC_CON      (*(volatile uint8_t *)0x40300u)  /* b0 decrypt, b1 plain window */
#define SFCENC_UNENC_H  REG32(0x40308u)            /* WO, XIP (CPU) address */
#define SFCENC_UNENC_L  REG32(0x4030Cu)            /* WO, XIP (CPU) address */
#define SPI0_CON        REG32(0x11C00u)            /* b15 PND, b14 PCLR, b12 DIR=rx */
#define SPI0_BUF        REG32(0x11C08u)
#define IOMAP_CON0      REG32(0x5101Cu)            /* b5: 1 = SFC owns the flash pins */
#define PORTD_OUT       REG32(0x500C0u)            /* PD0 = flash CS# */
#define PORTD_DIR       REG32(0x500C8u)
#define CACHE_CON       REG32(0x1EEE008u)          /* b14 = cache idle */
#ifndef T4_CNT
#define T4_CNT          REG32(0x10804u)            /* TIMER4, 24 MHz free-running */
#endif
#define FL_P33_CON      REG32(0x13E08u)            /* (V3.0) the watchdog's P33 bus, as hal/fm1_sys.h: the feed from RAM */
#define FL_P33_DAT      REG32(0x13E0Cu)
#ifndef FL_PWR_CON
#define FL_PWR_CON      REG32(0x10000u)            /* bit 4: core reset */
#endif

#define FL_XIP(off)     FM1_XIP(off)              /* fm1_xip.h */
#define FL_DATA_LO      0x00097000u                /* Felucca main store */
#define FL_DATA_HI      0x000E0000u
#define FL_GLOB_LO      0x000FC000u                /* Felucca superblock / globals */
#define FL_GLOB_HI      0x000FF000u
#define FL_OTA_LO       0x000E0000u                /* M-UPGRADE loader staging, ota.c */
#define FL_OTA_HI       0x000E5000u
/* [off, off + n) inside [lo, hi), without wrapping: off + n can overflow, and
 * the 1 MiB part ignores the high address bits, so a wrapped range lands low. */
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && \
                               (uint32_t)(n) <= (hi) - (uint32_t)(off))
/* Felucca's own store (projects, user samples; settings) */
#define FL_STORE_OK(off, n) (FL_IN(off, n, FL_DATA_LO, FL_DATA_HI) || FL_IN(off, n, FL_GLOB_LO, FL_GLOB_HI))
/* Where the RAM driver may erase / program. The app build allows only its own
 * data regions; the update loader (firmware/loader) defines its own window. */
#ifndef FL_RANGE_OK
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI))
#endif

/* (V3.0) the limits (microseconds), what a stuck chip does, what the app counts */
#define FL_ERASE_NORMAL_US 500000u
#define FL_ERASE_EXT_US    2000000u
#define FL_PROG_NORMAL_US  10000u
#define FL_PROG_EXT_US     50000u
#define FL_TX_US           2000u                   /* one SPI byte takes ~1 us: 2 ms is a controller that is stuck */
#define FL_RESET_US        20000u                  /* after 66h 99h: the chip's reset time with room to spare */
#define FL_FEED_US         100000u                 /* the watchdog fed this often inside a wait (it bites at ~8 s) */
#ifndef FL_RESTART_ON_STUCK
#define FL_RESTART_ON_STUCK 1                      /* the app restarts the FM-1; the loader (runs from RAM) returns -4 */
#endif
#ifndef FL_ON_STUCK
#define FL_ON_STUCK() ((void)0)                    /* the app: counted, its restart marked as ours (platform.c) */
#endif
#ifndef FL_RESTART
#define FL_RESTART() do { FL_PWR_CON |= 0x10u; for (;;) ; } while (0)
#endif
static volatile uint32_t fl_late_ops, fl_late_max_us;   /* commands that finished after their normal limit: how many, the longest (us) */
static volatile uint32_t fl_spi_err;               /* an SPI byte did not complete (cleared at each command) */

typedef struct { uint32_t sfc_con, spi_con; } fl_saved_t;

#ifdef FL_SIM
#define fl_csync() ((void)0)
#else
RAMINL void fl_csync(void) { __asm__ volatile("csync" ::: "memory"); }
#endif
RAMINL void fl_cache_idle(void) { while (!(CACHE_CON & 0x4000u)) ; }
RAMINL void fl_delay(uint32_t n) { volatile uint32_t i = n; while (i--) ; }
RAMINL void fl_udelay(uint32_t us) { uint32_t t0 = T4_CNT; while (T4_CNT - t0 < us * 24u) ; }

#ifdef FL_SIM
void FL_SIM_CS(int high);
int FL_SIM_XFER(void);
void FL_SIM_WDT(void);
#endif
RAMINL void fl_cs(int high)
{
    PORTD_DIR &= ~1u;
    if (high) PORTD_OUT |= 1u; else PORTD_OUT &= ~1u;
#ifdef FL_SIM
    FL_SIM_CS(high);
#endif
    fl_delay(10);
}
#define FL_P33_XFER(b) do { uint32_t n_ = 100000u; FL_P33_DAT = (b); FL_P33_CON |= 1u << 4; (void)FL_P33_CON;                             while (FL_P33_CON & (1u << 1)) if (--n_ == 0) break; } while (0)
RAMINL void fl_wdt_feed(void)                     /* the watchdog, from RAM (fm1_wdt_feed: P33 0x80 |= 0x40: op 1 | 0, the address, the bit), interrupts off */
{
#ifdef FL_SIM
    FL_SIM_WDT();
#else
    FL_P33_CON &= ~(1u << 8);
    FL_P33_CON |= 1u << 0;
    FL_P33_XFER(0x20u);
    FL_P33_XFER(0x80u);
    FL_P33_XFER(0x40u);
    FL_P33_CON &= ~((1u << 0) | (1u << 8));
#endif
}
RAMINL int fl_spi_wait(void)                      /* 0: the byte went; -1: it did not within FL_TX_US (handled by the caller: fl_spi_err) */
{
#ifdef FL_SIM
    return FL_SIM_XFER();
#else
    uint32_t t0 = T4_CNT;
    fl_csync();
    while (!(SPI0_CON & 0x8000u))
        if (T4_CNT - t0 > FL_TX_US * 24u) {
            SPI0_CON |= 0x4000u;
            return -1;
        }
    SPI0_CON |= 0x4000u;
    return 0;
#endif
}
RAMINL void fl_tx(uint8_t b)
{
    if (fl_spi_err) return;                       /* (stuck already: the rest of the command is dropped, not waited for byte by byte) */
    SPI0_CON |= 8u; SPI0_CON &= ~0x1000u;
    SPI0_BUF = b;
    if (fl_spi_wait()) fl_spi_err = 1;
    SPI0_CON &= ~8u;
}
RAMINL uint8_t fl_rx(void)
{
    uint8_t v;
    if (fl_spi_err) return 0xFFu;
    SPI0_CON |= 8u; SPI0_CON |= 0x1000u;
    SPI0_BUF = 0xFFu;
    if (fl_spi_wait()) fl_spi_err = 1;
    v = (uint8_t)SPI0_BUF;
    SPI0_CON &= ~8u;
    return v;
}
RAMINL void fl_addr(uint32_t a) { fl_tx((uint8_t)(a >> 16)); fl_tx((uint8_t)(a >> 8)); fl_tx((uint8_t)a); }
RAMINL uint8_t fl_rdsr(uint8_t cmd) { uint8_t v; fl_cs(0); fl_tx(cmd); v = fl_rx(); fl_cs(1); return v; }
RAMINL void fl_wren(void) { fl_cs(0); fl_tx(0x06); fl_cs(1); }
RAMINL int fl_wren_ok(void)                       /* write enable, tried again a few times (a chip still finishing something ignores it): 0 ok, -3 not set */
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        fl_wren();
        if (fl_rdsr(0x05) & 2u) return 0;
        fl_udelay(20u);
    }
    return -3;
}

RAMINL int fl_enter(fl_saved_t *s)
{
    uint32_t mode;
    fl_cache_idle();
    s->sfc_con = SFC_CON;
    s->spi_con = SPI0_CON;
    mode = (s->sfc_con >> 8) & 0xFu;
    if (mode == 6u || mode == 7u)                 /* continuous-read XIP: not handled here */
        return -1;
    fl_csync();
    while ((int32_t)SFC_CON < 0) ;                /* SFC idle */
    SFC_CON = 0;                                  /* XIP OFF from here on */
    IOMAP_CON0 &= ~0x20u;                         /* pins -> SPI0 / GPIO */
    SPI0_CON = 0;
    SPI0_CON = 0x1029u;                           /* SDK default */
    fl_csync();
    return 0;
}
RAMINL void fl_exit(const fl_saved_t *s)
{
    SPI0_CON = s->spi_con;
    IOMAP_CON0 |= 0x20u;
    fl_csync();
    while ((int32_t)SFC_CON < 0) ;
    SFC_CON = s->sfc_con;                         /* XIP back on */
    fl_csync();
}
RAMINL void fl_inval(uint32_t off, uint32_t len)
{
#ifndef FL_SIM
    uint32_t a = FL_XIP(off) & ~31u, e = FL_XIP(off) + len;
    fl_cache_idle();
    for (; a < e; a += 32u) {
        fl_csync();
        __asm__ volatile("flushinv [%0]" :: "r"(a) : "memory");
        fl_csync();
        fl_cache_idle();
    }
#else
    (void)off, (void)len;
#endif
}

/* The chip is waited for until it is idle: 0 (and the command's time counted late if past its normal limit), -4 at the extended limit, or at once if the SPI
 * itself is stuck. issued: T4_CNT when the command was issued. */
RAMINL int fl_wait_ready(uint32_t issued, uint32_t normal_us, uint32_t ext_us, uint32_t *took_us)
{
    uint32_t fed = T4_CNT;
    for (;;) {
        uint32_t st = fl_rdsr(0x05), now = T4_CNT, dt = (now - issued) / 24u;
        if (fl_spi_err) { *took_us = dt; return -4; }
        if (!(st & 1u)) {
            *took_us = dt;
            if (dt > normal_us) {
                fl_late_ops++;
                if (dt > fl_late_max_us) fl_late_max_us = dt;
            }
            return 0;
        }
        if (dt >= ext_us) { *took_us = dt; return -4; }
        if (now - fed >= FL_FEED_US * 24u) {
            fed = now;
            fl_wdt_feed();
        }
    }
}
RAMINL void fl_chip_reset(void)                   /* 66h, 99h: the chip stops what it was doing and is idle again */
{
    fl_spi_err = 0;
    fl_cs(0); fl_tx(0x66); fl_cs(1);
    fl_cs(0); fl_tx(0x99); fl_cs(1);
    fl_udelay(FL_RESET_US);
    fl_wdt_feed();
}
RAMINL int fl_stuck(void)                         /* the chip (or the SPI) is stuck: reset the chip; the app restarts (never back to XIP), the loader returns -4 */
{
    fl_chip_reset();
    FL_ON_STUCK();
#if FL_RESTART_ON_STUCK
    FL_RESTART();
#endif
    return -4;
}

/* ---- entry points: IRQs OFF, args/buffers in RAM ---- */

static RAMFN uint32_t fl_jedec_ram(void)                 /* 0x856014 or 0xB36014 (FL_JEDEC_OK) */
{
    fl_saved_t s; uint32_t id;
    if (fl_enter(&s)) return 0;
    fl_spi_err = 0;
    fl_cs(0); fl_tx(0x9F);
    id = (uint32_t)fl_rx() << 16; id |= (uint32_t)fl_rx() << 8; id |= fl_rx();
    fl_cs(1);
    fl_exit(&s);
    return fl_spi_err ? 0u : id;
}

static int fl_chip_ok(void) { return FL_JEDEC_OK(FL_FAR(fl_jedec_ram)()) ? 1 : 0; }   /* the chip is one of the two (GR!MM V3.0) */

static RAMFN uint32_t fl_status_ram(void)                /* SR1 | SR2 << 8 */
{
    fl_saved_t s; uint32_t v;
    if (fl_enter(&s)) return 0xFFFFFFFFu;
    fl_spi_err = 0;
    v = fl_rdsr(0x05) | ((uint32_t)fl_rdsr(0x35) << 8);
    fl_exit(&s);
    return v;
}

static RAMFN int fl_erase4k_ram(uint32_t off, uint32_t *took_us)
{
    fl_saved_t s; int rc; uint32_t t;
    if (!FL_RANGE_OK(off, 0x1000u) || (off & 0xFFFu))
        return -1;
    if (fl_enter(&s)) return -2;
    fl_spi_err = 0;
    fl_wdt_feed();
    *took_us = 0;
    if (fl_wait_ready(T4_CNT, FL_ERASE_EXT_US, FL_ERASE_EXT_US, &t))   /* (still busy with an earlier command: waited for first) */
        rc = fl_stuck();
    else if (fl_wren_ok())
        rc = -3;                                  /* WEL did not set */
    else {
        fl_cs(0); fl_tx(0x20); fl_addr(off); fl_cs(1);
        t = T4_CNT;                               /* (issued) */
        fl_inval(off, 4096u);
        rc = fl_spi_err ? -4 : fl_wait_ready(t, FL_ERASE_NORMAL_US, FL_ERASE_EXT_US, took_us);   /* generic NOR max 400 ms */
        if (rc) rc = fl_stuck();
    }
    fl_exit(&s);
    return rc;
}

static RAMFN int fl_prog_ram(uint32_t off, const uint8_t *src, uint32_t n, uint32_t *took_us)
{
    fl_saved_t s; int rc; uint32_t i, t;
    if (!FL_RANGE_OK(off, n) ||
        n == 0 || n > 256u || ((off & 0xFFu) + n) > 256u) return -1;    /* one page, no wrap */
    if (fl_enter(&s)) return -2;
    fl_spi_err = 0;
    fl_wdt_feed();
    *took_us = 0;
    if (fl_wait_ready(T4_CNT, FL_ERASE_EXT_US, FL_ERASE_EXT_US, &t))
        rc = fl_stuck();
    else if (fl_wren_ok())
        rc = -3;
    else {
        fl_cs(0); fl_tx(0x02); fl_addr(off);
        for (i = 0; i < n; i++) fl_tx(src[i]);
        fl_cs(1);
        t = T4_CNT;                               /* (issued) */
        fl_inval(off, n);
        rc = fl_spi_err ? -4 : fl_wait_ready(t, FL_PROG_NORMAL_US, FL_PROG_EXT_US, took_us);   /* generic NOR max 3 ms */
        if (rc) rc = fl_stuck();
    }
    fl_exit(&s);
    return rc;
}

static RAMFN int fl_read_ram(uint32_t off, uint8_t *dst, uint32_t n)   /* 0x0B fast read */
{
    fl_saved_t s; uint32_t i, t;
    int rc = 0;
    if (fl_enter(&s)) return -2;
    fl_spi_err = 0;
    if (fl_wait_ready(T4_CNT, FL_ERASE_EXT_US, FL_ERASE_EXT_US, &t)) {   /* (a read of a chip that is still working is garbage) */
        rc = fl_stuck();
    } else {
        fl_cs(0); fl_tx(0x0B); fl_addr(off); fl_tx(0xFF);
        for (i = 0; i < n; i++) dst[i] = fl_rx();
        fl_cs(1);
        if (fl_spi_err) rc = fl_stuck();
    }
    fl_exit(&s);
    return rc;
}

#ifndef FL_SIM
/* ---- XIP side (normal .text) ---- */

/* Once at boot, before any XIP read of the data region: map the data area
 * as an unencrypted XIP window (as the SDK's IOCTL_SET_VM_INFO does). */
static void fl_plain_window_init(void)
{
    SFCENC_CON &= (uint8_t)~2u;
    SFCENC_UNENC_L = FL_XIP(0x93000u);            /* 0x0208F000 */
    SFCENC_UNENC_H = 0x07FFFFFFu;
    SFCENC_CON |= 2u;
    __asm__ volatile("cli" ::: "memory");
    fl_inval(0x93000u, 0x100000u - 0x93000u);     /* drop any decrypted lines */
    __asm__ volatile("csync\n\tsti" ::: "memory");
}

/* GR!MM rc11: how long the interrupts stay off in one flash step (an erase ~50 ms: the key scan, the LEDs and the USB
 * audio all stand still): the longest, and how many went past 1 ms (TIMER4 ticks); the CPU command reads them */
static uint32_t fl_irq_t0, fl_irq_max, fl_irq_slow;
static inline uint32_t irq_save(void)
{
    __asm__ volatile("cli" ::: "memory");
    fl_irq_t0 = T4_CNT;
    return 0;
}
static inline void irq_restore(uint32_t f)
{
    uint32_t d = T4_CNT - fl_irq_t0;
    (void)f;
    if (d > fl_irq_max) fl_irq_max = d;
    fl_irq_slow += d > 24000u;
    __asm__ volatile("csync\n\tsti" ::: "memory");
}

static int fl_erase4k(uint32_t off, uint32_t *took_us)
{
    uint32_t f = irq_save();
    int rc = FL_FAR(fl_erase4k_ram)(off, took_us);
    irq_restore(f);
    return rc;
}

static int fl_write(uint32_t off, const uint8_t *src_ram, uint32_t n)
{
    uint32_t took;
    while (n) {
        uint32_t chunk = 256u - (off & 0xFFu);
        int rc;
        uint32_t f;
        if (chunk > n) chunk = n;
        f = irq_save();
        rc = FL_FAR(fl_prog_ram)(off, src_ram, chunk, &took);
        irq_restore(f);
        if (rc) return rc;
        off += chunk; src_ram += chunk; n -= chunk;
    }
    return 0;
}

/* Read back through XIP (needs fl_plain_window_init) and compare. */
static int fl_verify_xip(uint32_t off, const uint8_t *ref, uint32_t n)
{
    const volatile uint8_t *p = (const volatile uint8_t *)FL_XIP(off);
    uint32_t i;
    for (i = 0; i < n; i++) if (p[i] != ref[i]) return -(int)(i + 1);
    return 0;
}
#endif
