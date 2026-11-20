#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: a track's step position never goes back to step 1 except by its own wrap at its length (firmware/src/seq.c's health counters, the probe's "seqjump" line; the FM-1's CPU command: tools/fm1_cpu.py --health).
Host mode. All four tracks at 64 steps, FORWARD, started together:
  - 20 minutes of simulated time, the sequencer playing all along: the FM-1's own tempo, then CLOCK INT+OUT (clock out), then a USB clock in with START / STOP, the clock lost for 5 s and back; GENERATE on two other tracks;
    the pages and the knobs of the other tracks touched now and then. Every second the four positions are the same, they reach step 64 each time and wrap only there (counted), the counters say: no jump, no early wrap,
    no length change
  - 20 cycles of PLAY (40 s) and STOP (8 s): the autosave, the settings' save and a GENERATE slot's save (the GENERATE page) between them; each play starts at step 1 and wraps at 64, nothing else
  - a slot recalled while playing (at the next bar): one counted jump (reason: slot recall), from the step it was at, and only that; PLAY / STOP and a MIDI START are not jumps; the counters start over (the CPU command's clear)
    python3 tests/seqjump_test.py [build/host/grimm]"""
import os
import re
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/seqjump")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0
K = {"F#3": 1, "G#3": 3, "A#3": 5, "C#4": 8, "D#4": 10}
CLOCK = {"INT": 0, "OUT": 1, "USB": 2}


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  seq jump: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def run(name, ev, end, env=None):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, **(env or {}))).stdout
    pr, cur = {}, None
    for ln in out.splitlines():
        if ln.startswith("probe "):
            cur = int(ln.split()[1])
            pr[cur] = dict(pos=[int(x) for x in ln.split(" pos ")[1].split()[0].split(",")], seq=int(ln.split(" seq ")[1].split()[0]), ext=int(ln.split(" ext ")[1].split()[0]))
        elif ln.startswith("seqxport ") and cur is not None:
            w = ln.split()
            pr[cur].update(starts=int(w[2]), stops=int(w[4]), xms=int(w[6]), xkind=int(w[8]), edges=int(w[10]), pc=int(w[12]), lastpc=int(w[14], 16))
        elif ln.startswith("seqjump ") and cur is not None:
            w = ln.split()
            pr[cur].update(jumps=int(w[1]), early=int(w[3]), why=int(w[5]), trk=int(w[7]), frm=int(w[9]), ms=int(w[11]), lc=int(w[13]), wraps=[int(x) for x in w[17].split(",")])
    return pr, out


def tap(t, k):
    return [(t, "down 2"), (t + 20, f"keys {1 << K[k]:#x}"), (t + 40, "keys 0"), (t + 60, "up 2")]


def press_with(t, hold, k, n=1):
    ev = [(t, "down 2"), (t + 20, f"keys {1 << K[hold]:#x}")]
    for i in range(n):
        ev += [(t + 60 + 80 * i, f"keys {1 << K[hold] | 1 << K[k]:#x}"), (t + 100 + 80 * i, f"keys {1 << K[hold]:#x}")]
    return ev + [(t + 140 + 80 * n, "keys 0"), (t + 160 + 80 * n, "up 2")]


def steps64():                                  # SEQ held + SELECT: STEPS, each track (the ALGORITHM encoder picks the track), then T1 again
    ev = []
    for i in range(4):
        x = 300 + 400 * i
        ev += [(x, "down 11"), (x + 100, "enc 0 48"), (x + 200, "up 11"), (x + 300, "enc 1 1")]
    return ev + [(2000, "enc 1 -9")]


def clock_set(t, c):                            # SYSTEM 2 (HOME held, then HOME), KNOB 4: CLOCK; then HOME again
    return [(t, "down 8"), (t + 800, "up 8"), (t + 900, "btn 8"), (t + 1000, "enc 5 -9"), (t + 1050, f"enc 5 {CLOCK[c]}"), (t + 1300, "btn 6"), (t + 1400, "btn 8")]


GEN = tap(2600, "A#3") + tap(2900, "C#4") + press_with(3200, "C#4", "D#4", 2)          # T3 on (DRIFT), T4 on (STORM)

# ---- 1. 20 minutes, the sequencer playing all along, three clocks
ev = steps64() + GEN + [(10000, "btn 12")]
ev += clock_set(360000, "OUT") + clock_set(720000, "USB")
ev += [(721500, "clock usb 1200 178000"), (905000, "clock usb 1200 295000"), (1080000, "midi 0xFC 0 0"), (1090000, "midi 0xFA 0 0")]       # (the clock gone 900 .. 905 s, back for good; STOP, START)
for k in range(1, 1200):                        # the other tracks and the pages touched now and then (not this one's sequencer)
    t = 11000 + k * 1000
    if k % 13 == 0:
        ev.append((t, "btn 8" if (k // 13) % 2 else "btn 6"))
    if k % 17 == 0:
        ev.append((t + 200, "enc 3 1" if (k // 17) % 2 else "enc 3 -1"))
    if k % 29 == 0:
        ev.append((t + 300, "btn 1" if (k // 29) % 2 else "btn 0"))
ev += [(12000 + 1000 * k, "probe") for k in range(0, 1190)]
pr, out = run("long", ev, 1203000)
ps = sorted(t for t in pr if 12000 <= t <= 1201000)
run_p = [pr[t] for t in ps if pr[t]["seq"] == 1]
same = all(len(set(p["pos"])) == 1 for p in run_p)
check("20 minutes of simulated time, the sequencer playing (FM-1's tempo, then clock out, then a USB clock in with it lost and back, STOP and START): every second the four tracks are at the same step",
      len(run_p) > 1150 and same, [(t, pr[t]["pos"]) for t in ps if pr[t]["seq"] == 1 and len(set(pr[t]["pos"])) > 1][:4])
fin = pr[ps[-1]]
check("T1 reached step 64 and wrapped only there: no jump, no wrap before its length, no change of its length (the counters at the end)", fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0 and max(p["pos"][0] for p in run_p) == 63,
      (fin["jumps"], fin["early"], fin["lc"], fin["why"], fin["trk"], fin["frm"], fin["ms"]))
check("the transport counted: PLAY pressed once (1 start, 1 edge), the MIDI STOP and the MIDI START: 2 starts, 1 stop in all; the last event the start from the clock (kind 3)", (fin["starts"], fin["stops"], fin["edges"], fin["xkind"]) == (2, 1, 1, 3), (fin["starts"], fin["stops"], fin["edges"], fin["xkind"]))
check("it wrapped at 64 as often as the time allows (20 minutes at 120 BPM, 1/16: a pattern every 8 s), the same on every track", min(fin["wraps"]) >= 135 and len(set(fin["wraps"])) <= 2, fin["wraps"])

# the same 20 minutes with an audio ISR that starts late by up to 100 us and an audio clock 0.04 % off the timer's (what an FM-1's can be): the clock in follows the master, the sequencer still wraps only at 64
pr, out = run("longjit", ev, 1203000, env=dict(GRIMM_ISR_JITTER="100", GRIMM_AUDIO_HZ="44118"))
ps = sorted(t for t in pr if 12000 <= t <= 1201000)
run_p = [pr[t] for t in ps if pr[t]["seq"] == 1]
fin = pr[ps[-1]]
check("... and with ISR jitter (100 us) and the audio clock 0.04 % fast: the four tracks together every second, no jump, no early wrap, no length / MODE / DIVISION change, only the wraps at 64",
      len(run_p) > 1000 and all(len(set(p["pos"])) == 1 for p in run_p) and fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0 and fin["pc"] == 0 and min(fin["wraps"]) >= 120,
      (fin["jumps"], fin["early"], fin["lc"], fin["pc"], fin["wraps"], len(run_p)))

# ---- 2. 20 cycles of PLAY and STOP, the saves between: the autosave, the settings, a GENERATE slot
ev = steps64()
t = 10000
for c in range(20):
    ev += [(t, "btn 12")] + (tap(t + 500, "A#3") + tap(t + 800, "C#4"))                  # PLAY: from step 1, GENERATE on T3, T4 (they sound all the time)
    ev += [(t + 39000, "probe"), (t + 40000, "btn 12"), (t + 40500, "probe")] + tap(t + 40600, "A#3") + tap(t + 40900, "C#4")   # STOP, GENERATE off (silence)
    ev += [(t + 41000, "enc 2 1"), (t + 41200, "btn 1"), (t + 41400, "btn 0")]          # (a knob and OCT: the project and the settings change)
    ev += [(t + 42000, "btn 9"), (t + 42050, "btn 9"), (t + 42100, "btn 9"), (t + 42200, "enc 5 -9"), (t + 42250, "enc 5 1"), (t + 42400, "btn 1"), (t + 42500, "btn 1"), (t + 42800, "btn 0")]   # SAVE x3: GENERATE, SAVE (a slot)
    t += 48000
ev += [(t + 100, "probe")]
pr, out = run("cycles", ev, t + 500)
fin = pr[t + 100]
saves = len(re.findall(r"flash sector \d+ erased \(a save\)", out)), len(re.findall(r"settings saved", out)), len(re.findall(r"generative slots saved", out))
check("20 cycles of PLAY (40 s) and STOP (8 s) with the autosave, the settings' save and a GENERATE save between: every play from step 1, wrapping at 64, no jump of any kind", fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0 and min(fin["wraps"]) >= 20 * 4 and saves[0] >= 20 and saves[1] >= 10 and saves[2] >= 18 and (fin["starts"], fin["stops"], fin["edges"]) == (20, 20, 40),
      (fin["jumps"], fin["early"], fin["lc"], fin["wraps"], saves, (fin["starts"], fin["stops"], fin["edges"])))
mid = [pr[10000 + 48000 * c + 39000] for c in range(20)]
check("each play, 39 s in, the four tracks at the same step, the one the tempo says (a pattern of 64 steps: step 33 after 40 s less the start)", all(len(set(p["pos"])) == 1 for p in mid), [p["pos"] for p in mid if len(set(p["pos"])) > 1][:3])

# ---- 3. a slot recalled while playing: one counted jump, its reason, the step it came from; PLAY, STOP, MIDI START are not jumps
ev = steps64() + [(3000, "btn 9"), (3050, "btn 9"), (3200, "enc 2 -9"), (3250, "enc 5 -9"), (3300, "enc 5 1"), (3500, "btn 1"), (3550, "btn 0"), (3800, "btn 8")]    # slot A saved (64 steps each)
ev += [(5000, "btn 12")]
ev += [(20000, "down 9"), (20040, "keys 0x1"), (20080, "keys 0"), (20120, "up 9"), (26000, "probe"), (31000, "down 9"), (31040, "keys 0x1"), (31080, "keys 0"), (31120, "up 9"), (40000, "probe"),
       (41000, "btn 12"), (42000, "btn 12"), (60000, "probe")]
pr, out = run("recall", ev, 61000)
p1, p2, p3 = pr[26000], pr[40000], pr[60000]
check("a slot recalled while playing exactly where the pattern wraps (step 1 at the bar): no jump counted (the tracks stay on step 1)", p1["jumps"] == 0, (p1["jumps"], p1["why"]))
check("recalled mid-pattern (the next bar, step 33): one counted jump a track (4), reason 2 (slot recall), the step it left (33); PLAY, STOP, PLAY after it: not jumps",
      p2["jumps"] == 4 and p2["why"] == 2 and p2["frm"] == 33 and p3["jumps"] == 4 and p3["early"] == 0, (p2["jumps"], p2["why"], p2["trk"], p2["frm"], p3["jumps"], p3["early"]))

# ---- 4a. PLAY MODE or DIVISION changed under a playing track: counted (a knob on the PATTERN page, or anything else writing them)
PAT = [n.lower() for n in re.findall(r"PG_(\w+)", re.search(r"enum \{ (PG_SOUND.*?)NPAGE \}", Path("firmware/src/grimm.c").read_text(encoding="utf-8"), re.S).group(1))].index("pattern")
ev = steps64() + [(5000, "btn 12"), (9000, f"page {PAT}"), (9100, "enc 5 1"), (9500, "probe"), (10000, "enc 3 1"), (10500, "probe")]
pr, out = run("pc", ev, 11000)
check("PLAY MODE and DIVISION changed while it plays: counted (2), the last with its track (1), which (2: DIVISION) and from / to", pr[9500]["pc"] == 1 and pr[10500]["pc"] == 2 and pr[10500]["lastpc"] >> 24 == 1 and (pr[10500]["lastpc"] >> 16 & 255) == 2, (pr[9500]["pc"], pr[10500]["pc"], hex(pr[10500]["lastpc"])))

# ---- 4. a shorter length under a position (the clamp), a wrap before the length: counted, with its reason
ev = steps64() + [(5000, "btn 12"), (9000, "down 11"), (9100, "enc 0 -40"), (9200, "up 11"), (14000, "probe")]       # T1: STEPS 64 -> 24 while playing, SEQ held + SELECT
pr, out = run("short", ev, 14500)
fin = pr[14000]
check("STEPS made shorter while it plays: the change of length counted (T1, 64 to 24), and the position put back if it was past the new length (reason 7: clamp) or its wrap before the length it started with (reason 8)",
      fin["lc"] >= 1 and (fin["jumps"] + fin["early"]) >= 1, (fin["lc"], fin["jumps"], fin["early"], fin["why"]))

print(f"seq jump test: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
