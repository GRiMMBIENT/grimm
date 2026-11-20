#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: the song's chain always moves on (firmware/src/song.c). Host mode, a user's chain as his FM-1 has it (a report: "stuck at row 4, 7/16"): A x2, B x16, A x8, C x16, D x8, then the END; the slots'
tracks as his are (T1, T2, T4 at 1/16, 64 steps; T3 at 1/16 in A, at 1/8T in B, C, D, its PLAY MODE PINGPONG, RANDOM, PINGPONG, PINGPONG), made through PROJECTS' SAVE, MODE SONG, the tempo's 300 BPM (his is 56:
the same ticks, sooner).
  - every row ends when it should (its REPEATS x its pass's ticks after the row before; 97280 ticks in all): the row, the passes left and the ticks into the pass seen every second all along, and SONG
    stops at the END, the song's own counters (the chain's steps entered: 5; the passes counted: 50) as they should be
  - the same with SONG LOOP: the chain comes round again and goes on (the steps entered keep counting)
  - MODE OFF and back to SONG (or SONG LOOP) while it plays: the chain's place is kept while OFF (the row, its passes left, the ticks into the pass: as they were) and on from there after: the row and the passes left right
    at every second with the time spent in OFF added, the song ending at its time plus that; also with a slot recalled meanwhile; OFF, STOP, MODE SONG, PLAY: from row 1 (and OFF, STOP, PLAY, MODE SONG: no song, as before)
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

# ---- MODE OFF and back while it plays: the chain's place kept, on from there
PAGE_SONG = [(2000, "page 6")]
OFF_ = lambda t: [(t, "enc 5 -9")]
ON_ = lambda t, m=1: [(t, "enc 5 -9"), (t + 5, f"enc 5 {m}")]


def play2(name, mode, extra, secs, probes=()):
    p = OUT / f"{name}.bin"
    p.write_bytes(work(A, chain=CHAIN, mode=mode))
    ev = [(500, f"work {p}")] + PAGE_SONG + [(3000, "btn 12")] + extra + [(3200 + k * 1000, "probe") for k in range(secs)] + [(t, "probe") for t in probes]
    return run(name, ev, 3300 + secs * 1000, env=ENV)


def at_ms(res, ms):
    return next(r for r in res if r["ms"] == ms)


def toggle_case(name, mode, label):
    T_OFF, T_ON = 23000, 33000                   # (20 s and 30 s into the play: row 2, B x16, a pass 4.3 s)
    res = play2(name, mode, OFF_(T_OFF) + ON_(T_ON, mode), 500 if mode == 2 else 240, probes=(T_OFF - 20, T_OFF + 20, T_ON - 20, T_ON + 20, T_ON + 500))
    before, in_off, after = at_ms(res, T_OFF - 20), [r for r in res if T_OFF + 20 <= r["ms"] <= T_ON - 20], at_ms(res, T_ON + 20)
    check(f"{label}: OFF mid-row: the mode is OFF, the chain's place kept (the row, the passes left, the ticks into the pass the same at every probe while OFF)",
          before["at"] == 1 and all(r["at"] == before["at"] and r["left"] == before["left"] and r["t"] == in_off[0]["t"] and r["play"] == 1 for r in in_off) and len(in_off) > 8
          and 0 <= in_off[0]["t"] - before["t"] <= 20, (before["at"], before["left"], before["t"], [(r["at"], r["left"], r["t"]) for r in in_off[:3]]))
    off = at_ms(res, T_ON + 20)["ticks"] - at_ms(res, T_OFF + 20)["ticks"]
    ps = [r for r in res if r["play"] and r["ms"] > T_ON + 20 and r["ticks"] > 10]
    ex = (lambda t: expect(t)) if mode == 1 else (lambda t: expect(t % TOTAL))
    bad_ = [(r["ticks"], (r["at"], r["left"]), ex(r["ticks"] - off - 8), ex(r["ticks"] - off + 8)) for r in ps
            if (r["at"], r["left"]) not in (ex(r["ticks"] - off - 8), ex(r["ticks"] - off + 8))]
    check(f"{label}: back on: the row and the passes left right at every second, the {off} ticks in OFF added", len(ps) > (150 if mode == 1 else 400) and not bad_, bad_[:3])
    fin = res[-1]
    if mode == 1:
        last = [r for r in res if r["play"]][-1]
        check(f"{label}: the song ends at its time plus the time in OFF ({TOTAL} + {off} ticks), then PLAY is off", fin["play"] == 0 and TOTAL + off - 1000 <= last["ticks"] <= TOTAL + off + 8, (fin["play"], last["ticks"], TOTAL + off))
    else:
        check(f"{label}: still playing at the end, the chain's steps entered: 5 a round", fin["play"] == 1 and fin["rows"] >= 5 * ((fin["ticks"] - off) // TOTAL) + 1, (fin["play"], fin["rows"], fin["ticks"]))


toggle_case("tog-song", 1, "SONG")
toggle_case("tog-loop", 2, "SONG LOOP")

# a slot recalled while OFF (slot C: B's pass length, so the times stay): the chain resumes at its row, passes left as before
T_OFF, T_ON = 23000, 33000
rc = [(25000, "down 9"), (25040, "keys 0x4"), (25080, "keys 0"), (25120, "up 9")]
res = play2("tog-recall", 1, OFF_(T_OFF) + rc + ON_(T_ON), 240, probes=(T_OFF - 20, T_OFF + 20, T_ON + 20))
before, after = at_ms(res, T_OFF - 20), at_ms(res, T_ON + 20)
off = after["ticks"] - at_ms(res, T_OFF + 20)["ticks"]
ps = [r for r in res if r["play"] and r["ms"] > T_ON + 20 and r["ticks"] > 10]
bad_ = [(r["ticks"], (r["at"], r["left"])) for r in ps if (r["at"], r["left"]) not in (expect(r["ticks"] - off - 8), expect(r["ticks"] - off + 8))]
check("a slot recalled meanwhile (OFF): back to SONG, the chain resumes at its row with the passes left as before, and moves on at the pass ends as usual",
      (after["at"], after["left"]) == (before["at"], before["left"]) and not bad_ and res[-1]["play"] == 0, (before["at"], before["left"], after["at"], after["left"], bad_[:3]))

# OFF, STOP, MODE SONG, PLAY: the song from row 1 (its passes counted again); OFF, STOP, PLAY, MODE SONG: no song, as before
ev = OFF_(23000) + [(25000, "btn 12")] + ON_(26000) + [(27000, "btn 12")]
res = play2("tog-stop", 1, ev, 40, probes=(24000, 27300, 29000))
r0, r1 = at_ms(res, 27300), at_ms(res, 29000)
check("OFF, STOP, MODE SONG, PLAY: the song from row 1 (row 1, its 2 passes, the ticks from the start)", at_ms(res, 24000)["play"] == 1 and (r0["at"], r0["left"]) == (0, 2) and r0["ticks"] < 400 and (r1["at"], r1["left"]) == (0, 2), (r0, r1))
ev = OFF_(23000) + [(25000, "btn 12"), (26000, "btn 12")] + ON_(27000)
res = play2("tog-stop2", 1, ev, 40, probes=(29000,))
r0 = at_ms(res, 29000)
check("OFF, STOP, PLAY (MODE still OFF), then MODE SONG: no song is running (as before: PLAY starts one)", r0["play"] == 1 and r0["at"] == -1, (r0["play"], r0["at"]))

sys.exit(1 if bad else 0)
