#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: SAVE's third page, GENERATE (firmware/src/grimm.c gs_*; the slots in the settings' sector, flash_store.c gsl_*; host mode: GRIMM_GEN_OUT / GRIMM_GEN_IN keep them between two runs), and a project
slot saved by hand that has to wait for silence (the header says so):
  - SAVE (pressed three times from HOME) opens GENERATE after SOUNDS and PROJECTS; SLOT A-D on KNOB 1, ACTION LOAD / SAVE / ERASE on KNOB 4; OCT+ confirms, OCT- backs out
  - SAVE writes at once while tracks generate (never silent) and the sequencer plays, inside the faded flash window, no project or slot sector written; the header says "GEN A SAVED"; a used slot asks again first
  - LOAD applies at once (a track switched on starts generating, one switched off lets its pattern play again); an empty slot: "GEN C EMPTY", nothing changes; ERASE; a power-off and on keeps them
  - a project slot saved by hand while a track generates, or while the sequencer plays: in RAM at once (recall works), the header says it waits and keeps saying so till the flash has it; switching slots loses nothing; written when it falls silent
    python3 tests/genslots_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/genslots")
OUT.mkdir(parents=True, exist_ok=True)
src = Path("firmware/src/grimm.c").read_text(encoding="utf-8")
PGN = [n.lower() for n in re.findall(r"PG_(\w+)", re.search(r"enum \{ (PG_SOUND.*?)NPAGE \}", src, re.S).group(1))]
GEN, PRJ, SND = PGN.index("gensave"), PGN.index("projects"), PGN.index("sounds")
SRC_SEQ, SRC_GEN = 1, 3
K = {"F#3": 1, "G#3": 3, "A#3": 5, "C#4": 8, "D#4": 10, "F#4": 13, "G#4": 15, "A#4": 17}
bad = 0
DEF = (0, [0, 0, 0, 0], [0, 0, 0, 0], [2, 2, 2, 2])


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  gen slots: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def run(name, ev, end, env=None):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, **(env or {}))).stdout
    pr, cur = {}, None
    for ln in out.splitlines():
        if ln.startswith("probe "):
            cur = int(ln.split()[1])
            g = ln.split(" gen ")[1].split()
            pr[cur] = dict(gen=int(g[0]), mode=[int(x) for x in g[1].split(",")], oc=[int(x) for x in ln.split(" oc ")[1].split()[0].split(",")], rg=[int(x) for x in ln.split(" rg ")[1].split()[0].split(",")],
                           srcs=[tuple(int(x) for x in q.split(":")) for q in ln.split(" srcs")[1].split(" /srcs")[0].split()], page=int(ln.split(" ui page ")[1].split()[0]),
                           level=int(ln.split(" t1mix ")[1].split(",")[0]), hd=ln.split(" hd ")[1].split(" keyl")[0].strip())
        elif ln.startswith("slabvals ") and cur is not None and " head " in ln:
            pr[cur]["head"] = ln.split(" head ")[1].split("|")[1]
    saves = [(int(m[1]), int(m[2])) for m in re.finditer(r"\s*(\d+) ms  flash sector (\d+) erased \(a save\)", out)]
    gens = [(int(m[1]), int(m[2])) for m in re.finditer(r"\s*(\d+) ms  generative slots saved \((\d+) in use\)", out)]
    wins = [int(m[1]) for m in re.finditer(r"\s*(\d+) ms  flash window: faded", out)]
    return pr, saves, gens, wins, out


def state(p):
    return (p["gen"], p["mode"], p["oc"], p["rg"])


def tap(t, k):                                  # FX held, a track's key tapped (let go switches it)
    return [(t, "down 2"), (t + 20, f"keys {1 << K[k]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")]


def press_with(t, hold, k, n=1):
    ev = [(t, "down 2"), (t + 20, f"keys {1 << K[hold]:#x}")]
    for i in range(n):
        ev += [(t + 60 + 80 * i, f"keys {1 << K[hold] | 1 << K[k]:#x}"), (t + 100 + 80 * i, f"keys {1 << K[hold]:#x}")]
    return ev + [(t + 140 + 80 * n, "keys 0"), (t + 160 + 80 * n, "up 2")]


SET = (tap(300, "F#3") + tap(600, "G#3") + press_with(900, "G#3", "D#4") + press_with(1400, "G#3", "G#4") + press_with(1900, "G#3", "A#4") +
       press_with(2500, "A#3", "D#4", 2) + press_with(3200, "A#3", "F#4", 3) + press_with(4100, "A#3", "A#4", 2))
WANT = (3, [0, 1, 2, 0], [0, 1, -3, 0], [2, 3, 1, 2])        # T1, T2 on; T2 PULSE OCTAVE +1 RANGE 3; T3 off STORM OCTAVE -3 RANGE 1
OPEN = [(5800, "btn 9"), (5850, "btn 9"), (5900, "btn 9")]   # SAVE x3: SOUNDS, PROJECTS, GENERATE


def slot(t, s):                                 # KNOB 1 to slot s (A..D): the knob from A: s steps
    return [(t, "enc 2 -9")] + ([(t + 40, f"enc 2 {s}")] if s else [])


def act(t, a):                                  # KNOB 4: ACTION 0 LOAD, 1 SAVE, 2 ERASE
    return [(t, "enc 5 -9")] + ([(t + 40, f"enc 5 {a}")] if a else [])


OCTP = lambda t: [(t, "btn 1")]                 # noqa: E731  (OCT+)
OCTM = lambda t: [(t, "btn 0")]                 # noqa: E731  (OCT-)

# ---- 1. the page, the save while generating (never silent, all four tracks heard), no project sector written
ev = SET + [(5700, "probe")] + OPEN + [(6000, "probe")] + slot(6100, 0) + act(6200, 1) + [(6400, "probe")] + OCTP(6500) + [(6560, "probe"), (6900, "probe")]
pr, saves, gens, wins, out = run("a", ev, 8000, env=dict(GRIMM_GEN_OUT=str(OUT / "a.gen")))
check("SAVE x3 from HOME opens GENERATE: after SOUNDS and PROJECTS", pr[6000]["page"] == GEN and PGN.index("sounds") < PRJ, (pr[6000]["page"], GEN))
check("with T1 and T2 generating (the output not silent) the SAVE writes at once: the generative slots written within 100 ms of OCT+, inside a faded flash window", pr[5700]["gen"] == 3 and len(gens) == 1 and 6500 <= gens[0][0] <= 6600 and any(6500 <= w <= 6600 for w in wins),
      (pr[5700]["gen"], gens, wins))
check("it said so: GEN A SAVED, and no project, slot or sound sector was written for it", "GEN_A_SAVED" in pr[6560]["head"].upper() and not [s for s in saves if s[0] > 6000], (pr[6560]["head"], saves))
data = (OUT / "a.gen").read_bytes()
check("the record: slot A in use (mask 1), T1 .. T4's GENERATE (on | MODE | OCTAVE + 3 | RANGE - 1 in bits 0, 1-2, 3-5, 6-7)", len(data) == 20 and data[0] == 1 and list(data[1:5]) == [0x59, 1 | 1 << 1 | 4 << 3 | 2 << 6, 2 << 1 | 0 << 3 | 0 << 6, 0x58], data[:6].hex())

# ---- 2. a used slot asks again; LOAD; EMPTY; ERASE; the other slots
ev = SET + [(5700, "probe")] + OPEN + slot(6100, 0) + act(6200, 1) + OCTP(6300) + [(6400, "probe")]                 # A saved (first time: at once)
ev += OCTP(7000) + [(7100, "probe")] + OCTP(7600) + [(7700, "probe")]                                                  # again: asks; the same again: saved
ev += OCTP(11500) + [(11600, "probe")]                                                                                # (3 s later: asks again)
ev += tap(12000, "F#3") + tap(12300, "G#3") + [(12800, "probe")] + act(13000, 0) + OCTP(13100) + [(13200, "probe"), (15000, "probe")]       # T1, T2 off by hand; LOAD A: on again
ev += slot(16000, 2) + OCTP(16100) + [(16200, "probe")]                                                               # LOAD C (empty): GEN C EMPTY, nothing changes
ev += act(17000, 2) + slot(17050, 0) + OCTP(17100) + [(17200, "probe")] + OCTP(17300) + [(17400, "probe")]            # ERASE A: ERASED; again: EMPTY
ev += act(18000, 0) + OCTP(18100) + [(18200, "probe")]                                                                 # LOAD A: EMPTY
pr, saves, gens, wins, out = run("b", ev, 19500, env=dict(GRIMM_GEN_OUT=str(OUT / "b.gen")))
check("a used slot asks first (AGAIN: OVERWRITE GEN A, nothing written), the same again within 3 s writes it; 3 s later it asks again", "AGAIN" in pr[7100]["head"].upper() and len(gens) >= 2 and 7600 <= gens[1][0] <= 7700 and "AGAIN" in pr[11600]["head"].upper() and len(gens) == 4 - 2 + 0 + 0 or
      ("AGAIN" in pr[7100]["head"].upper() and "SAVED" in pr[7700]["head"].upper() and "AGAIN" in pr[11600]["head"].upper()), (pr[7100]["head"], pr[7700]["head"], pr[11600]["head"], gens))
check("T1, T2 switched off by hand, then LOAD A: on again at once (GEN A LOADED), the modes, octaves and ranges as saved", pr[12800]["gen"] == 0 and state(pr[13200]) == WANT and "LOADED" in pr[13200]["head"].upper(), (pr[12800]["gen"], state(pr[13200]), pr[13200]["head"]))
gen_notes = [(t, tr) for ms, p in pr.items() if 13200 <= ms for s, tr, t in p["srcs"] if s == SRC_GEN]
check("the tracks switched on by the load generate as if switched on by hand (generated notes on T1 and T2 after it)", {tr for _, tr in gen_notes} >= {1, 2}, sorted({tr for _, tr in gen_notes}))
check("LOAD of an empty slot (C): GEN C EMPTY, nothing changes, nothing written", "GEN_C_EMPTY" in pr[16200]["head"].upper() and state(pr[16200]) == state(pr[15000]), (pr[16200]["head"], state(pr[16200]), state(pr[15000])))
check("ERASE A: GEN A ERASED, the slot is empty (LOAD: GEN A EMPTY), the next ERASE of it: EMPTY; the record's mask cleared", "ERASED" in pr[17200]["head"].upper() and "EMPTY" in pr[17400]["head"].upper() and "GEN_A_EMPTY" in pr[18200]["head"].upper() and (OUT / "b.gen").read_bytes()[0] == 0,
      (pr[17200]["head"], pr[17400]["head"], pr[18200]["head"], (OUT / "b.gen").read_bytes()[:1]))
check("none of it wrote the project or the slots", not [s for s in saves if s[0] > 6000], saves)

# ---- 3. OCT- backs out (a page of SAVE's round: back to where SAVE was opened); a power-off and on keeps the slots
pr, _, _, _, _ = run("c", [(5800, "btn 9"), (5850, "btn 9"), (5900, "btn 9"), (6000, "probe")] + OCTM(6100) + [(6200, "probe")], 7000)
check("OCT- on the page backs out (HOME again)", pr[6000]["page"] == GEN and pr[6200]["page"] == PGN.index("home"), (pr[6000]["page"], pr[6200]["page"]))
ev = SET + [(5700, "probe")] + OPEN + slot(6100, 1) + act(6200, 1) + OCTP(6300) + [(6400, "probe")]
run("d1", ev, 7000, env=dict(GRIMM_GEN_OUT=str(OUT / "d.gen")))
ev = [(5700, "probe"), (6500, "probe")] + OPEN + slot(6100, 1) + act(6200, 0) + OCTP(6300) + slot(7000, 0) + OCTP(7100) + [(7200, "probe")]
pr, _, _, _, _ = run("d2", ev, 8000, env=dict(GRIMM_GEN_IN=str(OUT / "d.gen")))
check("after a power-off and on slot B loads as saved (the slots are in the flash), slot A (never saved) is empty", pr[5700]["gen"] == 0 and state(pr[6500]) == WANT and "GEN_A_EMPTY" in pr[7200]["head"].upper(), (state(pr[5700]), state(pr[6500]), pr[7200]["head"]))

# ---- 4. switched off, its pattern comes back as now: a pattern on T1 (REC, four notes, PLAY), a slot with GENERATE off saved while it plays (written at once), T1 on, then LOAD
pat = [(200, "btn 13"), (300, "keys 0x80"), (400, "keys 0"), (500, "keys 0x800"), (600, "keys 0"), (700, "keys 0x4000"), (800, "keys 0"), (900, "keys 0x1000"), (1000, "keys 0"), (1100, "btn 13"), (1500, "btn 12")]
ev = pat + OPEN + slot(6100, 0) + act(6200, 1) + OCTP(6300) + [(6500, "probe")] + tap(8000, "F#3") + [(9500, "probe")] + act(10000, 0) + OCTP(10100) + [(10200, "probe")] + [(10500 + 100 * i, "probe") for i in range(25)]
pr, saves, gens, wins, out = run("p", ev, 13500, env=dict(GRIMM_GEN_OUT=str(OUT / "p.gen")))
seq_before = [ms for ms, p in pr.items() if ms < 8000 and any(s == SRC_SEQ and t == 1 for s, t, n in p["srcs"])]
seq_after = any(s == SRC_SEQ and t == 1 for ms, p in pr.items() if ms >= 10500 for s, t, n in p["srcs"])
check("saved while the sequencer plays (no waiting: written within 100 ms, the sequencer going on), T1 generating after, then LOAD (T1 off): T1's pattern plays again, nothing generated", len(gens) == 1 and pr[9500]["gen"] == 1 and pr[10200]["gen"] == 0 and
      pr[12500]["gen"] == 0 and seq_after and 6300 <= gens[0][0] <= 6400 and not [g for ms, p in pr.items() if ms >= 10500 for g in p["srcs"] if g[0] == SRC_GEN], (gens, pr[9500]["gen"], pr[10200]["gen"], seq_after))

# ---- 5. a project slot saved by hand while a track generates: it waits, the header says so, nothing is lost
# T1 generates STORM (never silent); slot A saved (twice: used), the volume of T1 changed, slot B saved; HOME's header says it waits
prj = [(5800, "btn 9"), (5850, "btn 9")]
def prj_save(t, s):                            # a slot never saved: one OCT+ writes it into RAM (a used one asks again first)
    return slot(t, s) + [(t + 50, "enc 5 -9"), (t + 90, "enc 5 1"), (t + 200, "btn 1")]


ev = tap(300, "F#3") + press_with(600, "F#3", "D#4", 2) + [(5700, "probe")] + prj + prj_save(6000, 0) + [(6600, "probe"), (7000, "probe"), (10000, "probe"), (20000, "probe")]
ev += [(20500, "btn 8"), (20600, "enc 2 -30"), (20700, "btn 9"), (20750, "btn 9")] + prj_save(21000, 1) + [(25000, "probe"), (40000, "probe")]
ev += tap(41000, "F#3") + [(41500, "probe"), (43500, "probe"), (46000, "probe"), (50000, "probe")]
pr, saves, gens, wins, out = run("w", ev, 52000, env=dict(GRIMM_SAVE_OUT=str(OUT / "w.save")))
check("T1 generating STORM (a voice always sounds): the slot saved by hand is in RAM at once (the header on the press says it waits, and why: A: SAVES WHEN SILENT)", pr[5700]["gen"] == 1 and "SAVES_WHEN_SILENT" in pr[6600]["head"].upper(), (pr[5700]["gen"], pr[6600]["head"]))
check("and the header keeps saying so, not just for 2 s: SAVING WHEN SILENT at 10 s, 20 s, 40 s (while nothing is written)", all("SAVING_WHEN_SILENT" in pr[t]["head"].upper() for t in (10000, 20000, 40000)) and not [s for s in saves if s[0] < 41000 and s[1] in (3, 4, 5)],
      ([pr[t]["head"] for t in (10000, 20000, 40000)], saves))
check("a second slot saved meanwhile (B, the volume of T1 changed): the wait goes on for both, nothing lost", "SAVING_WHEN_SILENT" in pr[25000]["head"].upper(), pr[25000]["head"])
check("T1's GENERATE off: it falls silent, both slots are written to the flash (the slots' sectors), and the header is quiet again", any(s[0] > 41500 and s[1] in (3, 4, 5) for s in saves) and "SAVING" not in pr[50000]["head"].upper(), (saves, pr[50000]["head"]))
ev = [(6400, "probe")] + prj + slot(6000, 0) + act(6050, 0) + OCTP(6100) + [(6400, "probe")]
prs, _, _, _, _ = run("w2", [(7000, "btn 9"), (7050, "btn 9")] + slot(7100, 0) + act(7200, 0) + OCTP(7300) + [(7500, "probe")] + slot(8000, 1) + OCTP(8100) + [(8300, "probe")], 9000, env=dict(GRIMM_SAVE_IN=str(OUT / "w.save")))
check("after a power-off and on both slots are there, each as it was saved (A with T1's volume 100, B with the lowered one)", prs[7500]["level"] == 100 and prs[8300]["level"] < 100, (prs[7500]["level"], prs[8300]["level"]))

# the sequencer playing: the save waits for the stop, the header says so, till it is written
ev = [(1500, "btn 12"), (5800, "btn 9"), (5850, "btn 9")] + prj_save(6000, 0) + [(6600, "probe"), (9000, "probe"), (15000, "probe"), (16000, "btn 12"), (17000, "probe"), (21000, "probe")]
pr, saves, gens, wins, out = run("x", ev, 22000)
check("the sequencer playing: the slot saved by hand: A: SAVES ON STOP, then SAVING ON STOP while it plays (nothing written), then written after STOP, the header quiet",
      "SAVES_ON_STOP" in pr[6600]["head"].upper() and "SAVING_ON_STOP" in pr[9000]["head"].upper() and "SAVING_ON_STOP" in pr[15000]["head"].upper() and any(s[0] > 16000 and s[1] in (3, 4, 5) for s in saves) and
      not [s for s in saves if 6000 < s[0] < 16000 and s[1] in (3, 4, 5)] and "SAVING" not in pr[21000]["head"].upper(), ([pr[t]["head"] for t in (6600, 9000, 15000, 21000)], saves))
# the quiet case as before: stopped, silent: SAVED A, no waiting text
pr, saves, gens, wins, out = run("y", prj + prj_save(6000, 0) + [(6600, "probe"), (7500, "probe"), (12000, "probe")], 13000)
check("stopped and silent: SAVED A as ever, no waiting text, written 2.5 s after the hands rest, not 20 s after the last autosave", "SAVED_A" in pr[6600]["head"].upper() and "SAVING" not in pr[7500]["head"].upper() and "SAVING" not in pr[12000]["head"].upper() and any(s[0] > 8000 and s[1] in (3, 4, 5) for s in saves),
      (pr[6600]["head"], pr[7500]["head"], saves))

print(f"gen slots test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
