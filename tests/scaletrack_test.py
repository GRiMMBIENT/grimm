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


def run(name, ev, end, env=None):
    """the script run: ({ms: {track 1..4: the notes on}}, {ms: [SCALE TRACK of T1 .. T4]})"""
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True,
                         env=dict(os.environ, **(env or {}))).stdout
    notes, sco = {}, {}
    for ln in out.splitlines():
        if ln.startswith("scout "):
            v = ln.split()
            sco[int(v[1])] = [int(x) for x in v[2:6]]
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

print(f"scale track test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
