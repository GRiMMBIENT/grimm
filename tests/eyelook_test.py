#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0's EYE HOME: the eye looks at the track you work on (tests/run_host.sh; host mode's frames, 20 a second).
A track's VOLUME changed (KNOB 1, or a MIDI-learned CC) or the selected track changed (ALGORITHM), on HOME: the pupil glides to that track's candle
(T1 far left .. T4 far right, down a little), a cell at a time and never a jump, holds ~2 s after the last change, then goes back to the eye's own
animation the same way; dozing is woken by it; what was changed on another page, or a project coming in (several VOLUMEs at once), is no news.
The pupil is measured in the frames themselves: the black pixels inside the eye's white (cells 3 .. 12 of 16, rows 1 .. 6 of 8: nothing else is black there).
  python3 tests/eyelook_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

EXE = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/host/eyelook")
OUT.mkdir(parents=True, exist_ok=True)
BOOT, FPS = 6000, 20
ALGORITHM, KNOB1, HOME_BTN = 1, 2, 8
EX, EY = 80, 39                                   # (the eye's top left, 5 px a cell)
bad = 0


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  eyelook: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def film(name, ev, end, env=None):
    for f in OUT.glob(f"{name}-*.ppm"):
        f.unlink()
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{BOOT + t} {s}\n" for t, s in sorted(ev, key=lambda e: e[0])) + f"{BOOT + end} end\n")
    subprocess.run([EXE, str(OUT / name), str(path), str(FPS)], capture_output=True, check=True, env=dict(os.environ, **(env or {})))
    return lambda ms: (OUT / f"{name}-{(BOOT + ms) * FPS // 1000 + 1:05d}.ppm").read_bytes()


def decode(ppm):
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+\d+\s", ppm)
    return int(m.group(1)), ppm[m.end():]


def eye(ppm):
    """-> (pupil x centre, y centre in px, its pixels, the lit pixels of the eye's top row)"""
    w, d = decode(ppm)
    px = lambda x, y: tuple(d[3 * (y * w + x):3 * (y * w + x) + 3])
    black = px(EX, EY)                                # (a corner cell of the eye's box: the background)
    sx = sy = n = 0
    for y in range(EY + 5, EY + 35):
        for x in range(EX + 15, EX + 65):
            if px(x, y) == black:
                sx += x
                sy += y
                n += 1
    top = sum(px(x, y) != black for y in range(EY, EY + 5) for x in range(EX + 20, EX + 60))
    return ((sx / n, sy / n, n, top) if n else (None, None, 0, top))


def series(fr, t0, t1):
    """-> [(ms, x, y)] of the frames where the pupil is seen (not hidden by a blink)"""
    res = []
    for ms in range(t0, t1 + 1, 1000 // FPS):
        x, y, n, top = eye(fr(ms))
        if n == 75:                               # (the whole pupil: 3 cells of 25 px; a blink's shut lids hide it)
            res.append((ms, x, y, top))
    return res


def at(s, ms):
    """the last frame at or before ms"""
    return [r for r in s if r[0] <= ms][-1]


CELL = 5.0
NEUTRAL = (EX + 5 * (5 + 8 / 3) + 2, EY + 20.33)   # (the pupil's centre awake and at rest: its three cells (row 1: the iris's 4th of 6, row 2: the 3rd and 4th), 5 cells in from the eye's left)


def cell(x):
    return (x - NEUTRAL[0]) / CELL


# ---- KNOB 1 on T1, then ALGORITHM to T4 and KNOB 1 on T4, on HOME
ev = [(7000, f"enc {KNOB1} -10"), (13000, f"enc {ALGORITHM} 3"), (14500, f"enc {KNOB1} -10")]
fr = film("knob", ev, 19300)
s = series(fr, 1000, 19000)
check("(the eye at the start: silent since the boot, so dozing: the lids down)", at(s, 6500)[3] == 0)
t1 = at(s, 8000)
check("a volume change on T1: the pupil ends at the left (3 cells), down a cell", abs(cell(t1[1]) + 3) < 0.2 and abs((t1[2] - NEUTRAL[1]) / CELL - 1) < 0.2,
      f"{cell(t1[1]):.2f} cells, y {(t1[2] - NEUTRAL[1]) / CELL:.2f}")
g = [r for r in series(fr, 7000, 8200)]
steps = [abs(b[1] - a[1]) for a, b in zip(g, g[1:])]
check("... gliding: a cell at a time, never a jump", g and max(steps) <= CELL + 0.5, f"steps {steps}")
check("... held until ~2 s after the change (8.9 s: still at the left)", abs(cell(at(s, 8900)[1]) + 3) < 0.2, f"{cell(at(s, 8900)[1]):.2f}")
back = series(fr, 9000, 10300)
steps = [abs(b[1] - a[1]) for a, b in zip(back, back[1:])]
check("... then back to the eye's own animation, a cell at a time (rest by 10.3 s)",
      abs(cell(at(s, 10300)[1])) < 0.2 and abs(at(s, 10300)[2] - NEUTRAL[1]) < 0.5 and max(steps) <= CELL + 0.5,
      f"{cell(at(s, 10300)[1]):.2f}, steps {steps}")
doze = at(s, 12900)
check("dozing (silent since 7 s): the lids are down (the eye's top row dark)", doze[3] == 0, f"{doze[3]}")
t4 = at(s, 14000)
check("ALGORITHM to T4 while dozing: it wakes (lids up) and the pupil is at the right (3 cells), down a cell",
      abs(cell(t4[1]) - 3) < 0.2 and abs((t4[2] - NEUTRAL[1]) / CELL - 1) < 0.2 and any(r[3] > 0 for r in s if 13300 <= r[0] <= 14200),
      f"{cell(t4[1]):.2f} cells, y {(t4[2] - NEUTRAL[1]) / CELL:.2f}, top {[r[3] for r in s if 13300 <= r[0] <= 14200]}")
check("... a volume change on T4 keeps it there (the hold runs from the last change: 16.3 s still at the right)", abs(cell(at(s, 16300)[1]) - 3) < 0.2,
      f"{cell(at(s, 16300)[1]):.2f}")
check("... and ~2 s after it, it is back (18 s)", abs(cell(at(s, 18000)[1])) < 0.2 and abs(at(s, 18000)[2] - NEUTRAL[1]) < 0.5, f"{cell(at(s, 18000)[1]):.2f}")
g = series(fr, 16400, 17800)
steps = [abs(b[1] - a[1]) for a, b in zip(g, g[1:])]
check("... gliding back from the right to the middle: every position on the way (3, 2, 1, 0 cells), a cell at a time",
      {round(cell(r[1])) for r in g} >= {3, 2, 1, 0} and max(steps) <= CELL + 0.5, f"{sorted({round(cell(r[1])) for r in g})} steps {steps}")

# ---- ALGORITHM alone (T2, then T3: -1, +1 cells), KNOB 1 on a track while the eye looks at another one's turns it there
ev = [(7000, f"enc {ALGORITHM} 1"), (9500, f"enc {ALGORITHM} 1"), (12500, f"enc {ALGORITHM} -1")]
fr = film("sel", ev, 14800)
s = series(fr, 1000, 14500)
check("ALGORITHM to T2: the pupil goes to its candle (1 cell left of the middle); to T3: 1 cell right",
      abs(cell(at(s, 8400)[1]) + 1) < 0.2 and abs(cell(at(s, 11200)[1]) - 1) < 0.2, f"{cell(at(s, 8400)[1]):.2f} {cell(at(s, 11200)[1]):.2f}")
check("... ALGORITHM back to T2: 1 cell left again", abs(cell(at(s, 14400)[1]) + 1) < 0.2, f"{cell(at(s, 14400)[1]):.2f}")

# ---- a MIDI-learned CC for T3's VOLUME (MIXER 1's LEVEL link, as tests/levels_test.py makes it)
st = bytearray(170)
st[6], st[167] = 1, 3
st[7:12] = bytes([20, 8, 0, 2, 0])                # (CC 20 -> MIXER 1 (page 8), knob 0 (LEVEL), T3)
(OUT / "link.bin").write_bytes(bytes(st))
fr = film("cc", [(7000, "midi 0xB0 20 40"), (7500, "midi 0xB0 20 80")], 11800, env={"GRIMM_SETTINGS_IN": str(OUT / "link.bin")})
s = series(fr, 1000, 11500)
check("a MIDI-learned CC for T3's VOLUME: the pupil goes to T3's candle (1 cell right), holds ~2 s from the last CC, then rests",
      abs(cell(at(s, 8300)[1]) - 1) < 0.2 and abs(cell(at(s, 9400)[1]) - 1) < 0.2 and abs(cell(at(s, 11400)[1])) < 0.2,
      f"{cell(at(s, 8300)[1]):.2f} {cell(at(s, 9400)[1]):.2f} {cell(at(s, 11400)[1]):.2f}")

# ---- a volume changed on another page (LEVELS: HOME's 4th page) is no news when HOME is back
ev = [(7000, f"btn {HOME_BTN}"), (7200, f"btn {HOME_BTN}"), (7400, f"btn {HOME_BTN}"), (7600, f"enc {KNOB1} -30"), (7800, f"btn {HOME_BTN}")]
s = series(film("away", ev, 9800), 1000, 9500)
c = series(film("away-control", [e for e in ev if "enc" not in e[1]], 9800), 1000, 9500)   # (the same without the volume change: the eye's own animation, as the clock and the random numbers run the same)
check("a volume changed on LEVELS: back on HOME the eye does not look (its pupil moves as it does without the change)",
      s == c and len(s) > 40, f"{len(s)} {len(c)}")

sys.exit(1 if bad else 0)
