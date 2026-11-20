#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: the song's chain always moves on (firmware/src/song.c). Host mode, a user's chain as his FM-1 has it (a report: "stuck at row 4, 7/16"): A x2, B x16, A x8, C x16, D x8, then the END; the slots'
tracks as his are (T1, T2, T4 at 1/16, 64 steps; T3 at 1/16 in A, at 1/8T in B, C, D, its PLAY MODE PINGPONG, RANDOM, PINGPONG, PINGPONG), made through PROJECTS' SAVE, MODE SONG, the tempo's 300 BPM (his is 56:
the same ticks, sooner).
  - every row ends when it should (its REPEATS x its pass's ticks after the row before; 97280 ticks in all): the row, the passes left and the ticks into the pass seen every second all along, and SONG
    stops at the END, the song's own counters (the chain's steps entered: 5; the passes counted: 50) as they should be
  - the same with SONG LOOP: the chain comes round again and goes on (the steps entered keep counting)
    python3 tests/songend_test.py [build/host/grimm]"""
import os
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/songend")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0
FWD, BWD, PONG, RND = 0, 1, 2, 3
DIV_T = [96, 64, 48, 32, 24, 16, 12, 8]


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  song end: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def work(tracks, bpm=300, chain=(), mode=0):
    """the working project (2576 B, firmware/src/store.c WORK_PK): tracks = [(steps, div, mode)] x 4; chain = [(slot 0..3, repeats)]"""
    b = bytearray(2576)
    b[224], b[225] = bpm & 255, bpm >> 8
    for t, (st, dv, md) in enumerate(tracks):
        o = 228 + 260 * t
        b[o], b[o + 1], b[o + 2], b[o + 3] = st, dv, 0, md
        for k in range(st):
            if k % 4 == 0:
                b[o + 4 + 4 * k] = 48 + t * 5 + k % 12 | (100 & 1) << 7
                b[o + 5 + 4 * k] = 100 >> 1
    s = 2420
    for k in range(16):
        slot, rep = chain[k] if k < len(chain) else (4, 1)
        b[s + k] = slot | (rep - 1) << 3
    b[s + 16] = mode
    return bytes(b)


def run(name, ev, end, env=None):
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {e}\n" for t, e in sorted(ev, key=lambda q: q[0])) + f"{end} end\n")
    out = subprocess.run([BIN, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, **(env or {}))).stdout
    res, cur = [], None
    for ln in out.splitlines():
        if ln.startswith("probe "):
            cur = dict(ms=int(ln.split()[1]), play=int(ln.split(" play ")[1].split()[0]), ticks=int(ln.split(" ticks ")[1].split()[0]))
            res.append(cur)
        elif ln.startswith("songstate ") and cur is not None:
            w = ln.split()
            cur.update(at=int(w[2]), left=int(w[4]), t=int(w[6]), len=int(w[8]), rows=int(w[16]), passes=int(w[18]))
    return res


PROJ = [(7000, "btn 9"), (7050, "btn 9")]        # SAVE, SAVE: PROJECTS


def slot_save(t, k, w):                          # the working project w loaded (at t), saved into slot k (0..3)
    return [(t, f"work {w}"), (t + 100, "enc 2 -9"), (t + 110, f"enc 2 {k}"), (t + 120, "enc 5 -9"), (t + 160, "enc 5 1"), (t + 300, "btn 1"), (t + 400, "btn 1")]


def make_slots(name, slots):
    ev = list(PROJ)
    for k, w in enumerate(slots):
        p = OUT / f"{name}-slot{k}.bin"
        p.write_bytes(w)
        ev += slot_save(8000 + 1500 * k, k, p)
    run(name + "-mk", ev, 16000, env=dict(GRIMM_SAVE_OUT=str(OUT / f"{name}.save")))
    return dict(GRIMM_SAVE_IN=str(OUT / f"{name}.save"))


A = [(64, 4, FWD), (64, 4, FWD), (64, 4, PONG), (64, 4, FWD)]
B = [(64, 4, FWD), (64, 4, FWD), (64, 3, RND), (64, 4, FWD)]
C = [(64, 4, FWD), (64, 4, FWD), (64, 3, PONG), (64, 4, FWD)]
D = [(64, 4, FWD), (64, 4, FWD), (64, 3, PONG), (64, 4, FWD)]
SLOTS = [A, B, C, D]
CHAIN = [(0, 2), (1, 16), (0, 8), (2, 16), (3, 8)]
ENV = make_slots("user", [work(x) for x in SLOTS])


def pass_ticks(slot):
    return max(st * DIV_T[dv] for st, dv, md in SLOTS[slot])


def expect(t):
    """(row 0.., passes left) after t ticks; None after the END"""
    start = 0
    for i, (slot, rep) in enumerate(CHAIN):
        n = pass_ticks(slot)
        if t < start + rep * n:
            return i, rep - (t - start) // n
        start += rep * n
    return None


TOTAL = sum(pass_ticks(s) * r for s, r in CHAIN)


def play(name, mode, secs):
    p = OUT / f"{name}.bin"
    p.write_bytes(work(A, chain=CHAIN, mode=mode))
    ev = [(500, f"work {p}"), (3000, "btn 12")] + [(3200 + k * 1000, "probe") for k in range(secs)]
    return run(name, ev, 3300 + secs * 1000, env=ENV)


# ---- SONG: every row at its time, the END stops it
res = play("song", 1, 240)
ps = [r for r in res if r["play"] and r["ticks"] > 10]
off = [(r["ticks"], (r["at"], r["left"]), expect(r["ticks"] - 8), expect(r["ticks"] + 8)) for r in ps
       if (r["at"], r["left"]) not in (expect(r["ticks"] - 8), expect(r["ticks"] + 8))]
check(f"SONG A x2, B x16, A x8, C x16, D x8 ({TOTAL} ticks): the row and the passes left right at every second, to the last row's last pass", len(ps) > 190 and not off, off[:3])
fin = res[-1]
check(f"... the END stops it ({TOTAL} ticks in all): PLAY is off at the end and the last probe seen playing was inside the last pass", fin["play"] == 0 and ps and TOTAL - 1000 <= ps[-1]["ticks"] <= TOTAL,
      (fin["play"], ps[-1]["ticks"] if ps else None))
check("... the song's own counters: 5 chain steps entered, 50 passes counted", fin["rows"] == 5 and fin["passes"] == 50, (fin["rows"], fin["passes"]))

# ---- SONG LOOP: the chain comes round again, and again
res = play("loop", 2, 500)
ps = [r for r in res if r["play"]]
fin = res[-1]
rounds = fin["ticks"] // TOTAL
check(f"SONG LOOP (500 s, {fin['ticks'] // TOTAL} rounds of the chain): still playing, the chain's steps entered and the passes counted keep up with the ticks",
      fin["play"] == 1 and rounds >= 2 and fin["rows"] >= 5 * rounds + 1 and fin["passes"] >= 50 * rounds, (fin["play"], fin["ticks"], fin["rows"], fin["passes"]))
off = [(r["ticks"], (r["at"], r["left"])) for r in ps if r["ticks"] > 10 and
       (r["at"], r["left"]) not in (expect((r["ticks"] - 8) % TOTAL), expect((r["ticks"] + 8) % TOTAL))]
check("... the row and the passes left right at every second, round after round", len(ps) > 450 and not off, off[:3])

sys.exit(1 if bad else 0)
