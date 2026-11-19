#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: GENERATE is saved with the project (firmware/src/store.c gen_pk, gen_uk): per track on / off, MODE, OCTAVE, RANGE, in the bit 7 of eight bytes of its FM patch (no record grows, no OBJ_VER / SLS_VER).
Host mode (firmware/src/host.c, its probe's "gen" and "srcs", GRIMM_SAVE_OUT / GRIMM_SAVE_IN: the flash as one run leaves it, the next one loads it):
  - the autosave: T1 on, T2 on PULSE OCT +1 RANGE 3, T3 off but STORM OCT -3 RANGE 1, T4 as it is; a power-off and on: every track the same (all four tracks muted meanwhile, so the project is silent and the autosave comes at once)
  - a track that loads with GENERATE on generates as if switched on by hand: unmuted, T1 and T2 play generated notes within their own range (T1 C3 .. B4, T2 C4 .. B6), T3 and T4 nothing; the patterns untouched
  - the project differs from one saved without GENERATE only in those bits (the same FM patch values, everything else byte for byte)
  - NEW: all off, DRIFT, OCTAVE 0, RANGE 2; project slots A-D carry none of it any more: a slot recalled (PROJECTS: LOAD, SAVE held + F3, while playing at the bar) leaves every track's GENERATE as it is;
    the bits V3.0-d97f1 wrote into slots are ignored on recall and written 0 when saved again
  - an older project loads with everything off and the defaults: GR!MM 1.0's saves, and a V3.0 save from before this (tests/data/v3-pregen-saves.bin, filled with everything, loaded to the byte as that firmware loaded it)
  - undo (EDIT + OCT-) restores it with the other project settings
    python3 tests/gensave_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/gensave")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0
SRC_GEN = 3
K = {"F#3": 1, "G#3": 3, "A#3": 5, "C#4": 8, "D#4": 10, "F#4": 13, "G#4": 15, "A#4": 17}
GX_POS = [3, 4, 5, 6, 8, 9, 10, 11]             # (store.c: the FM patch's bytes whose bit 7 holds the GENERATE byte)


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  gen save: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def run(name, ev, end, env=None):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, **(env or {}))).stdout
    pr = {}
    for ln in out.splitlines():
        if ln.startswith("probe "):
            ms = int(ln.split()[1])
            g = ln.split(" gen ")[1].split()
            pr[ms] = dict(gen=int(g[0]), mode=[int(x) for x in g[1].split(",")], oc=[int(x) for x in ln.split(" oc ")[1].split()[0].split(",")],
                          rg=[int(x) for x in ln.split(" rg ")[1].split()[0].split(",")], ph=ln.split(" ph ")[1].split()[0],
                          srcs=[tuple(int(x) for x in s.split(":")) for s in ln.split(" srcs")[1].split(" /srcs")[0].split()],
                          mute=int(ln.split(" mute ")[1].split()[0]), page=int(ln.split(" ui page ")[1].split()[0]))
    saves = [(int(m[1]), int(m[2])) for m in re.finditer(r"\s*(\d+) ms  flash sector (\d+) erased \(a save\)", out)]
    return pr, saves, out


def state(p):
    return (p["gen"], p["mode"], p["oc"], p["rg"])


def tap(t, k):                                  # FX held, a key tapped (a track's key: let go switches it)
    return [(t, "down 2"), (t + 20, f"keys {1 << K[k]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")]


def press_with(t, hold, k, n=1):                # FX held, a track's key held, another key pressed n times
    ev = [(t, "down 2"), (t + 20, f"keys {1 << K[hold]:#x}")]
    for i in range(n):
        ev += [(t + 60 + 80 * i, f"keys {1 << K[hold] | 1 << K[k]:#x}"), (t + 100 + 80 * i, f"keys {1 << K[hold]:#x}")]
    return ev + [(t + 140 + 80 * n, "keys 0"), (t + 160 + 80 * n, "up 2")]


def mute_all(t):                                # GLO held + white keys 1..4 (F3, A3, C4, D#4's white neighbours: bits 0, 2, 4, 6): T1 .. T4 muted
    ev = [(t, "down 7")]
    for i, b in enumerate((0, 2, 4, 6)):
        ev += [(t + 40 + 80 * i, f"keys {1 << b:#x}"), (t + 80 + 80 * i, "keys 0")]
    return ev + [(t + 400, "up 7")]


def unmute(t, w):                               # GLO + white key w + 1: that track's mute toggled
    return [(t, "down 7"), (t + 40, f"keys {1 << (0, 2, 4, 6)[w]:#x}"), (t + 80, "keys 0"), (t + 120, "up 7")]


SET = (tap(800, "F#3") + tap(1100, "G#3") + press_with(1400, "G#3", "D#4") + press_with(1900, "G#3", "G#4") + press_with(2400, "G#3", "A#4") +
       press_with(3000, "A#3", "D#4", 2) + press_with(3700, "A#3", "F#4", 3) + press_with(4600, "A#3", "A#4", 2))   # (after the mutes: GLO held takes the keys)
WANT = (3, [0, 1, 2, 0], [0, 1, -3, 0], [2, 3, 1, 2])   # T1, T2 on; PULSE on T2, STORM on T3; OCTAVE +1 on T2, -3 on T3; RANGE 3 on T2, 1 on T3

# ---- 1. the autosave: set everything with the tracks muted (silence: the autosave comes 2.5 s after the hands rest), then a power-off and on
ev = mute_all(150) + SET + [(5600, "probe"), (14000, "probe")]
pr, saves, out = run("a", ev, 15000, env=dict(GRIMM_SAVE_OUT=str(OUT / "a.save")))
check("the keys set it: T1 on, T2 on PULSE OCT +1 RANGE 3, T3 off STORM OCT -3 RANGE 1, T4 as it is", state(pr[5600]) == WANT, state(pr[5600]))
check("the autosave comes by itself after it (the project is silent), the flash written", any(ms > 5600 for ms, _ in saves), saves)
ev = [(6500, "probe")]
pr2, _, _ = run("a2", ev, 7000, env=dict(GRIMM_SAVE_IN=str(OUT / "a.save")))
check("after a power-off and on every track is as it was: on / off, MODE, OCTAVE, RANGE (T3 off, its MODE, OCTAVE, RANGE kept)", state(pr2[6500]) == WANT, state(pr2[6500]))
check("the patterns are as saved (their hashes the same)", pr2[6500]["ph"] == pr[14000]["ph"], (pr2[6500]["ph"], pr[14000]["ph"]))

# ---- 2. a track loaded with GENERATE on generates as if switched on by hand (the tracks were muted: unmute T1 and T2)
ev = unmute(6300, 0) + unmute(6600, 1) + [(7000 + 100 * i, "probe") for i in range(60)]
pr3, _, _ = run("a3", ev, 13500, env=dict(GRIMM_SAVE_IN=str(OUT / "a.save")))
n = {t: [x for p in pr3.values() for s, tt, x in p["srcs"] if s == SRC_GEN and tt == t] for t in (1, 2, 3, 4)}
check("loaded with GENERATE on: T1 and T2, unmuted, play generated notes by themselves; T3, T4 (off) none", len(n[1]) > 5 and len(n[2]) > 5 and not n[3] and not n[4], {t: len(v) for t, v in n.items()})
check("T1's notes in its range (OCTAVE 0, RANGE 2: C3 .. B4), T2's in its own (OCTAVE +1, RANGE 3: C4 .. B6)",
      n[1] and n[2] and all(48 <= x <= 71 for x in n[1]) and all(60 <= x <= 95 for x in n[2]), (min(n[1] or [0]), max(n[1] or [0]), min(n[2] or [0]), max(n[2] or [0])))

# ---- 3. the project is the same with or without it, but those bits (the loaded project, packed again, as the state file has it)
def work_bytes(path):                           # the packed project (the lines after "work N": 32 bytes a line, to the next label)
    lines = Path(path).read_text().splitlines()
    i = next(k for k, ln in enumerate(lines) if ln.startswith("work "))
    h = ""
    for ln in lines[i + 1:]:
        if not re.fullmatch(r"[0-9a-f]+", ln.strip()):
            break
        h += ln.strip()
    return bytes.fromhex(h)


run("b1", mute_all(150) + [(6500, "probe")], 7000, env=dict(GRIMM_FILL="1", GRIMM_SAVE_OUT=str(OUT / "b1.save")))       # (a filled project, no GENERATE, muted)
run("b2", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN=str(OUT / "b1.save"), GRIMM_STATE_OUT=str(OUT / "b2.state")))
ev = tap(400, "F#3") + press_with(700, "F#3", "G#4", 2) + press_with(1300, "F#3", "A#4") + [(2500, "probe")]
pr, saves, _ = run("b3", ev, 12000, env=dict(GRIMM_SAVE_IN=str(OUT / "b1.save"), GRIMM_SAVE_OUT=str(OUT / "b3.save")))
check("T1 on, OCTAVE +2, RANGE 3 set on a filled project (the others as they were)", state(pr[2500]) == (1, [0, 0, 0, 0], [2, 0, 0, 0], [3, 2, 2, 2]), state(pr[2500]))
pr, _, _ = run("b4", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN=str(OUT / "b3.save"), GRIMM_STATE_OUT=str(OUT / "b4.state")))
check("saved by the autosave and loaded: as it was", state(pr[6500]) == (1, [0, 0, 0, 0], [2, 0, 0, 0], [3, 2, 2, 2]), state(pr[6500]))
w2, w4 = work_bytes(OUT / "b2.state"), work_bytes(OUT / "b4.state")
diff = [i for i in range(min(len(w2), len(w4))) if w2[i] != w4[i]]
allowed = {2440 + 32 * t + q for t in range(4) for q in GX_POS}
check("the project saved with it differs from the same project without it only in bit 7 of T1's GENERATE bytes (offsets 2443 .. 2451 of the project): every FM patch value and every other byte the same",
      len(w2) == len(w4) == 2568 and diff and set(diff) <= allowed and all(2440 <= i < 2472 for i in diff) and all((w2[i] ^ w4[i]) == 0x80 for i in diff), (len(w2), len(w4), diff[:8]))

# ---- 4. NEW, slots
ev = [(6500, "probe")] + [(7000, "probe")]
base = [(6400, "probe")]
new = [(7000, "btn 9"), (7050, "btn 9"), (7100, "enc 5 -9"), (7150, "enc 5 3"), (7300, "btn 1"), (7350, "btn 1"), (9500, "probe")]   # (SAVE, SAVE: PROJECTS; ACTION: NEW; OCT+)
pr4, _, _ = run("n", base + new, 10000, env=dict(GRIMM_SAVE_IN=str(OUT / "a.save")))
check("NEW: all off, every track DRIFT, OCTAVE 0, RANGE 2", state(pr4[6400]) == WANT and state(pr4[9500]) == (0, [0, 0, 0, 0], [0, 0, 0, 0], [2, 2, 2, 2]), (state(pr4[6400]), state(pr4[9500])))

slot_save = [(7000, "btn 9"), (7050, "btn 9"), (7100, "enc 2 -9"), (7110, "enc 5 -9"), (7150, "enc 5 1"), (7300, "btn 1"), (7350, "btn 1")]   # PROJECTS: SLOT A, ACTION SAVE, OCT+ (twice: a used slot asks again)
slot_new = [(13000, "enc 5 3"), (13100, "btn 1"), (13150, "btn 1"), (15000, "probe")]
slot_load = [(15500, "enc 5 -9"), (15600, "btn 1"), (15650, "btn 1"), (18000, "probe")]                                           # ACTION LOAD, OCT+
DEF = (0, [0, 0, 0, 0], [0, 0, 0, 0], [2, 2, 2, 2])
pr5, saves5, out5 = run("s", base + slot_save + [(8800, "probe")] + slot_new + slot_load, 19000, env=dict(GRIMM_SAVE_IN=str(OUT / "a.save"), GRIMM_SAVE_OUT=str(OUT / "s.save")))
check("a slot saved (PROJECTS: SAVE) while GENERATE is on carries none of it: NEW clears everything, the slot LOADed leaves GENERATE as it is (all off), the slot itself written to the flash",
      state(pr5[8800]) == WANT and state(pr5[15000]) == DEF and state(pr5[18000]) == DEF and any(sec in (3, 4, 5) and ms > 7400 for ms, sec in saves5), (state(pr5[8800]), state(pr5[15000]), state(pr5[18000]), saves5))

# slot recalls leave GENERATE as it is: PROJECTS LOAD, SAVE held + F3, and a recall while playing (at the next bar, the sequencer's own path, as a song step's)
load = [(7000, "btn 9"), (7050, "btn 9"), (7100, "enc 2 -9"), (7110, "enc 5 -9"), (7300, "btn 1"), (7350, "btn 1")]
pr6, _, _ = run("s2", [(6400, "probe")] + load + [(9000, "probe"), (9500, "down 9"), (9540, "keys 0x1"), (9580, "keys 0"), (9620, "up 9"), (11500, "probe")], 12500,
                env=dict(GRIMM_SAVE_IN=str(OUT / "s.save")))
check("PROJECTS LOAD and SAVE held + F3 recall slot A with GENERATE on (T1, T2 on, PULSE, OCTAVE, RANGE as set): every track's GENERATE exactly as it was",
      state(pr6[6400]) == WANT and state(pr6[9000]) == WANT and state(pr6[11500]) == WANT, (state(pr6[6400]), state(pr6[9000]), state(pr6[11500])))
pr6b, _, _ = run("s2b", [(6400, "probe"), (6600, "btn 12"), (7000, "down 9"), (7040, "keys 0x1"), (7080, "keys 0"), (7120, "up 9"), (11000, "probe"), (11100, "btn 12")], 12000,
                 env=dict(GRIMM_SAVE_IN=str(OUT / "s.save")))
check("a slot recalled while playing (at the next bar: the path a song step takes) leaves GENERATE as it is too", state(pr6b[6400]) == WANT and state(pr6b[11000]) == WANT, (state(pr6b[6400]), state(pr6b[11000])))
# the slots of a V3.0 save from before this (no GENERATE in them) leave it as it is: GENERATE on, a recall of a used slot
pr7, _, _ = run("s3", mute_all(150) + SET + [(5600, "probe")] + [(7000, "down 9"), (7040, "keys 0x1"), (7080, "keys 0"), (7120, "up 9"), (9000, "probe")], 9500,
                env=dict(GRIMM_SAVE_IN="tests/data/v3-pregen-saves.bin"))
check("a slot saved before GENERATE was kept (the V3.0 save from before it) recalled with GENERATE on: GENERATE as it is",
      state(pr7[5600]) == WANT and state(pr7[9000]) == WANT, (state(pr7[5600]), state(pr7[9000])))


def slot_bytes(path, i):                        # slot i's raw bytes in a state file (compat.c: "slot 2532", then the hex)
    lines = Path(path).read_text().splitlines()
    idx = [k for k, ln in enumerate(lines) if ln.startswith("slot ")][i]
    h = ""
    for ln in lines[idx + 1:]:
        if not re.fullmatch(r"[0-9a-f]+", ln.strip()):
            break
        h += ln.strip()
    return bytes.fromhex(h)


# a slot made by V3.0-d97f1 (tests/data/v3-gen-in-slots-saves.bin: its slot A has T1 and T2 on, PULSE, OCTAVE, RANGE in the bit 7 of its FM patch bytes): ignored on recall, written 0 when saved again
run("g97", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN="tests/data/v3-gen-in-slots-saves.bin", GRIMM_STATE_OUT=str(OUT / "g97.state")))
sa = slot_bytes(OUT / "g97.state", 0)
bits = lambda sb: [sb[2404 + 32 * t + p] >> 7 for t in range(4) for p in GX_POS]      # noqa: E731
check("the V3.0-d97f1 save has GENERATE bits in its slot A (the data is what it says it is)", len(sa) == 2532 and any(bits(sa)), bits(sa))
off = [(6000, "down 2"), (6020, "keys 0x2"), (6040, "keys 0"), (6060, "up 2"), (6200, "down 2"), (6220, "keys 0x8"), (6240, "keys 0"), (6260, "up 2")]   # (T1, T2 off by hand)
rec = [(7000, "down 9"), (7040, "keys 0x1"), (7080, "keys 0"), (7120, "up 9")]
pr11, _, _ = run("g97b", mute_all(150) + [(5800, "probe")] + off + [(6600, "probe")] + rec + [(9000, "probe")], 9500, env=dict(GRIMM_SAVE_IN="tests/data/v3-gen-in-slots-saves.bin"))
check("recalling that slot A with GENERATE switched off by hand: still off (its bits are ignored: it is not applied)", pr11[6600]["gen"] == 0 and state(pr11[9000]) == state(pr11[6600]), (state(pr11[6600]), state(pr11[9000])))
resave = [(7000, "btn 9"), (7050, "btn 9"), (7100, "enc 2 -9"), (7110, "enc 5 -9"), (7150, "enc 5 1"), (7300, "btn 1"), (7350, "btn 1")]
run("g97c", [(300, "probe")] + resave, 14000, env=dict(GRIMM_SAVE_IN="tests/data/v3-gen-in-slots-saves.bin", GRIMM_SAVE_OUT=str(OUT / "g97c.save")))
run("g97d", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN=str(OUT / "g97c.save"), GRIMM_STATE_OUT=str(OUT / "g97d.state")))
sb = slot_bytes(OUT / "g97d.state", 0)
check("the same slot saved again by this firmware: those bits written 0 (all four tracks' eight bytes), the slot otherwise the same size", len(sb) == 2532 and not any(bits(sb)) and sb[2404 + 3] & 0x7f == sa[2404 + 3] & 0x7f, bits(sb))

# ---- 5. older projects
pr8, _, _ = run("old1", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN="tests/data/v1.0-saves.bin"))
check("GR!MM 1.0's saves load with everything off, the defaults", state(pr8[6500]) == (0, [0, 0, 0, 0], [0, 0, 0, 0], [2, 2, 2, 2]), state(pr8[6500]))
pr9, _, _ = run("old2", [(6500, "probe")], 7000, env=dict(GRIMM_SAVE_IN="tests/data/v3-pregen-saves.bin", GRIMM_STATE_OUT=str(OUT / "old2.state")))
check("a V3.0 save from before GENERATE was kept (filled with everything) loads with everything off, the defaults", state(pr9[6500]) == (0, [0, 0, 0, 0], [0, 0, 0, 0], [2, 2, 2, 2]), state(pr9[6500]))
check("and loads to the byte as that firmware loaded it: the project, its slots, the settings and the sounds packed again are the same (tests/data/v3-pregen-state.txt)",
      (OUT / "old2.state").read_text() == Path("tests/data/v3-pregen-state.txt").read_text())

# ---- 6. undo and redo (EDIT held + OCT-, OCT+) take GENERATE back and forth with the other project settings: a source change (undoable) takes the snapshot, then T1 GENERATE on
ev = mute_all(150) + [(1000, "page 1"), (1100, "enc 2 1")] + tap(1500, "F#3") + [(2200, "probe"), (2400, "down 6"), (2440, "btn 0"), (2480, "up 6"), (3200, "probe"),
                                                                                  (3400, "down 6"), (3440, "btn 1"), (3480, "up 6"), (4200, "probe")]
pr10, _, _ = run("u", ev, 4500)
check("undo (EDIT + OCT-) brings GENERATE back to what it was at the snapshot (T1 off), redo (EDIT + OCT+) to on again",
      pr10[2200]["gen"] == 1 and pr10[3200]["gen"] == 0 and pr10[4200]["gen"] == 1, (pr10[2200]["gen"], pr10[3200]["gen"], pr10[4200]["gen"]))

print(f"gen save test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
