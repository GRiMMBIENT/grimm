#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: FX LOCK (grimm.c, app_main: fx_lock, FX_ON), host mode (the probe's "fxlock" line, GRIMM_LED_LOG's "led FXBL" / "led FXLIT"):
FX held + OCT- = the FX layer stays open without holding FX until HOME. What this checks:
  - FX + OCT-: locked, the PERFORM page open (stays when FX is let go), the octave not changed; the FX light blinks (asked for once, from the main loop: the key-scan tick keeps the time) and is not lit steady; a second FX + OCT- does nothing more (no toggle)
  - while locked, FX not held, every FX-held function: a track's black key tapped (GENERATE on / off on letting go), held + D#4 / F#4 / G#4 / A#4 (MODE, OCTAVE, RANGE: the same results as with FX held), the white keys G3 .. F4 (the tricks, while held),
    F3 (FREEZE); the keys with no FX function play no notes; OCT- and OCT+ do nothing (the octave stays)
  - HOME: unlocks, the HOME page, the tricks off, the light steady dark; the keys play notes again, the black keys switch nothing; HOME then cycles its pages as ever (not locked)
  - the lock stays over other pages (EDIT, then keys: still FX), HOME from there too
  - holding FX works as before: PERFORM after ~0.3 s and back when let go, the keys play notes meanwhile (the ones with no FX function), FX + OCT+ the octave up, a tap of FX the FX pages; nothing locked; the lock is not saved (nothing written)
    python3 tests/fxlock_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/fxlock")
OUT.mkdir(parents=True, exist_ok=True)
src = Path("firmware/src/grimm.c").read_text(encoding="utf-8")
PGN = [n.lower() for n in re.findall(r"PG_(\w+)", re.search(r"enum \{ (PG_SOUND.*?)NPAGE \}", src, re.S).group(1))]
PERF, HOME, MIX1 = PGN.index("perform"), PGN.index("home"), PGN.index("mix1")
FXPAGES = {PGN.index(n) for n in ("tape", "grain", "delay", "space", "master", "drive")}
OCT_DN, OCT_UP, FX, EDIT, HOMEB = 0, 1, 2, 6, 8
K = {"F#3": 1, "G#3": 3, "A#3": 5, "C#4": 8, "D#4": 10, "F#4": 13, "G#4": 15, "A#4": 17, "F3": 0, "G3": 2, "A3": 4, "B3": 6, "C4": 7, "D4": 9, "E4": 11, "F4": 12, "NOTE": 21}   # (the white keys F3 .. F4: FREEZE and the seven tricks; NOTE: a key with no FX function)
bad = 0


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  fx lock: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def run(name, ev, end):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, GRIMM_LED_LOG="1")).stdout
    pr, cur = {}, None
    for ln in out.splitlines():
        if ln.startswith("probe "):
            cur = int(ln.split()[1])
            g = ln.split(" gen ")[1].split()
            pr[cur] = dict(page=int(ln.split(" ui page ")[1].split()[0]), gen=int(g[0]), mode=[int(x) for x in g[1].split(",")],
                           oc=[int(x) for x in ln.split(" oc ")[1].split()[0].split(",")], rg=[int(x) for x in ln.split(" rg ")[1].split()[0].split(",")],
                           notes=re.search(r" notes((?: \d+:\d+)*) fx mf", ln)[1].split())
        elif ln.startswith("fxlock ") and cur is not None:
            f = [int(x) for x in ln.split()[1::2]]
            pr[cur].update(lock=f[0], pf=f[1], kd=f[2], freeze=f[3])
    bl = [(int(m[1]), int(m[2])) for m in re.finditer(r"^\s*(\d+) ms  led FXBL (\d)$", out, re.M)]
    lit = [(int(m[1]), int(m[2])) for m in re.finditer(r"^\s*(\d+) ms  led FXLIT (\d)$", out, re.M)]
    return pr, bl, lit, out


def kb(*ks):
    return sum(1 << K[k] for k in ks)


def tap(t, *ks, hold=40):                       # keys pressed together, let go
    return [(t, f"keys {kb(*ks):#x}"), (t + hold, "keys 0")]


def press_with(t, hold, k, n=1):                # a key held, another pressed n times, then let go
    ev = [(t, f"keys {kb(hold):#x}")]
    for i in range(n):
        ev += [(t + 60 + 80 * i, f"keys {kb(hold, k):#x}"), (t + 100 + 80 * i, f"keys {kb(hold):#x}")]
    return ev + [(t + 140 + 80 * n, "keys 0")]


LOCK = [(1000, f"down {FX}"), (1100, f"btn {OCT_DN}"), (1150, f"up {FX}")]
note0 = lambda p: [x for x in p["notes"]]       # noqa: E731

# ---- the baseline: FX not held, a key plays a note (octave 0), FX held + OCT+: the octave up
pr, bl, lit, _ = run("base", [(500, "probe")] + tap(1000, "NOTE") + [(1010, "probe")], 2000)
base = pr[1010]["notes"]
check("a key with no FX function plays a note (the baseline)", len(base) == 1, base)

# ---- 1. the lock
ev = [(800, "probe")] + LOCK + [(1500, "probe"), (1600, f"down {FX}"), (1650, f"btn {OCT_DN}"), (1700, f"up {FX}"), (2000, "probe")]
pr, bl, lit, out = run("lock", ev, 2500)
check("not locked at power-on; FX + OCT-: locked, the PERFORM page open (and it stays when FX is let go)", pr[800]["lock"] == 0 and pr[1500]["lock"] == 1 and pr[1500]["page"] == PERF, (pr[800]["lock"], pr[1500]["lock"], pr[1500]["page"]))
check("FX + OCT- again: still locked (no toggle)", pr[2000]["lock"] == 1 and pr[2000]["page"] == PERF)
check("the FX light blinks (asked once, from the main loop, at the lock) and is never lit steady", bl == [(bl[0][0], 1)] and 1000 <= bl[0][0] <= 1200 and not any(v for _, v in lit), (bl, lit))
pr, bl, lit, _ = run("lock2", LOCK + [(1300, f"btn {OCT_UP}"), (1400, f"btn {OCT_UP}"), (1500, f"btn {OCT_DN}"), (1600, f"btn {OCT_DN}"), (1700, "probe"),
                                       (1800, f"btn {HOMEB}"), (2000, "probe")] + tap(2200, "NOTE") + [(2210, "probe")], 3000)
check("locked: OCT- and OCT+ do nothing (after HOME the same key plays the same note: the octave never moved)", pr[1700]["lock"] == 1 and pr[2210]["notes"] == base, (pr[2210]["notes"], base))

# ---- 2. every FX-held function while locked (FX not held), the same results as with FX held
def gen_events(fx_held):
    ev = []
    t = 1500
    for sub in (tap(t, "F#3"),                                   # T1 on (let go)
                press_with(t + 300, "F#3", "D#4"),                # T1's MODE: PULSE (not switched when let go)
                press_with(t + 800, "G#3", "G#4"),                # T2's OCTAVE +1 (T2 stays off: not switched)
                press_with(t + 1300, "G#3", "A#4", 2),            # T2's RANGE 2 -> 3 -> 1
                tap(t + 1800, "D#4"),                             # no track key held: all four's MODE (the first one's next)
                tap(t + 2100, "F#3")):                            # T1 off
        ev += sub
    return ev


def with_fx(ev, lo, hi):
    return [(lo - 50, f"down {FX}")] + ev + [(hi + 50, f"up {FX}")]


pr, _, _, _ = run("fxlocked", LOCK + gen_events(0) + [(2500, "probe"), (5200, "probe")], 5500)
pr_h, _, _, _ = run("fxheld", with_fx(gen_events(0), 1500, 3800) + [(2500, "probe"), (5200, "probe")], 5500)
st = lambda p: (p["gen"], p["mode"], p["oc"], p["rg"])          # noqa: E731
check("GENERATE while locked: T1 on (tapped, let go), its MODE (key held + D#4), T2's OCTAVE and RANGE, D#4 alone: all four's MODE, then T1 off: all as with FX held",
      st(pr[2500]) == st(pr_h[2500]) and st(pr[5200]) == st(pr_h[5200]) and pr[2500]["gen"] == 1 and pr[2500]["mode"][0] == 1 and pr[2500]["oc"][1] == 1 and pr[5200]["gen"] == 0,
      (st(pr[2500]), st(pr_h[2500]), st(pr[5200]), st(pr_h[5200])))
ev = LOCK + [(1500, f"keys {kb('G3'):#x}"), (1600, "probe"), (1700, "keys 0"), (1800, "probe"), (1900, f"keys {kb('F4'):#x}"), (2000, "probe"), (2100, "keys 0"),
             (2200, f"keys {kb('F3'):#x}"), (2250, "keys 0"), (2400, "probe"), (2500, f"keys {kb('F3'):#x}"), (2550, "keys 0"), (2700, "probe")]
pr, _, _, _ = run("tricks", ev, 3000)
check("the tricks while locked: G3 held: its trick on (REVERB, bit 0), let go: off; F4: STUTTER (bit 6); F3: FREEZE on, then off", pr[1600]["pf"] == 1 and pr[1800]["pf"] == 0 and pr[2000]["pf"] == 64 and pr[2400]["freeze"] == 1 and pr[2700]["freeze"] == 0,
      (pr[1600]["pf"], pr[1800]["pf"], pr[2000]["pf"], pr[2400]["freeze"], pr[2700]["freeze"]))
pr, _, _, _ = run("nonotes", LOCK + tap(1500, "NOTE", hold=300) + [(1600, "probe")] + tap(1800, "C4") + tap(2000, "A#4") + [(2020, "probe")] + [(1900, "probe")], 2500)
check("locked: a key with no FX function plays no note (the one that plays in the baseline), nor the FX keys' (tricks and GENERATE's keys play no notes)", not pr[1600]["notes"] and not pr[1900]["notes"] and not pr[2020]["notes"],
      (pr[1600]["notes"], pr[1900]["notes"], pr[2020]["notes"]))

# ---- 3. HOME unlocks and goes to HOME; the tricks off; the keys play notes again; HOME then cycles its pages
ev = LOCK + [(1300, f"btn {EDIT}"), (1500, "probe")] + tap(1600, "F#3") + [(1800, "probe"), (1900, f"keys {kb('G3'):#x}"), (2000, "probe"), (2100, f"btn {HOMEB}"), (2300, "probe"), (2400, "keys 0"),
                                                                           (2500, "probe")] + tap(2600, "NOTE") + [(2610, "probe")] + tap(2800, "F#3") + [(3000, "probe"), (3100, f"btn {HOMEB}"),
                                                                                                                                                            (3300, "probe")]
pr, bl, lit, out = run("home", ev, 3600)
check("the lock stays over another page (EDIT): the keys still FX: F#3 tapped switched GENERATE on there", pr[1500]["lock"] == 1 and pr[1500]["page"] != PERF and pr[1500]["page"] != HOME and pr[1800]["gen"] == 1, (pr[1500]["page"], pr[1800]["gen"]))
check("a trick held (G3) when HOME is pressed: HOME unlocks, shows HOME, the trick is off at once", pr[2000]["pf"] == 1 and pr[2300]["lock"] == 0 and pr[2300]["page"] == HOME and pr[2300]["pf"] == 0, (pr[2000]["pf"], pr[2300]))
check("after it: the keys play notes (the baseline note, beside T1's generated ones), the black keys switch nothing (T1's GENERATE as it was)", base[0] in pr[2610]["notes"] and pr[3000]["gen"] == pr[1800]["gen"], (pr[2610]["notes"], pr[3000]["gen"], pr[1800]["gen"]))
check("HOME again, not locked: its pages as ever (HOME -> MIXER 1)", pr[3300]["page"] == MIX1 and pr[3300]["lock"] == 0, pr[3300]["page"])
check("the FX light: asked to blink at the lock, back to dark at HOME, never lit steady", [v for _, v in bl] == [1, 0] and not any(v for _, v in lit), (bl, lit))

# ---- 4. holding FX as before
ev = ([(500, "probe"), (600, f"down {FX}"), (1100, "probe")] + tap(1200, "NOTE", hold=300) + [(1300, "probe"), (1700, f"up {FX}"), (2000, "probe")] + [(2200, f"down {FX}"), (2300, f"btn {OCT_UP}"),
      (2400, f"up {FX}")] + tap(2600, "NOTE") + [(2610, "probe")] + [(3000, f"btn {FX}"), (3300, "probe")])
pr, bl, lit, _ = run("held", ev, 3600)
check("FX held ~0.3 s: PERFORM; let go: back where it was (HOME), nothing locked", pr[500]["page"] == HOME and pr[1100]["page"] == PERF and pr[2000]["page"] == HOME and pr[1100]["lock"] == 0 and pr[2000]["lock"] == 0,
      (pr[500]["page"], pr[1100]["page"], pr[2000]["page"]))
check("FX held: a key with no FX function still plays its note", len(pr[1300]["notes"]) == 1, pr[1300]["notes"])
check("FX held + OCT+: the octave up (the same key a note 12 higher afterwards)", len(pr[2610]["notes"]) == 1 and len(base) == 1 and
      int(pr[2610]["notes"][0].split(":")[1]) == int(base[0].split(":")[1]) + 12, (pr[2610]["notes"], base))
check("a tap of FX: one of the FX pages as ever (TAPE, GRAIN, DELAY, SPACE, MASTER, DRIVE), nothing locked", pr[3300]["page"] in FXPAGES and pr[3300]["lock"] == 0, (pr[3300]["page"], pr[3300]["lock"]))
check("no FX light blink without the lock", not [v for _, v in bl if v], bl)

# ---- 5. not saved: the same run with and without the lock writes the same (the power-on autosave of a fresh flash apart: the same sectors)
def writes(out):
    return [ln.split("flash sector")[1].split()[0] for ln in out.splitlines() if "flash sector" in ln] + [ln for ln in out.splitlines() if "settings saved" in ln]


_, _, _, o1 = run("saved1", LOCK + [(1500, "probe"), (8000, "probe")], 9000)
_, _, _, o2 = run("saved2", [(1500, "probe"), (8000, "probe")], 9000)
check("the lock writes nothing of its own: the same flash writes, no settings save, with it and without", writes(o1) == writes(o2) and "settings saved" not in o1, (writes(o1), writes(o2)))

print(f"fx lock test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
