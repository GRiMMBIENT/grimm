#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: song mode never restarts a track (firmware/src/song.c, seq.c's seq_place). A pass is the longest pattern's length and the song only counts them; every track runs free, its position back to
step 1 only by its own wrap at its own length. Host mode, the project as a user's FM-1 had it when T1..T4 jumped back at a pass's end: T3 at 1/8T (32 ticks a step), T1, T2, T4 at 1/16 (24 ticks), all four 64 steps
(T3 PINGPONG / RANDOM in the slots), the chain A, B, C, D, the slots made through PROJECTS' SAVE.
  - SONG: A twice, B, C, D once each (a pass is 1536 ticks in A, 2048 in B, C, D): T1, T2, T4 run through every pass end and every slot change as if nothing happened (their positions follow the clock, every 100 ms),
    no jump counted at all (no pass's end, no song step), no wrap before the length; PLAY stops at the chain's end
  - the same with SONG LOOP, three minutes (the chain over and over)
  - a slot with fewer STEPS (T2: 16) coming in at a chain step: T2 keeps its place wrapped into 16 (one counted jump, reason: the song's next step), then T2 wraps at 16, and comes back to 64 in the next slot at the place it was at
  - mixed DIVISIONs, lengths and PLAY MODES (FORWARD, PINGPONG, BACKWARD, RANDOM), SONG LOOP: no jump, no early wrap, every position inside its track's length, T1 on the clock
  - a slot recalled while playing (SAVE held + F4, at the next bar, no song) keeps every track's place too
    python3 tests/songpass_test.py [build/host/grimm]"""
import os
import subprocess
import sys
from pathlib import Path

BIN = sys.argv[1] if len(sys.argv) > 1 else "build/host/grimm"
OUT = Path("build/songpass")
OUT.mkdir(parents=True, exist_ok=True)
bad = 0
DIV_T = [96, 64, 48, 32, 24, 16, 12, 8]
FWD, BWD, PONG, RND = 0, 1, 2, 3


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  song pass: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


def work(tracks, bpm=300, chain=(), mode=0):
    """the working project (2576 B, firmware/src/store.c WORK_PK): tracks = [(steps, div, mode)] x 4; chain = [(slot 0..3, repeats)]"""
    b = bytearray(2576)
    b[224], b[225] = bpm & 255, bpm >> 8
    for t, (st, dv, md) in enumerate(tracks):
        o = 228 + 260 * t
        b[o], b[o + 1], b[o + 2], b[o + 3] = st, dv, 0, md
        for k in range(st):                      # a note on every fourth step so that something sounds
            if k % 4 == 0:
                b[o + 4 + 4 * k] = 48 + t * 5 + k % 12 | (100 & 1) << 7      # (NOTE 7 bits, CHANCE 100 from bit 7, RATCHET 1, LENGTH 1)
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
    pr, cur = {}, None
    for ln in out.splitlines():
        if ln.startswith("probe "):
            cur = int(ln.split()[1])
            pr[cur] = dict(play=int(ln.split(" play ")[1].split()[0]), seq=int(ln.split(" seq ")[1].split()[0]), ticks=int(ln.split(" ticks ")[1].split()[0]),
                           pos=[int(x) for x in ln.split(" pos ")[1].split()[0].split(",")])
        elif ln.startswith("seqjump ") and cur is not None:
            w = ln.split()
            pr[cur].update(jumps=int(w[1]), early=int(w[3]), why=int(w[5]), trk=int(w[7]), frm=int(w[9]), lc=int(w[13]), wraps=[int(x) for x in w[17].split(",")])
        elif ln.startswith("seqxport ") and cur is not None:
            w = ln.split()
            pr[cur].update(starts=int(w[2]), stops=int(w[4]), pc=int(w[12]))
    return pr


def near(a, b, n):                               # (positions within 1 step of each other, round a track of n steps)
    d = (a - b) % n
    return d <= 1 or d >= n - 1


PROJ = [(7000, "btn 9"), (7050, "btn 9")]        # SAVE, SAVE: PROJECTS


def slot_save(t, k, w):                          # the working project w loaded (at t), saved into slot k (0..3): KNOB 1 SLOT, KNOB 4 ACTION SAVE, OCT+ twice
    return [(t, f"work {w}"), (t + 100, "enc 2 -9"), (t + 110, f"enc 2 {k}"), (t + 120, "enc 5 -9"), (t + 160, "enc 5 1"), (t + 300, "btn 1"), (t + 400, "btn 1")]


def make_slots(name, slots):
    """slots: 4 working projects; the flash image after PROJECTS' SAVE of each into A..D"""
    ev = list(PROJ)
    for k, w in enumerate(slots):
        p = OUT / f"{name}-slot{k}.bin"
        p.write_bytes(w)
        ev += slot_save(8000 + 1500 * k, k, p)
    run(name + "-mk", ev, 16000, env=dict(GRIMM_SAVE_OUT=str(OUT / f"{name}.save")))
    return dict(GRIMM_SAVE_IN=str(OUT / f"{name}.save"))


def play_run(name, proj, env, secs, every=100, t0=3000, extra=()):
    p = OUT / f"{name}.bin"
    p.write_bytes(proj)
    ev = [(500, f"work {p}"), (t0, "btn 12")] + [(t0 + 200 + k * every, "probe") for k in range(0, secs * 1000 // every)] + list(extra)
    return run(name, ev, t0 + 300 + secs * 1000, env=env)


def run_probes(pr, t0=3200):
    return [pr[t] for t in sorted(pr) if t >= t0]


# ---- a user's project: T3 at 1/8T (div 3), T1, T2, T4 at 1/16 (div 4), all 64 steps; slot A: T3 PONG at 1/16
A = [(64, 4, FWD), (64, 4, FWD), (64, 4, PONG), (64, 4, FWD)]
B = [(64, 4, FWD), (64, 4, FWD), (64, 3, RND), (64, 4, FWD)]
C = [(64, 4, FWD), (64, 4, FWD), (64, 3, RND), (64, 4, FWD)]
D = [(64, 4, FWD), (64, 4, FWD), (64, 3, PONG), (64, 4, FWD)]
CHAIN = [(0, 2), (1, 1), (2, 1), (3, 1)]         # A twice (3072 ticks), B, C, D (2048 each): 9216 ticks, 19.2 s at 300 BPM
ENV1 = make_slots("user", [work(x) for x in (A, B, C, D)])
pr = play_run("user", work(A, chain=CHAIN, mode=1), ENV1, 22)
ps = [p for p in run_probes(pr) if p["seq"] == 1]
fin = pr[max(pr)]
ok = all(near(p["pos"][0], p["ticks"] // 24 % 64, 64) and p["pos"][0] == p["pos"][1] == p["pos"][3] for p in ps)
check("SONG A A B C D (T3 at 1/8T in B, C, D, T1, T2, T4 at 1/16, 64 steps each): T1, T2, T4 follow the clock through all four pass ends and the slot changes, never put back (positions every 100 ms)",
      len(ps) > 170 and ok, [(p["ticks"], p["pos"]) for p in ps if not near(p["pos"][0], p["ticks"] // 24 % 64, 64)][:4])
check("... no jump counted (no song pass's end, no song step), no wrap before the length, no change of STEPS, MODE or DIVISION of a playing track by the song (the slots' own: none either)",
      fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0, (fin["jumps"], fin["early"], fin["lc"], fin["why"], fin["trk"], fin["frm"]))
check("... the song played out and PLAY stopped at its end (9216 ticks), after the last probe's ticks went past 9000", fin["seq"] == 0 and max(p["ticks"] for p in ps) > 9000, (fin["seq"], max(p["ticks"] for p in ps)))
t3 = [p for p in ps if 3072 < p["ticks"] < 5100]
check("T3 (RANDOM at 1/8T in B) stays inside its 64 steps", all(0 <= p["pos"][2] < 64 for p in ps), [p["pos"] for p in ps if not 0 <= p["pos"][2] < 64][:3])

# ---- SONG LOOP, three minutes: the chain over and over
pr = play_run("user-loop", work(A, chain=CHAIN, mode=2), ENV1, 180, every=1000)
ps = [p for p in run_probes(pr) if p["seq"] == 1]
fin = pr[max(pr)]
check("SONG LOOP, three minutes (about eight rounds of the chain): T1, T2, T4 on the clock all along, never put back; no jump, no early wrap",
      len(ps) > 170 and all(near(p["pos"][0], p["ticks"] // 24 % 64, 64) and p["pos"][0] == p["pos"][1] == p["pos"][3] for p in ps) and fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0,
      (len(ps), fin["jumps"], fin["early"], fin["why"], fin["trk"], fin["frm"], [(p["ticks"], p["pos"]) for p in ps if not near(p["pos"][0], p["ticks"] // 24 % 64, 64)][:3]))

# ---- a slot with fewer STEPS coming in at a chain step: T2's place wrapped into it, then it wraps at 16, and the next slot (64 again) takes it as it is
C16 = [(64, 4, FWD), (16, 4, FWD), (64, 3, RND), (64, 4, FWD)]
ENV2 = make_slots("short", [work(x) for x in (A, B, C16, D)])
pr = play_run("short", work(A, chain=CHAIN, mode=1), ENV2, 22)
ps = [p for p in run_probes(pr) if p["seq"] == 1]
fin = pr[max(pr)]


def t2_model(tk):                                # T2: 64 steps to 5120 (C comes in), 16 there (the place 213 % 64 = 21 -> 5), 64 from 7168 (D) on
    s = tk // 24
    if tk < 5120:
        return s % 64, 64
    if tk < 7168:
        return (5 + s - 5120 // 24) % 16, 16
    return (10 + s - 7168 // 24) % 64, 64


bad_t2 = [(p["ticks"], p["pos"][1], t2_model(p["ticks"])) for p in ps if not near(p["pos"][1], *t2_model(p["ticks"]))]
check("a slot with T2 at 16 steps in C: T2 on from its place wrapped into 16 (21 -> 5), wraps at 16 there, and in D (64 again) goes on from the place it was at (10): the model, every 100 ms", len(ps) > 170 and not bad_t2, bad_t2[:4])
check("... T1, T4 on the clock all along; exactly one jump counted: T2's place wrapped into the new length (the song's next step, reason 3, from step 22)",
      all(near(p["pos"][0], p["ticks"] // 24 % 64, 64) and near(p["pos"][3], p["ticks"] // 24 % 64, 64) for p in ps) and (fin["jumps"], fin["why"], fin["trk"], fin["frm"]) == (1, 3, 2, 22),
      (fin["jumps"], fin["why"], fin["trk"], fin["frm"]))

# ---- mixed DIVISIONs, lengths and PLAY MODES, SONG LOOP (no slot used: the working project's patterns play on)
MIX = [(64, 4, FWD), (32, 2, PONG), (48, 6, BWD), (16, 1, RND)]
pr = play_run("mix", work(MIX, chain=[(0, 3), (1, 2)], mode=2), {}, 60, every=500)
ps = [p for p in run_probes(pr) if p["seq"] == 1]
fin = pr[max(pr)]
lens = [m[0] for m in MIX]
check("mixed DIVISIONs (1/16, 1/8, 1/32, 1/4T), lengths (64, 32, 48, 16) and PLAY MODES (FWD, PONG, BWD, RND), SONG LOOP, a minute: every position inside its track's length, T1 on the clock, no jump, no early wrap",
      len(ps) > 110 and all(all(0 <= p["pos"][i] < lens[i] for i in range(4)) and near(p["pos"][0], p["ticks"] // 24 % 64, 64) for p in ps) and fin["jumps"] == 0 and fin["early"] == 0 and fin["lc"] == 0,
      (len(ps), fin["jumps"], fin["early"], fin["why"], fin["trk"], fin["frm"]))

# ---- a slot recalled while playing (SAVE held + A3: slot C, T2 at 16 steps, at the next bar; no song): every track keeps its place, T2's wrapped into 16
pr = play_run("recall", work(A, mode=0), ENV2, 12, every=100, extra=[(5000, "down 9"), (5040, "keys 0x10"), (5080, "keys 0"), (5120, "up 9")])
ps = [p for p in run_probes(pr) if p["seq"] == 1]
fin = pr[max(pr)]
before = [p for p in ps if p["ticks"] < 1100]
after = [p for p in ps if p["ticks"] > 1200]
check("a slot (C, T2 at 16 steps) recalled while playing, at the next bar (tick 1152): T1, T4 on the clock through it; T2 on from its place wrapped into 16 (step 49 -> 1) and wrapping there; exactly that one jump counted (reason 2, a slot recalled)",
      len(before) > 5 and len(after) > 50 and all(near(p["pos"][0], p["ticks"] // 24 % 64, 64) and near(p["pos"][3], p["ticks"] // 24 % 64, 64) for p in ps)
      and all(near(p["pos"][1], p["ticks"] // 24 % 64, 64) for p in before) and all(near(p["pos"][1], p["ticks"] // 24 % 16, 16) for p in after) and (fin["jumps"], fin["why"], fin["trk"], fin["frm"]) == (1, 2, 2, 49),
      (len(before), len(after), fin["jumps"], fin["why"], fin["trk"], fin["frm"], [(p["ticks"], p["pos"]) for p in after if not near(p["pos"][1], p["ticks"] // 24 % 16, 16)][:3]))

print("song pass:", "FAILED" if bad else "ok")
sys.exit(1 if bad else 0)
