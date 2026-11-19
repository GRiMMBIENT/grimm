#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: SCALE's TRACK, a track IN (it follows SCALE and chord mode) or OUT (it plays exactly the notes it gets: no scale, no chords)
(host mode, firmware/src/host.c; the probe's "notes" and its "scout" line, firmware/src/probe.c). SCALE C MAJOR on, T2 OUT, T1, T3, T4 IN:
  - the keys: a key off the scale (C#4) plays C4 on an IN track, C#4 on T2; chord mode on T1 and T2: T1 its chord, T2 the one note
  - MIDI in (a channel a track), REC (the note recorded), the sequencer's chord steps (recorded before: an IN track plays the chord, an OUT track the note),
    GRID's NOTE knob (a step up the scale / a semitone), SEQ + RANDOM, SEQ + MUTATE, GENERATE, ARP (its list: the chord / the note)
  - saved: the slot (A) recalled, NEW (all IN), the packed project (byte 26 bit 6 of the track's 52; no other bit differs), a project from before
    (the bit 0) loads IN, a PHASE track's knob in the same byte is not touched by the bit
  - MODE MIX / SOLO (SCALE page KNOB 4): MIX as above; SOLO: every IN track its own ROOT / SCALE (T1 C MAJOR, T2 D MAJOR, T3 OUT) through the keys, MIDI in, REC, GRID,
    SEQ RANDOM / MUTATE, GENERATE, chord type SCALE, chord steps; MIX -> SOLO copies the main, SOLO -> MIX -> SOLO keeps the own scales; the slots, undo, NEW; the codes in
    the packed project and slots (spare bits: no record grows); a project from before loads MIX with none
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
    """the script run: ({ms: {track 1..4: the notes on}}, {ms: [SCALE TRACK of T1 .. T4]})"""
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


def pre(out=(1,)):
    """SCALE C MAJOR; the tracks in out set OUT on SCALE's KNOB 3; T1 selected again, SCALE page open -> (events, the time it is done)"""
    ev, cur, t = [(300, "btn 3"), (350, "enc 3 2")], 0, 400
    for tr in out:
        ev += to(t, cur, tr) + [(t + 50, "enc 4 1")]
        cur, t = tr, t + 100
    return ev + to(t, cur, 0), t + 100


def seen(pr, tr, lo=0, hi=10 ** 9):
    return sorted({n for m, s in pr.items() if lo <= m < hi for n in s[tr]})


def most(pr, tr, lo=0, hi=10 ** 9):
    return max((len(s[tr]) for m, s in pr.items() if lo <= m < hi), default=0)


def probes(t0, n, step=50):
    return [(t0 + step * i, "probe") for i in range(n)]


def inkey(notes):                               # all in C major
    return all(n % 12 in MAJOR for n in notes)


# ---- SCALE's KNOB 3 sets the selected track's TRACK: IN (0) at power-on, OUT (1) on T2 only
ev, t = pre()
pr, sc = run("knob", ev + [(100, "probe"), (t + 100, "probe")], t + 300)
check("power-on: every track IN; KNOB 3 on T2: T2 OUT, the others IN", sc[100] == [0, 0, 0, 0] and sc[t + 100] == [0, 1, 0, 0], sc)

# ---- the keys: C#4 held on each track, chord mode off
ev, t0 = pre()
t = t0 + 300
for tr in range(4):
    ev += go(t - 100, tr) + [(t, f"keys {KEY_CS:#x}"), (t + 200, "probe"), (t + 300, "keys 0")]
    t += 800
pr, _ = run("keys", ev, t + 200)
got = [pr[m] for m in sorted(pr)]
check("keys: C#4 plays C4 on T1, T3, T4 (IN), C#4 on T2 (OUT)",
      [g[i + 1] for i, g in enumerate(got)] == [[C4], [CS4], [C4], [C4]] and all(sum(len(v) for v in g.values()) == 1 for g in got), got)

# ---- chord mode on T1 and T2 (T2 OUT): T1 plays its chord (C major's triad on C4), T2 the one note, T3 (off) one note
ev, t0 = pre()
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100)
t = t0 + 2200
for tr in range(4):
    ev += to(t - 100, tr - 1, tr) if tr else to(t - 100, 1, 0)
    ev += [(t, f"keys {KEY_CS:#x}"), (t + 200, "probe"), (t + 300, "keys 0")]
    t += 3000                                   # (a chord's release tails hold voices: 3 s apart)
pr, sc = run("chord", ev, t + 200)
got = [pr[m] for m in sorted(pr)]
check("chord mode on T1 and T2: T1 (IN) plays its chord C E G, T2 (OUT) the one note C#4, T3 (off) C4",
      got[0][1] == [60, 64, 67] and got[1][2] == [CS4] and got[2][3] == [C4] and got[3][4] == [C4]
      and all(sum(len(v) for v in g.values()) == len(g[i + 1]) for i, g in enumerate(got)), got)

# ---- MIDI in (a channel a track): note 61 on each
ev, t0 = pre()
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100) + to(t0 + 2000, 1, 0)
t = t0 + 2200
for tr in range(4):
    ev += [(t, f"midi {0x90 + tr:#x} {CS4} 100"), (t + 200, "probe"), (t + 300, f"midi {0x80 + tr:#x} {CS4} 0")]
    t += 3000
pr, _ = run("midi", ev, t + 200)
got = [pr[m] for m in sorted(pr)]
check("MIDI in: note 61 on T1 (IN, chord on) plays C E G, on T2 (OUT, chord on) the note 61, on T3 and T4 (IN) note 60",
      got[0][1] == [60, 64, 67] and got[1][2] == [CS4] and got[2][3] == [C4] and got[3][4] == [C4], got)

# ---- REC: C#4 recorded on each track (own steps), then played
ev, t0 = pre()
t = t0 + 300
for tr in range(4):
    ev += [(t, "btn 11")] + ([(t + 50, f"enc 0 {4 * tr}")] if tr else []) + [(t + 100, "btn 13"), (t + 150, f"keys {KEY_CS:#x}"),
                                                                           (t + 250, "keys 0"), (t + 450, "btn 13"), (t + 500, "btn 8"),
                                                                           (t + 600, "enc 1 1")]
    t += 800
ev += [(t, "enc 1 -3"), (t + 100, "btn 12")] + probes(t + 300, 80)
pr, _ = run("rec", ev, t + 4500)
check("REC: C#4 recorded and played: C4 on T1, T3, T4 (IN), C#4 on T2 (OUT)",
      [seen(pr, i + 1) for i in range(4)] == [[C4], [CS4], [C4], [C4]], [seen(pr, i + 1) for i in range(4)])


# ---- chord steps already in the pattern: C4 recorded on T2 in chord mode (T2 IN), then played: IN, a chord; OUT set, the same pattern: the note
def chord_step(out):
    ev, t0 = pre(())
    ev += to(t0 + 100, 0, 1) + tog(t0 + 200)
    t = t0 + 1300
    ev += [(t, "btn 11"), (t + 100, "btn 13"), (t + 150, f"keys {KEY_C:#x}"), (t + 250, "keys 0"), (t + 450, "btn 13"), (t + 500, "btn 8")]
    t += 700
    if out:                                     # (SCALE's KNOB 3 on T2: OUT)
        ev += [(t, "btn 3"), (t + 50, "enc 4 1"), (t + 100, "btn 8")]
        t += 200
    ev += [(t, "btn 12")] + probes(t + 300, 80)
    return run("cstep_out" if out else "cstep_in", ev, t + 4500)[0]


pr = chord_step(False)
check("a chord step recorded on T2 (chord mode, IN) plays its chord C E G", most(pr, 2) == 3 and set(seen(pr, 2)) == {60, 64, 67}, seen(pr, 2))
pr = chord_step(True)
check("the same chord step with T2 OUT plays the note alone (C4)", most(pr, 2) == 1 and seen(pr, 2) == [C4], (most(pr, 2), seen(pr, 2)))

# ---- GRID: a step's NOTE from OFF to C4, then three more steps: up the scale (IN: F4), a semitone each (OUT: Eb4)
ev, t0 = pre()
t = t0 + 300
for tr in range(4):
    ev += [(t, "btn 11")] + [(t + 50 + 400 * i, "enc 2 1") for i in range(4)] + [(t + 1700, "btn 8"), (t + 1750, "enc 1 1")]   # (a step at a time: a quick turn runs ahead)
    t += 1900
ev += [(t, "enc 1 -3"), (t + 50, "btn 12")] + probes(t + 300, 80)
pr, _ = run("grid", ev, t + 4500)
check("GRID's NOTE knob: +3 steps on a SCALE: F4 on IN tracks, +3 semitones (D#4) on T2 (OUT)",
      [seen(pr, i + 1) for i in range(4)] == [[65], [63], [65], [65]], [seen(pr, i + 1) for i in range(4)])

# ---- SEQ + RANDOM on T1 (IN) and T2 (OUT): T1's notes all in C major, T2's some off it
ev, t0 = pre()
t = t0 + 300
tool = lambda t, k: [(t, "down 11"), (t + 50, f"keys {k:#x}"), (t + 100, "keys 0"), (t + 150, "up 11")]
ev += tool(t, 0x4) + to(t + 300, 0, 1) + tool(t + 400, 0x4) + to(t + 700, 1, 0) + [(t + 800, "btn 12")] + probes(t + 1100, 80)
pr, _ = run("random", ev, t + 5200)
a, b = seen(pr, 1), seen(pr, 2)
check("SEQ + RANDOM: T1 (IN) all notes in C major, T2 (OUT) some off the scale", len(a) > 4 and inkey(a) and not inkey(b), (a, b))

# ---- SEQ + MUTATE: both patterns made IN (RANDOM), T2 set OUT, MUTATE twelve times on both: T1 stays in key, T2 leaves it
ev, t0 = pre(())
t = t0 + 300
ev += tool(t, 0x4) + to(t + 300, 0, 1) + tool(t + 400, 0x4) + to(t + 700, 1, 0)
ev += [(t + 800, "btn 8"), (t + 830, "btn 3"), (t + 850, "enc 1 1"), (t + 880, "enc 4 1"), (t + 900, "enc 1 -1")]   # (T2: SCALE page, OUT)
t += 1000
for i in range(12):
    ev += tool(t, 0x1000) + to(t + 200, 0, 1) + tool(t + 250, 0x1000) + to(t + 450, 1, 0)
    t += 500
ev += [(t, "btn 12")] + probes(t + 300, 80)
pr, _ = run("mutate", ev, t + 4500)
a, b = seen(pr, 1), seen(pr, 2)
check("SEQ + MUTATE: T1 (IN) stays in C major, T2 (OUT) leaves it", len(a) > 4 and inkey(a) and not inkey(b), (a, b))

# ---- GENERATE: T1 (IN) in the scale, T2 (OUT) not (40 s each)
for tr, nm in ((0, "T1 (IN)"), (1, "T2 (OUT)")):
    ev, t0 = pre()
    t = t0 + 300
    ev += go(t - 100, tr) + [(t, "down 2"), (t + 20, f"keys {1 << STEP[tr]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")] + probes(t + 500, 400, 100)
    pr, _ = run(f"gen{tr}", ev, t + 41000)
    s = seen(pr, tr + 1)
    check(f"GENERATE on {nm}: notes " + ("all in C major" if tr == 0 else "off the scale too"),
          len(s) > 2 and (inkey(s) if tr == 0 else not inkey(s)), s)

# ---- ARP: chord mode on T1 and T2, C#4 held: T1's arp steps through C E G, T2's holds the note alone
ev, t0 = pre()
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100) + to(t0 + 2000, 1, 0)
t = t0 + 2200
for tr in range(2):
    ev += to(t - 600, tr - 1, tr) if tr else []
    ev += [(t - 500, "down 10"), (t + 200, "up 10"), (t + 400, f"keys {KEY_CS:#x}")] + probes(t + 500, 20, 100)
    ev += [(t + 2600, "keys 0"), (t + 2700, "down 10"), (t + 3400, "up 10")]
    t += 4200
pr, _ = run("arp", ev, t)
b = t0 + 2200
check("ARP: T1's (IN) steps through C E G, T2's (OUT) plays the one note C#4",
      seen(pr, 1, b, b + 2600) == [60, 64, 67] and seen(pr, 2, b + 4200, b + 4200 + 2600) == [CS4],
      (seen(pr, 1, b, b + 2600), seen(pr, 2, b + 4200, b + 4200 + 2600)))

# ---- saved: slot A saved with T2 OUT; T2 IN; slot A recalled: OUT again; NEW: all IN
ev, t0 = pre()
t = t0 + 200
ev += [(t, "down 9"), (t + 20, "keys 0x80"), (t + 40, "keys 0"), (t + 60, "up 9"), (t + 300, "probe")]
ev += to(t + 400, 0, 1) + [(t + 450, "btn 8"), (t + 480, "btn 3"), (t + 520, "enc 4 -1")] + to(t + 560, 1, 0) + [(t + 800, "probe")]
ev += [(t + 1000, "down 9"), (t + 1020, "keys 0x1"), (t + 1040, "keys 0"), (t + 1060, "up 9"), (t + 1500, "probe")]
ev += [(t + 1600, "btn 9"), (t + 1650, "btn 9"), (t + 1700, "enc 5 3"), (t + 1800, "btn 1"), (t + 1850, "btn 1"), (t + 2300, "probe")]   # (NEW)
_, sc = run("slot", ev, t + 2600)
ms = sorted(m for m in sc if m >= t)
want = [[0, 1, 0, 0], [0, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 0]]
check("slot A saved with T2 OUT; T2 IN; slot A recalled: T2 OUT again; NEW: every track IN", [sc[m] for m in ms] == want,
      [sc[m] for m in ms])

# ---- the packed project: byte 26 bit 6 of T2's 52 bytes, nothing else differs from the same project with T2 IN
def state(name, ev, end, env=None):
    p = OUT / f"{name}.state"
    run(name, ev, end, dict(env or {}, GRIMM_STATE_OUT=str(p)))
    txt = p.read_text().split("\nwork ")[1]
    hdr, body = txt.split("\n", 1)
    return bytes.fromhex("".join(body.split("\nslot ")[0].split()))[:int(hdr)]


a = state("pack_in", [(300, "btn 3"), (350, "enc 3 2")], 800)
ev, t0 = pre()
b = state("pack_out", ev, t0 + 300)
diff = [(i, x ^ y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
check("packed project: T2 OUT differs from IN in one bit: byte 26 of T2's 52 bytes (work byte 78), bit 6", diff == [(52 + 26, 0x40)], diff)

# ---- a project from before (bit 0): loads IN; the bit set: OUT; a PHASE track's knob in byte 26 (5) the same either way
img = bytearray(2576)
img[0] = 6                                      # (T1: PHASE)
for with_bit in (0, 0x40):
    img[26] = 5 | with_bit
    img[52 + 26] = with_bit
    (OUT / f"work{with_bit}.bin").write_bytes(img)
    (OUT / f"w{with_bit}.txt").write_text(f"500 work {OUT / f'work{with_bit}.bin'}\n900 probe\n1200 end\n")
    out = subprocess.run([BIN, str(OUT / f"w{with_bit}"), str(OUT / f"w{with_bit}.txt")], capture_output=True, text=True, check=True).stdout
    sco = [ln.split()[2:6] for ln in out.splitlines() if ln.startswith("scout ")][-1]
    p1 = [ln for ln in out.splitlines() if ln.startswith("probe ")][-1].split(" p1 ")[1].split(" fxk")[0].split(",")
    want_s = ["1", "1", "0", "0"] if with_bit else ["0", "0", "0", "0"]
    check(f"a project loaded with bit 6 of byte 26 {'set on T1 and T2' if with_bit else 'clear (a save from before)'}: " +
          ("those tracks OUT" if with_bit else "every track IN") + ", PHASE's knob 2 (5) untouched",
          sco == want_s and p1[1] == "5", (sco, p1))

# ======================================================================================================================================
# MODE: MIX / SOLO (SCALE page KNOB 4). MIX: every IN track follows the main ROOT / SCALE (all the above); SOLO: every IN track its own (KNOB 1-2 show and set the
# selected track's own), an OUT track none. A track's own scale is saved as a code N: 0 none, 1 + ROOT x 14 + SCALE (in spare bits: no record grows)
DMAJ = {1, 2, 4, 6, 7, 9, 11}                   # (D major's pitch classes: C# D E F# G A B; D DORIAN has C major's notes, so the behaviour below uses D MAJOR)
CODE = lambda r, s: 1 + r * 14 + s              # (an own scale's saved code)


def solo_pre(owns, out=(2,), main=(0, 2), at=300):
    """the SCALE page: main (ROOT, SCALE), the tracks in out OUT; MODE SOLO; the tracks in owns {track: (ROOT, SCALE)} their own; T1 selected again -> (events, time done)"""
    ev, cur, t = [(at, "btn 3")], 0, at + 50
    if main[0]:
        ev += [(t, f"enc 2 {main[0]}")]
        t += 400
    ev += [(t, f"enc 3 {main[1]}")]
    t += 400
    for tr in out:
        ev += to(t, cur, tr) + [(t + 50, "enc 4 1")]
        cur, t = tr, t + 400
    ev += to(t, cur, 0)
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


OWN2 = {1: (2, 2)}                              # T2 own D MAJOR (T1, T4 keep their copy of the main C MAJOR, T3 is OUT)
C3, C31, C129, C32 = CODE(0, 2), CODE(2, 2), CODE(9, 2), CODE(2, 3)

# ---- MIX -> SOLO: each track with none gets a copy of the main (here E MAJOR); a track that has one keeps it; SOLO -> MIX -> SOLO keeps them
ev, t0 = solo_pre(OWN2, out=(), main=(4, 2))
t = t0
ev += [(100, "probe"), (t, "probe"), (t + 100, "enc 5 -1"), (t + 600, "probe"), (t + 700, "enc 2 3"), (t + 1200, "probe"), (t + 1300, "enc 5 1"), (t + 1800, "probe")]
run("mixsolo", ev, t + 2200)
o = LAST["own"]
cc = [CODE(4, 2), C31, CODE(4, 2), CODE(4, 2)]
check("MIX -> SOLO: each track with none gets a copy of the main (E MAJOR), T2's own (D MAJOR) set; MIX again, the main changed (ROOT +3): every code kept; SOLO again: the same "
      "codes (a track that has one keeps it)", [o[m] for m in sorted(o)] == [(0, [0, 0, 0, 0]), (1, cc), (0, cc), (0, cc), (1, cc)], [o[m] for m in sorted(o)])

# ---- T1 C MAJOR, T2 D DORIAN, T3 OUT: KNOB 1-2 show and set the selected track's own; the header
ev, t0 = solo_pre({1: (2, 3)}, at=6000)             # (the screen only after the boot: 5.6 s)
t = t0
ev += [(t + 300, "probe"), (t + 600, "enc 1 1"), (t + 900, "probe"), (t + 1200, "enc 1 1"), (t + 1500, "probe"), (t + 1800, "enc 1 -1"), (t + 1900, "enc 5 -1"), (t + 2300, "probe")]
run("spec", ev, t + 2700, fps=20)
sl, hd, o = LAST["slab"], LAST["head"], LAST["own"]
ms = sorted(m for m in sl if m > t0)
check("SOLO, T2 own D DORIAN: its code is 1 + 2 x 14 + 3, T1's and T4's a copy of C MAJOR, T3's (OUT) too", o[ms[0]] == (1, [C3, C32, C3, C3]), o[ms[0]])
check("SOLO: the slabs show T1's ROOT C, SCALE MAJOR, TRACK IN, MODE SOLO; T2's D, DORIAN; T3 (OUT): the main's (C MAJOR), TRACK OUT",
      [(sl[m]["ROOT"], sl[m]["SCALE"], sl[m]["TRACK"], sl[m]["MODE"]) for m in ms[:3]] == [("C", "MAJOR", "IN", "SOLO"), ("D", "DORIAN", "IN", "SOLO"), ("C", "MAJOR", "OUT", "SOLO")],
      [sl[m] for m in ms[:3]])
check("SOLO: the SCALE page's header reads SCALE SOLO on T1 and T2, SCALE OUT on T3; MIX, T2 selected: the slabs show the main's C MAJOR, MODE MIX, the header SCALE",
      [hd[m] for m in ms[:3]] == ["SCALE_SOLO", "SCALE_SOLO", "SCALE_OUT"] and (sl[ms[3]]["ROOT"], sl[ms[3]]["SCALE"], sl[ms[3]]["MODE"]) == ("C", "MAJOR", "MIX") and hd[ms[3]] == "SCALE",
      (hd, sl[ms[3]]))

# ---- SOLO through the keys and MIDI in: C#4 / F4 on each track: T1 C MAJOR, T2 D MAJOR, T3 OUT (as played), T4 its copy of C MAJOR; MIX: T2 back on the main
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
check("SOLO, keys: C#4 plays C4 on T1, C#4 on T2 (D MAJOR), C#4 raw on T3 (OUT), C4 on T4", [g[i + 1] for i, g in enumerate(got[:4])] == [[C4], [CS4], [CS4], [C4]], got[:4])
check("SOLO, keys: F4 plays F4 on T1, E4 on T2 (F is not in D MAJOR), F4 raw on T3 (OUT), F4 on T4", [g[i + 1] for i, g in enumerate(got[4:8])] == [[65], [64], [65], [65]], got[4:8])
check("SOLO, MIDI in: note 61 on T1 -> 60, T2 -> 61, T3 (OUT) -> 61, T4 -> 60", [g[i + 1] for i, g in enumerate(got[8:12])] == [[C4], [CS4], [CS4], [C4]], got[8:12])
check("MIX again (own scales kept): C#4 on T2 -> C4 (the main's); SOLO again: -> C#4", got[12][2] == [C4] and got[13][2] == [CS4], got[12:14])

# ---- chord type SCALE in SOLO: chord mode on T1, T2, T3: C#4 -> T1 C E G, T2 C# E G (D MAJOR's triad on C#), T3 (OUT) C#4 alone, T4 (chord off) C4
ev, t0 = solo_pre(OWN2)
ev += tog(t0 + 100) + to(t0 + 1000, 0, 1) + tog(t0 + 1100) + to(t0 + 2000, 1, 2) + tog(t0 + 2100) + to(t0 + 3000, 2, 0)
t = t0 + 3200
for tr in range(4):
    ev += go(t - 100, tr) if tr else []
    ev += [(t, f"keys {KEY_CS:#x}"), (t + 200, "probe"), (t + 300, "keys 0")]
    t += 3000
pr, _ = run("solochord", ev, t + 200)
got = [pr[m] for m in sorted(pr) if m > t0]
check("SOLO, chord type SCALE: C#4 -> T1 C E G, T2 C# E G (its own D MAJOR), T3 (OUT, chord mode on) C#4 alone, T4 (chord off) C4",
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
check("SOLO, GRID's NOTE knob (OFF, then +3 steps of the scale): T1 F4, T2 E4 (D MAJOR: B3 C#4 D4 E4), T3 D#4 (OUT: semitones), T4 F4", got == [[65], [64], [63], [65]], got)
ev, t0 = solo_pre(OWN2)
t = t0 + 300
for tr in range(4):
    ev += [(t, "btn 11")] + ([(t + 50, f"enc 0 {4 * tr}")] if tr else []) + [(t + 100, "btn 13"), (t + 150, "keys 0x1000"), (t + 250, "keys 0"), (t + 450, "btn 13"), (t + 500, "btn 8"),
                                                                           (t + 600, "enc 1 1")]
    t += 800
ev += [(t, "enc 1 -3"), (t + 100, "btn 12")] + probes(t + 300, 80)
pr, _ = run("solorec", ev, t + 4500)
got = [seen(pr, i + 1) for i in range(4)]
check("SOLO, REC: F4 recorded and played: F4 on T1 and T4, E4 on T2 (D MAJOR), F4 raw on T3 (OUT)", got == [[65], [64], [65], [65]], got)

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
ev, t0 = pre(())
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
    ev, t0 = solo_pre(owns, out=())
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

print(f"scale track test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
