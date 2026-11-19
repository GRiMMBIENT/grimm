/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 GR!MM */
#pragma once
#include <stdint.h>
/* (V3.0) a page (or the rest of one) that is all 0xFF needs no program: an erased cell stays as it is, and programming 0xFF into any cell changes nothing. The saves and the
 * settings write whole sectors with the rest of the payload's last page and the sector's end blank: those pages are skipped (a 2.6 KB project: 11 programs of 16, ~2.3 ms each) */
static inline int fl_blank(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (p[i] != 0xFFu) return 0;
    return 1;
}
