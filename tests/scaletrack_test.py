#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: SCALE's MODE, MIX / SOLO (SCALE page KNOB 4; host mode, firmware/src/host.c; the probe's "notes", "scown" and "slabvals" lines, firmware/src/probe.c).
MIX: every track follows the main ROOT / SCALE. SOLO: every track its own (KNOB 1-2 show and set the selected track's), a track with none yet gets a copy of the main one.
A track free of the scale is a SOLO track with its own SCALE OFF and chord mode off (T3 below).
  - SOLO: T1 C MAJOR, T2 D MAJOR, T3 SCALE OFF through the keys, MIDI in, REC, GRID, SEQ RANDOM / MUTATE, GENERATE, chord type SCALE, chord steps; T3 plays exactly what it
    gets (keys, MIDI, GENERATE, GRID by semitones); MIX -> SOLO copies the main, SOLO -> MIX -> SOLO keeps the own scales; the slots, undo, NEW
  - saved: each track's own scale a code in spare bits of its FM patch and byte 46 (no record grows), MODE in the project's byte 227 bit 2; a project from before loads MIX with
    none; a dev build's save with byte 26 bit 6 set (SCALE's TRACK OUT, gone) loads as any other, the bit dropped, a PHASE track's knob in that byte untouched
    python3 tests/scaletrack_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/scaletrack")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0
MAJOR = {0, 2, 4, 5, 7, 9, 11}                  # (C major's pitch classes)
KEY_CS, KEY_C = 0x100, 0x80                     # (C#4: key 8, not in C major; C4: key 7)
C4, CS4 = 60, 61
STEP = (1, 3, 5, 8)                             # (the black keys of GENERATE: T1 .. T4)


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  scale track: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


LAST = {}                                       # (the last run's other probe lines: "own" {ms: (MODE, [each track's own scale code])}, "slab" {ms: {label: value}}, "head" {ms: header left})


def run(name, ev, end, env=None, fps=0):
    """the script run: ({ms: {track 1..4: the notes on}}, {})"""
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)] + ([str(fps)] if fps else []), capture_output=True, text=True, check=True,
                         env=dict(os.environ, **(env or {}))).stdout
    notes, sco = {}, {}
    LAST.clear()
    LAST.update(own={}, slab={}, head={})
    for ln in out.splitlines():
        if ln.startswith("scout "):
            v = ln.split()
            sco[int(v[1])] = [int(x) for x in v[2:6]]
        if ln.startswith("scown "):                 # (SCALE's MODE, each track's own scale code)
            v = ln.split()
            LAST["own"][int(v[1])] = (int(v[2]), [int(x) for x in v[3:7]])
        if ln.startswith("slabvals "):              # (the four slabs "label:value", the header "button|left|right")
            v = ln.split(" meter ")[0].split()
            LAST["slab"][int(v[1])] = {x.split(":")[0]: x.split(":")[1] for x in v[2:6]}
            LAST["head"][int(v[1])] = ln.split(" head ")[1].split("|")[1] if " head " in ln else ""
        if not ln.startswith("probe "):
            continue
        n = {t: set() for t in (1, 2, 3, 4)}
        for x in re.search(r" notes(.*?) fx mf", ln).group(1).split():
            t, k = x.split(":")
            n[int(t)].add(int(k))
        notes[int(ln.split()[1])] = {t: sorted(v) for t, v in n.items()}
    return notes, sco


def to(t, frm, tr):                             # ALGORITHM: the track from frm to tr (0 .. 3)
    return [(t, f"enc 1 {tr - frm}")] if tr != frm else []


def go(t, tr):                                  # (the tracks one after the other)
    return to(t, tr - 1, tr) if tr else []


def tog(t):                                     # SEL held, let go: chord mode on / off for the selected track
    return [(t, "down 3"), (t + 800, "up 3")]


def pre():
    """SCALE C MAJOR (the main), the SCALE page open -> (events, the time it is done)"""
    return [(300, "btn 3"), (350, "enc 3 2")], 500


def seen(pr, tr, lo=0, hi=10 ** 9):
    return sorted({n for m, s in pr.items() if lo <= m < hi for n in s[tr]})


def most(pr, tr, lo=0, hi=10 ** 9):
    return max((len(s[tr]) for m, s in pr.items() if lo <= m < hi), default=0)


def probes(t0, n, step=50):
    return [(t0 + step * i, "probe") for i in range(n)]


def inkey(notes):                               # all in C major
    return all(n % 12 in MAJOR for n in notes)


tool = lambda t, k: [(t, "down 11"), (t + 50, f"keys {k:#x}"), (t + 100, "keys 0"), (t + 150, "up 11")]


def state(name, ev, end, env=None):
    p = OUT / f"{name}.state"
    run(name, ev, end, dict(env or {}, GRIMM_STATE_OUT=str(p)))
    txt = p.read_text().split("\nwork ")[1]
    hdr, body = txt.split("\n", 1)
    return bytes.fromhex("".join(body.split("\nslot ")[0].split()))[:int(hdr)]



# ======================================================================================================================================
# MODE: MIX / SOLO (SCALE page KNOB 4). MIX: every IN track follows the main ROOT / SCALE (all the above); SOLO: every IN track its own (KNOB 1-2 show and set the
# selected track's own), a track free of the scale: its own SCALE OFF. A track's own scale is saved as a code N: 0 none, 1 + ROOT x 14 + SCALE (in spare bits: no record grows)
DMAJ = {1, 2, 4, 6, 7, 9, 11}                   # (D major's pitch classes: C# D E F# G A B; D DORIAN has C major's notes, so the behaviour below uses D MAJOR)
CODE = lambda r, s: 1 + r * 14 + s              # (an own scale's saved code)


def solo_pre(owns, main=(0, 2), at=300):
    """the SCALE page: main (ROOT, SCALE); MODE SOLO; the tracks in owns {track: (ROOT, SCALE)} their own; T1 selected again -> (events, time done)"""
    ev, cur, t = [(at, "btn 3")], 0, at + 50
    if main[0]:
        ev += [(t, f"enc 2 {main[0]}")]
        t += 400
    ev += [(t, f"enc 3 {main[1]}")]
    t += 400
    cur, t = 0, t + 300
    ev += [(t, "enc 5 1")]                      # (MODE: SOLO)
    t += 500
    for tr in sorted(owns):
        r, s = owns[tr]
        ev += to(t, cur, tr)
        cur, t = tr, t + 300
        if r != main[0]:
            ev += [(t, f"enc 2 {r - main[0]}")]
            t += 400
        if s != main[1]:
            ev += [(t, f"enc 3 {s - main[1]}")]
            t += 400
    ev += to(t, cur, 0)
    return ev, t + 300


OWN2 = {1: (2, 2), 2: (0, 0)}                   # T2 own D MAJOR, T3 own SCALE OFF (a track free of the scale; chord mode off); T1, T4 keep their copy of the main C MAJOR
C3, C31, C129, C32 = CODE(0, 2), CODE(2, 2), CODE(9, 2), CODE(2, 3)

# ---- MIX -> SOLO: each track with none gets a copy of the main (here E MAJOR); a track that has one keeps it; SOLO -> MIX -> SOLO keeps them
ev, t0 = solo_pre({1: (2, 2)}, main=(4, 2))
t = t0
ev += [(100, "probe"), (t, "probe"), (t + 100, "enc 5 -1"), (t + 600, "probe"), (t + 700, "enc 2 3"), (t + 1200, "probe"), (t + 1300, "enc 5 1"), (t + 1800, "probe")]
run("mixsolo", ev, t + 2200)
o = LAST["own"]
cc = [CODE(4, 2), C31, CODE(4, 2), CODE(4, 2)]
check("MIX -> SOLO: each track with none gets a copy of the main (E MAJOR), T2's own (D MAJOR) set; MIX again, the main changed (ROOT +3): every code kept; SOLO again: the same "
      "codes (a track that has one keeps it)", [o[m] for m in sorted(o)] == [(0, [0, 0, 0, 0]), (1, cc), (0, cc), (0, cc), (1, cc)], [o[m] for m in sorted(o)])

# ---- T1 C MAJOR, T2 D DORIAN, T3 SCALE OFF: KNOB 1-2 show and set the selected track's own; KNOB 3 empty; the header
ev, t0 = solo_pre({1: (2, 3), 2: (0, 0)}, at=6000)             # (the screen only after the boot: 5.6 s)
t = t0
ev += [(t + 300, "probe"), (t + 600, "enc 1 1"), (t + 900, "probe"), (t + 1200, "enc 1 1"), (t + 1500, "probe"), (t + 1800, "enc 1 -1"), (t + 1900, "enc 5 -1"), (t + 2300, "probe")]
run("spec", ev, t + 2700, fps=20)
sl, hd, o = LAST["slab"], LAST["head"], LAST["own"]
ms = sorted(m for m in sl if m > t0)
check("SOLO, T2 own D DORIAN: its code is 1 + 2 x 14 + 3, T1's and T4's a copy of C MAJOR, T3's C OFF (code 1)", o[ms[0]] == (1, [C3, C32, 1, C3]), o[ms[0]])
check("SOLO: the slabs show T1's ROOT C, SCALE MAJOR, MODE SOLO; T2's D, DORIAN; T3's C, OFF; KNOB 3's slab is empty (no label)",
      [(sl[m]["ROOT"], sl[m]["SCALE"], sl[m]["MODE"]) for m in ms[:3]] == [("C", "MAJOR", "SOLO"), ("D", "DORIAN", "SOLO"), ("C", "OFF", "SOLO")] and
      all(list(sl[m].keys()) == ["ROOT", "SCALE", "-", "MODE"] and sl[m]["-"] == "" for m in ms[:3]), [sl[m] for m in ms[:3]])
check("SOLO: the SCALE page's header reads SCALE SOLO on T1, T2 and T3; MIX, T2 selected: the slabs show the main's C MAJOR, MODE MIX, the header SCALE",
      [hd[m] for m in ms[:3]] == ["SCALE_SOLO"] * 3 and (sl[ms[3]]["ROOT"], sl[ms[3]]["SCALE"], sl[ms[3]]["MODE"]) == ("C", "MAJOR", "MIX") and hd[ms[3]] == "SCALE",
      (hd, sl[ms[3]]))

# ---- SOLO through the keys and MIDI in: C#4 / F4 on each track: T1 C MAJOR, T2 D MAJOR, T3 SCALE OFF (as played), T4 its copy of C MAJOR; MIX: T2 back on the main
ev, t0 = solo_pre(OWN2)
t = t0 + 300
for kk in (KEY_CS, 0x1000):
    for tr in range(4):
        ev += go(t - 100, tr) + [(t, f"keys {kk:#x}"), (t + 200, "probe"), (t + 300, "keys 0")]
        t += 700
    ev += to(t - 100, 3, 0)
for tr in range(4):
    ev += go(t - 100, tr) + [(t, f"midi {0x90 + tr:#x} {CS4} 100"), (t + 200, "probe"), (t + 300, f"midi {0x80 + tr:#x} {CS4} 0")]
    t += 700
ev += to(t - 100, 3, 1) + [(t, "enc 5 -1"), (t + 200, f"keys {KEY_CS:#x}"), (t + 400, "probe"), (t + 500, "keys 0"), (t + 700, "enc 5 1"), (t + 900, f"keys {KEY_CS:#x}"),
                           (t + 1100, "probe"), (t + 1200, "keys 0")]
pr, _ = run("solokeys", ev, t + 1600)
got = [pr[m] for m in sorted(pr) if m > t0]
check("SOLO, keys: C#4 plays C4 on T1, C#4 on T2 (D MAJOR), C#4 as played on T3 (SCALE OFF), C4 on T4", [g[i + 1] for i, g in enumerate(got[:4])] == [[C4], [CS4], [CS4], [C4]], got[:4])
check("SOLO, keys: F4 plays F4 on T1, E4 on T2 (F is not in D MAJOR), F4 as played on T3, F4 on T4", [g[i + 1] for i, g in enumerate(got[4:8])] == [[65], [64], [65], [65]], got[4:8])
check("SOLO, MIDI in: note 61 on T1 -> 60, T2 -> 61, T3 (SCALE OFF) -> 61, T4 -> 60", [g[i + 1] for i, g in enumerate(got[8:12])] == [[C4], [CS4], [CS4], [C4]], got[8:12])
check("MIX again (own scales kept): C#4 on T2 -> C4 (the main's); SOLO again: -> C#4", got[12][2] == [C4] and got[13][2] == [CS4], got[12:14])

# ---- chord type SCALE in SOLO: chord mode on T1, T2: C#4 -> T1 C E G, T2 C# E G (D MAJOR's triad on C#), T3 (SCALE OFF, chord off) C#4 alone, T4 (chord off) C4
ev, t0 = solo_pre(OWN2)
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100) + to(t0 + 2000, 1, 0)
t = t0 + 2200
for tr in range(4):
    ev += go(t - 100, tr) if tr else []
    ev += [(t, f"keys {KEY_CS:#x}"), (t + 200, "probe"), (t + 300, "keys 0")]
    t += 3000
pr, _ = run("solochord", ev, t + 200)
got = [pr[m] for m in sorted(pr) if m > t0]
check("SOLO, chord type SCALE: C#4 -> T1 C E G, T2 C# E G (its own D MAJOR), T3 (SCALE OFF, chord off) C#4 alone, T4 (chord off) C4",
      [g[i + 1] for i, g in enumerate(got)] == [[60, 64, 67], [61, 64, 67], [CS4], [C4]], got)

# ---- chord steps in SOLO: C#4 recorded on T1 and T2 in chord mode, played: each chord in its track's own scale
ev, t0 = solo_pre(OWN2)
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100)
t, cur = t0 + 2200, 1
for tr in (1, 0):
    ev += to(t, cur, tr) + [(t + 100, "btn 11"), (t + 200, "btn 13"), (t + 250, f"keys {KEY_CS:#x}"), (t + 350, "keys 0"), (t + 550, "btn 13"), (t + 600, "btn 8")]
    cur, t = tr, t + 800
ev += [(t, "btn 12")] + probes(t + 300, 80)
pr, _ = run("solocstep", ev, t + 4500)
check("SOLO, chord steps (C#4 recorded in chord mode): T1 plays C E G, T2 C# E G; three notes at once each",
      set(seen(pr, 1)) == {60, 64, 67} and set(seen(pr, 2)) == {61, 64, 67} and most(pr, 1) == 3 and most(pr, 2) == 3, (seen(pr, 1), seen(pr, 2), most(pr, 1), most(pr, 2)))

# ---- GRID and REC in SOLO
ev, t0 = solo_pre(OWN2)
t = t0 + 300
for tr in range(4):
    ev += [(t, "btn 11")] + [(t + 50 + 400 * i, "enc 2 1") for i in range(4)] + [(t + 1700, "btn 8"), (t + 1750, "enc 1 1")]
    t += 1900
ev += [(t, "enc 1 -3"), (t + 50, "btn 12")] + probes(t + 300, 80)
pr, _ = run("sologrid", ev, t + 4500)
got = [seen(pr, i + 1) for i in range(4)]
check("SOLO, GRID's NOTE knob (OFF, then +3 steps of the scale): T1 F4, T2 E4 (D MAJOR: B3 C#4 D4 E4), T3 D#4 (SCALE OFF: semitones), T4 F4", got == [[65], [64], [63], [65]], got)
ev, t0 = solo_pre(OWN2)
t = t0 + 300
for tr in range(4):
    ev += [(t, "btn 11")] + ([(t + 50, f"enc 0 {4 * tr}")] if tr else []) + [(t + 100, "btn 13"), (t + 150, "keys 0x1000"), (t + 250, "keys 0"), (t + 450, "btn 13"), (t + 500, "btn 8"),
                                                                           (t + 600, "enc 1 1")]
    t += 800
ev += [(t, "enc 1 -3"), (t + 100, "btn 12")] + probes(t + 300, 80)
pr, _ = run("solorec", ev, t + 4500)
got = [seen(pr, i + 1) for i in range(4)]
check("SOLO, REC: F4 recorded and played: F4 on T1 and T4, E4 on T2 (D MAJOR), F4 as played on T3 (SCALE OFF)", got == [[65], [64], [65], [65]], got)

# ---- SEQ + RANDOM in SOLO: T1's notes all in C major, T2's all in D major (and some not in C major)
ev, t0 = solo_pre(OWN2)
t = t0 + 300
ev += tool(t, 0x4) + to(t + 300, 0, 1) + tool(t + 400, 0x4) + to(t + 700, 1, 0) + [(t + 800, "btn 12")] + probes(t + 1100, 80)
pr, _ = run("solorandom", ev, t + 5200)
a, b = seen(pr, 1), seen(pr, 2)
check("SOLO, SEQ + RANDOM: T1's notes all in C major, T2's all in D major, some not in C major", len(a) > 4 and inkey(a) and len(b) > 4 and all(n % 12 in DMAJ for n in b) and not inkey(b), (a, b))

# ---- SEQ + MUTATE in SOLO: T2's pattern made in D MAJOR, twelve MUTATEs: every note still in D major (a walk of its own scale)
ev, t0 = solo_pre(OWN2)
t = t0 + 300
ev += to(t, 0, 1) + tool(t + 100, 0x4)
t += 300
for i in range(12):
    ev += tool(t, 0x1000)
    t += 250
ev += [(t, "btn 12")] + probes(t + 300, 80)
pr, _ = run("solomutate", ev, t + 4500)
b = seen(pr, 2)
check("SOLO, SEQ + RANDOM then 12 x MUTATE on T2: its notes all still in D major", len(b) > 4 and all(n % 12 in DMAJ for n in b), b)

# ---- GENERATE in SOLO on T2 (D MAJOR): its notes all in D major (60 s)
ev, t0 = solo_pre(OWN2)
t = t0 + 300
ev += to(t - 100, 0, 1) + [(t, "down 2"), (t + 20, f"keys {1 << STEP[1]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")] + probes(t + 500, 600, 100)
pr, _ = run("sologen", ev, t + 61000)
s = seen(pr, 2)
check("SOLO, GENERATE on T2 (D MAJOR): notes all in D major, some not in C major", len(s) > 3 and all(n % 12 in DMAJ for n in s) and not inkey(s), s)


# ---- saved: slot B made in MIX (no own scales), slot A in SOLO (T2 D MAJOR); T2's own changed (A MAJOR); slot B recalled in SOLO: copies of the main; slot A: T2's own back; NEW
def state_all(name, ev, end):
    p = OUT / f"{name}.state"
    run(name, ev, end, dict(GRIMM_STATE_OUT=str(p)))
    txt = p.read_text()
    slots = [bytes.fromhex("".join(h.split())) for h in re.findall(r"\nslot \d+\n([0-9a-f\n]+)", txt)]
    return slots


SAVE = lambda t, k: [(t, "down 9"), (t + 20, f"keys {k:#x}"), (t + 40, "keys 0"), (t + 60, "up 9")]
ev, t0 = pre()
t = t0 + 200
ev += SAVE(t, 0x200) + [(t + 300, "enc 5 1")] + to(t + 900, 0, 1) + [(t + 1000, "enc 2 2")] + to(t + 1300, 1, 0) + SAVE(t + 1400, 0x80) + [(t + 1800, "probe")]
ev += to(t + 1900, 0, 1) + [(t + 2000, "enc 2 7"), (t + 2400, "probe")]
ev += SAVE(t + 2600, 0x4) + [(t + 3100, "probe")]
ev += SAVE(t + 3300, 0x1) + [(t + 3800, "probe")]
ev += [(t + 3900, "btn 9"), (t + 3950, "btn 9"), (t + 4000, "enc 5 3"), (t + 4100, "btn 1"), (t + 4150, "btn 1"), (t + 4600, "probe")]   # (NEW)
slots = state_all("soloslot", ev, t + 5000)
o = LAST["own"]
ms = sorted(m for m in o if m >= t)
check("slot A saved in SOLO (T2 D MAJOR); T2's own changed (A MAJOR); slot B (made in MIX) recalled: every track a copy of the main; slot A recalled: T2 D MAJOR again; NEW: MIX, "
      "every own scale none", [o[m] for m in ms] == [(1, [C3, C31, C3, C3]), (1, [C3, C129, C3, C3]), (1, [C3, C3, C3, C3]), (1, [C3, C31, C3, C3]), (0, [0, 0, 0, 0])], [o[m] for m in ms])
# (the slots after NEW and the recalls: A saved in SOLO, B in MIX; the slot has no MODE: its bytes 1-3 stay 0)
A, B = slots[0], slots[1]
check("the slots carry the codes: slot A (SOLO) T1's code 3 and T2's code 31 in its FM patches' bits (byte 0 bits 5-6, byte 1 bits 3-7), slot B (MIX) none; their bytes 1-3 zero",
      A[2404] >> 5 & 3 == 3 and A[2405] >> 3 == 0 and A[2436] >> 5 & 3 == 3 and A[2437] >> 3 == 7 and all(B[2404 + 32 * k] >> 5 & 3 == 0 and B[2405 + 32 * k] >> 3 == 0 for k in range(4))
      and A[1:4] == bytes(3) and B[1:4] == bytes(3), (A[2404:2406].hex(), A[2436:2438].hex(), B[1:4].hex()))

# ---- undo carries the own scales: a pattern tool (it takes an undo step with the tracks), T2's own changed (A MAJOR), undo: D MAJOR again
ev, t0 = solo_pre(OWN2)
t = t0 + 200
ev += tool(t, 0x4) + to(t + 400, 0, 1) + [(t + 500, "enc 2 7"), (t + 900, "probe"), (t + 1000, "down 6"), (t + 1050, "btn 0"), (t + 1100, "up 6"), (t + 1500, "probe")]
run("soloundo", ev, t + 1800)
o = LAST["own"]
check("undo: T2's own scale changed (A MAJOR) after a pattern tool; undo: D MAJOR again", [o[m][1][1] for m in sorted(o) if m >= t] == [C129, C31], [o[m] for m in sorted(o)])


# ---- the packed project: each track's code in the bits it has, nothing else differs from the same project in MIX (MODE: byte 227 bit 2)
def expect_diff(codes):
    d = {227: 4}
    for t_, n in enumerate(codes):
        for pos, v in ((2440 + 32 * t_, (n & 3) << 5), (2441 + 32 * t_, (n >> 2 & 31) << 3), (52 * t_ + 46, (n >> 7 & 1) << 3)):
            if v:
                d[pos] = v
    return sorted(d.items())


base = state("pack_mix", [(300, "btn 3"), (350, "enc 3 2")], 1000)
for name, owns, codes in (("pack_c", {}, [C3] * 4), ("pack_hi", {1: (10, 2)}, [C3, CODE(10, 2), C3, C3])):
    ev, t0 = solo_pre(owns)
    got = state(name, ev, t0 + 300)
    diff = [(i, x ^ y) for i, (x, y) in enumerate(zip(base, got)) if x != y]
    check("packed project, SOLO " + ("with the copies of C MAJOR" if not owns else "T2 A# MAJOR (code 143: its top bit in byte 46 bit 3 of the track)") +
          ": only MODE's bit (byte 227 bit 2) and each track's code in its FM patch's byte 0 bits 5-6, byte 1 bits 3-7 (and its byte 46 bit 3)", diff == expect_diff(codes), (diff, expect_diff(codes)))


# ---- loading: a project with SOLO and codes (a patch present: read; none in a track's FM bytes: none; MIX: the codes read anyway); from before the FM patches: none
def img(mode=0, codes=(0, 0, 0, 0), patch=(1, 1, 1, 1)):
    b = bytearray(2576)
    for t_, c in enumerate(codes):
        f = 2440 + 32 * t_
        b[f] = (0x80 if patch[t_] else 0) | (c & 3) << 5
        b[f + 1] = (c >> 2 & 31) << 3
        b[52 * t_ + 46] |= (c >> 7 & 1) << 3
    if mode:
        b[227] |= 4
    return b


def load(name, b):
    (OUT / f"{name}.bin").write_bytes(b)
    (OUT / f"{name}.txt").write_text(f"500 work {OUT / f'{name}.bin'}\n900 probe\n1200 end\n")
    out = subprocess.run([BIN, str(OUT / name), str(OUT / f"{name}.txt")], capture_output=True, text=True, check=True).stdout
    return [ln.split()[2:] for ln in out.splitlines() if ln.startswith("scown ")][-1]


r = load("ld1", img(mode=1, codes=(C32, C32, 0, 0), patch=(1, 0, 1, 1)))
check("a project with MODE SOLO and T1's code (D DORIAN) loads SOLO with T1 D DORIAN; T2 has no FM patch (byte 0 bit 7 clear): none, so SOLO gives it a copy of the main (code 1: C OFF)",
      r == ["1", str(C32), "1", "1", "1"], r)
r = load("ld2", img(codes=(C32, 143, 0, 0)))
check("the same codes in MIX are read and kept (T1 D DORIAN, T2 A# MAJOR: its top bit in byte 46); MODE MIX; the others none", r == ["0", str(C32), "143", "0", "0"], r)
r = load("ld3", img(codes=(200, 255, 0, 0)))
check("a code past 168 reads as none", r == ["0"] * 5, r)
v6 = bytearray(2440)                            # (version 6: before the FM patches, MASTER and DRIVE: byte 46 bit 3 of T1 set: no patch to carry the rest)
v6[46] |= 8
r = load("ld4", v6)
check("a project from before the FM patches (version 6) loads MIX with no own scale, a stray bit in byte 46 or not", r == ["0"] * 5, r)


# ---- a track free of the scale (T3: SOLO, its SCALE OFF, chord mode off) plays exactly what it gets: GENERATE's notes are not in any scale (60 s); T2's (D MAJOR) are
ev, t0 = solo_pre(OWN2)
t = t0 + 300
ev += to(t - 100, 0, 2) + [(t, "down 2"), (t + 20, f"keys {1 << STEP[2]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")] + probes(t + 500, 600, 100)
pr, _ = run("solofree", ev, t + 61000)
s = seen(pr, 3)
check("SOLO, a track with SCALE OFF (T3), GENERATE: notes in and out of C major and of D major (nothing snapped)", len(s) > 3 and not inkey(s) and not all(n % 12 in DMAJ for n in s), s)


# ---- a dev build's save with byte 26 bit 6 set (SCALE's TRACK OUT, gone): loads like any other, the bit dropped (written 0), nothing OUT: its notes follow the scale; a PHASE
# track's knob (5) in that byte is as saved (the bit does not push it to its maximum)
b = bytearray(2576)
b[0] = 6                                        # (T1: PHASE)
b[26] = 5 | 0x40                                # (T1's PHASE knob 2 = 5, with the bit)
b[52 + 26] = 0x40                               # (T2: the bit set too, its byte 26 is a VA knob nothing reads)
b[227] = 2 << 4                                 # (the main SCALE: MAJOR, ROOT C)
(OUT / "dev.bin").write_bytes(b)
(OUT / "dev.txt").write_text(f"500 work {OUT / 'dev.bin'}\n900 midi 0x91 61 100\n1100 probe\n1200 midi 0x81 61 0\n1500 end\n")
stp = OUT / "dev.state"
out = subprocess.run([BIN, str(OUT / "dev"), str(OUT / "dev.txt")], capture_output=True, text=True, check=True, env=dict(os.environ, GRIMM_STATE_OUT=str(stp))).stdout
pl = [ln for ln in out.splitlines() if ln.startswith("probe ")][-1]
p1 = pl.split(" p1 ")[1].split(" fxk")[0].split(",")
note2 = re.search(r" notes(.*?) fx mf", pl).group(1).split()
w = bytes.fromhex("".join(stp.read_text().split("\nwork ")[1].split("\n", 1)[1].split("\nslot ")[0].split()))
check("a dev save with byte 26 bit 6 set: T2's MIDI note 61 is snapped to the scale (60: nothing OUT), PHASE's knob stays 5, the bit is written 0 again (T1 byte 26 = 5, T2's 0)",
      note2 == ["2:60"] and p1[1] == "5" and w[26] == 5 and w[52 + 26] == 0, (note2, p1, w[26], w[52 + 26]))


print(f"scale track test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
