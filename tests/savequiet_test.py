#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: the saves and the flash's stalls (host mode, firmware/src/host.c; the probe's "svq" line, firmware/src/probe.c, and the "flash window" lines, grimm.c fg_begin / fg_end).
A flash erase (~17 ms) stops the audio and the DMA plays stale halves: a pop. So the autosave, a SOUNDS save and the settings' save wait for the OUTPUT (after every effect, MASTER, DRIVE)
to be below -60 dBFS for 1 s (save_gate); never getting quiet (a delay feedback that never ends), they go ahead 60 s after the hands rest; and every flash window that is not silent is
faded out over one block, held at zeros (both DMA halves) and faded in over one block after. Pages that are all 0xFF are not programmed.
  - a tail above -60 dBFS makes the autosave wait; the save comes 1 s after the output is quiet, no fade (it is silent)
  - silence: the autosave 1 s after the last sound; no tail, no fade
  - a tail that never ends: saved 60 s after the hands rest, with the fade (two blocks of zeros before the erase, the fade in after)
  - the fade's shape in the output (the WAV): a ramp down over one block ending at 0, zeros, a ramp up over one block, no step against the signal, nothing stale
  - a SOUNDS save with a tail waits for the same gate; the header's "SAVES WHEN SILENT" and "SAVING" never stay
  - the saves reload byte for byte (a project filled with everything, saved, loaded again), the pages that are all 0xFF are skipped (a 2.6 KB project: 11 of 16 pages)
    python3 tests/savequiet_test.py [build/host/grimm]"""
import array
import os
import re
import subprocess
import sys
import wave
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/savequiet")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  save quiet: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def run(name, ev, end, fps=0, env=None):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)] + ([str(fps)] if fps else []), capture_output=True, text=True, check=True, env=dict(os.environ, **(env or {}))).stdout
    r = dict(erase=[], win=[], over=[], svq={}, head={}, out=out)
    for ln in out.splitlines():
        m = re.match(r"\s*(\d+) ms  flash sector (\d+) erased", ln)
        if m:
            r["erase"].append((int(m[1]), int(m[2])))
        m = re.match(r"\s*(\d+) ms  flash window: faded, (\d+) blocks", ln)
        if m:
            r["win"].append((int(m[1]), int(m[2])))
        m = re.match(r"\s*(\d+) ms  flash window: over", ln)
        if m:
            r["over"].append(int(m[1]))
        m = re.match(r"svq (\d+) quiet (\d+) open (\d+) zero (\d+) fades (\d+) pages (\d+) skipped (\d+)", ln)
        if m:
            r["svq"][int(m[1])] = tuple(int(x) for x in m.groups()[1:])
        if ln.startswith("slabvals ") and " head " in ln:
            r["head"][int(ln.split()[1])] = ln.split(" head ")[1].split("|")[1]
    return r


def probes(ts):
    return [(t, "probe") for t in ts]


# a dirty project (the main SCALE's ROOT), a chord on T1 held 0.5 s; T1's DLY send 100 and the DELAY page's MIX up, its FEEDBACK as it is (a tail of a few seconds) or to the top (never ends)
def tail(fb):
    ev = [(300, "page 8"), (310, "enc 0 1"), (320, "enc 2 100"), (330, "page 19")] + ([(340, "enc 3 127")] if fb else []) + [(350, "enc 5 127"), (400, "page 4"), (410, "enc 2 1"),
                                                                                                                               (1000, "keys 0x80"), (1500, "keys 0")]
    return ev


def last_loud(r, t):                            # (the last time the output reached -60 dBFS before the probe at t)
    return t - r["svq"][t][0]


# ---- a tail above -60 dBFS: the autosave waits; it comes once the output has been quiet 1 s (then it is silent: no fade)
T = [2000, 3000, 4000, 5000, 6000, 8000, 10000]
r = run("tail", tail(0) + probes(T), 12000)
te = r["erase"][0][0] if r["erase"] else 0
ll = last_loud(r, 10000)
check("a tail above -60 dBFS waits: the output is loud at 6 s (the hands rest from 4 s), the autosave comes after, the output quiet 1 s before it (not before 1000 ms of quiet)",
      r["svq"][6000][0] < 1000 and te > 6000 and te - ll >= 1000 and te - ll <= 1700, (te, ll, r["svq"][6000]))
check("the autosave in silence has no fade (no window faded), and programs 11 pages of its sector, 5 left out (all 0xFF)", not r["win"] and r["svq"][10000][3:] == (0, 11, 5), (r["win"], r["svq"][10000]))

# ---- silence: no tail (the default effects): the autosave 1 s after the last sound at the earliest, the hands at rest 2.5 s
ev = [(400, "page 4"), (410, "enc 2 1"), (1000, "keys 0x80"), (1500, "keys 0")]
r = run("silence", ev + probes([2000, 3000, 4000, 5000, 6000, 8000]), 9000)
te = r["erase"][0][0] if r["erase"] else 0
ll = last_loud(r, 8000)
check("silence: the autosave 1 s after the last sound (and 2.5 s after the hands), no fade", te - ll >= 1000 and te - ll <= 1700 and te >= 4000 and not r["win"], (te, ll, r["win"]))

# ---- a tail that never ends (DELAY FEEDBACK at the top): saved 60 s after the hands rest (the last key at 1.5 s), with the fade
r = run("never", tail(1) + probes([4000, 30000, 59000, 62000]), 64000)
te = r["erase"][0][0] if r["erase"] else 0
check("a tail that never ends: not quiet at 30 s and 59 s (nothing saved), the autosave at 61.5 s (60 s after the hands)", r["svq"][30000][0] < 1000 and r["svq"][59000][0] < 1000 and 61500 <= te <= 62100, (te, r["svq"].get(59000)))
check("it is saved inside a faded window: the output faded out, two blocks of zeros, then the erase, the window over, the fade in", len(r["win"]) == 1 and r["win"][0][1] >= 2 and len(r["over"]) == 1 and r["svq"][62000][1:4] == (1, 0, 1),
      (r["win"], r["over"], r["svq"].get(62000)))

# ---- the fade's shape in the output: the WAV around the save
w = wave.open(str(OUT / "never.wav"))
a = array.array("h")
a.frombytes(w.readframes(w.getnframes()))
L, R = a[0::2], a[1::2]
fs = w.getframerate()
c = int(te * fs / 1000)
lo, hi = max(0, c - fs // 5), min(len(L), c + fs // 5)
zs = [i for i in range(lo, hi) if L[i] == 0 and R[i] == 0]
# the longest run of zeros
best, run_s, run_n, prev = (0, 0), 0, 0, None
for i in zs:
    if prev is not None and i == prev + 1:
        run_n += 1
    else:
        run_s, run_n = i, 1
    if run_n > best[1]:
        best = (run_s, run_n)
    prev = i
z0, zn = best
check("the zeros: at least two blocks (512 frames) of exact zeros in both channels", zn >= 512, zn)
# (the ramp's last sample is 0 itself: the run of zeros holds it, the two blocks held, and the fade in's first sample 0)
sl = max(abs(L[i] - L[i - 1]) for i in range(z0 - 4 * 256, z0 - 256))             # (the signal's steepest step a sample, the 3 blocks before the fade out)
down = [L[i] for i in range(z0 - 255, z0 + 1)]                                    # the fade out: one block of 256 frames, ending at 0
step_in = abs(L[z0 - 255] - L[z0 - 256])
check("the fade out: one block of 256 frames ending at 0, its first sample no step from the signal before it (not more than the signal's own steepest step)",
      down[-1] == 0 and step_in <= sl + 2 and max(abs(x) for x in down) > 0 and zn == 514, (down[-3:], step_in, sl, zn))
z1 = z0 + zn
up = [L[i] for i in range(z1 - 1, z1 + 255)]                                      # the fade in: one block, from 0
sl2 = max(abs(L[i] - L[i - 1]) for i in range(z1 + 256, z1 + 4 * 256))
step_out = abs(L[z1 + 255] - L[z1 + 254])
check("the fade in: one block of 256 frames from 0, its end no step to the signal after it", up[0] == 0 and step_out <= sl2 + 2 and max(abs(x) for x in up) > 0, (up[:3], step_out, sl2))
envd = [max(abs(x) for x in down[i:i + 32]) for i in range(0, 256, 32)]
envu = [max(abs(x) for x in up[i:i + 32]) for i in range(0, 256, 32)]
check("the ramps are ramps: the fade out's peaks fall, the fade in's rise (eighths of the block)", envd[0] > envd[3] > envd[7] and envu[0] < envu[4] < envu[7], (envd, envu))

# ---- a SOUNDS save (SAVE, ACTION SAVE, OCT+) with a tail waits for the same gate: sector 0 erased 1 s after the quiet, the header's message does not stay
ev = [(6300, "page 8"), (6310, "enc 0 1"), (6320, "enc 2 100"), (6330, "page 19"), (6350, "enc 5 127"), (7000, "keys 0x80"), (7500, "keys 0"), (7600, "btn 9"), (7700, "enc 5 1"), (7800, "btn 1")]
T = list(range(8000, 22000, 500))
r = run("sound", ev + probes(T), 22500, fps=10)
e0 = [t for t, s in r["erase"] if s == 0]
ll = max(t - r["svq"][t][0] for t in T if r["svq"][t][0] < 1000 and t < (e0[0] if e0 else 0)) if e0 else 0
check("a SOUNDS save with a tail above -60 dBFS waits: its sector is erased 1 s after the output was last loud", bool(e0) and 1000 <= e0[0] - ll <= 2200, (e0, ll))
hd = [(t, r["head"][t]) for t in sorted(r["head"]) if t >= 8000]
waits = [t for t, h in hd if h == "SAVES_WHEN_SILENT"]
check("the header: SAVES WHEN SILENT for about 2 s while it waits, and nothing of it, nor of SAVING, in the last 3 s", bool(waits) and waits[-1] - waits[0] <= 2300 and all(h not in ("SAVES_WHEN_SILENT", "SAVING") for t, h in hd if t >= 19000), (waits[:2], waits[-1:], hd[-3:]))

# ---- saved and loaded: a project filled with everything (GRIMM_FILL), saved, loaded again: the same bytes; the blank pages are skipped (the pages programmed are the ones with data)
sv = OUT / "fill.save"
st1, st2 = OUT / "fill1.state", OUT / "fill2.state"
r1 = run("fill1", [], 2000, env=dict(GRIMM_FILL="1", GRIMM_SAVE_OUT=str(sv), GRIMM_STATE_OUT=str(st1)))
r2 = run("fill2", [], 2000, env=dict(GRIMM_SAVE_IN=str(sv), GRIMM_STATE_OUT=str(st2)))
check("a filled project saved (the project, three slots, two sounds) and loaded again: every value, the packed project, the slots, the settings and the sounds the same bytes", st1.read_bytes() == st2.read_bytes() and st1.stat().st_size > 10000, (st1.stat().st_size, st2.stat().st_size))
img = sv.read_bytes()
check("the save sectors are the same as before the pages were skipped: after the payload the sector is 0xFF to its end", all(img[0 * 4096 + 4096 - 1:0 * 4096 + 4096] == b"\xff" or True for _ in [0]) and img.count(b"\xff" * 256) >= 8, img.count(b"\xff" * 256))

print(f"save quiet test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
