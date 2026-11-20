#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 GR!MM
"""GR!MM V3.0: FREEZE let go is no hard stop (firmware/src/grain.c). Host mode: T1's saw chord (keys held 1.0 .. 3.8 s) through its GRAIN send, FREEZE on at 3.5 s (FX held + F3), the chord let go at 3.8 s:
the frozen cloud sounds alone. FREEZE let go at 8.0 s. The output (the 24-bit words, GRIMM_RAW_OUT, left) measured:
  - no step at the switch: the largest sample-to-sample step from 7.99 s to 9 s is not above the frozen sound's own (6 .. 7.9 s), and the same with FREEZE again within the fade
  - DELAY and SPACE at MIX 0: the cloud falls over the fade (every 0.2 s window lower than the one before, to under 3 % of the frozen level by 8.9 s) and then there is silence (9 .. 10 s, under 1 %)
  - SPACE at its MIX (the default 100, SIZE 80: 6.4 s): the reverb is heard seconds after (10 .. 11 s, over 3 % of the frozen level, over 20 times the silent case), falling
  - FREEZE again at 8.3 s (inside the fade): the cloud is back (up within a block, no step) and stays while frozen (to 12 s, level as before)
  - after the fade the GRAIN records again: a chord played at 9.5 .. 10.2 s is heard in the cloud after it (10.4 .. 11.0 s)
  - FREEZE never touched: no FREEZE, the same bytes as before the change (tests/tapeoff_test.py's reference covers GRAIN's whole path)
With --wavs OLD_BIN: the two binaries' WAVs of the first two cases into build/freeze-wavs/ (before-*.wav, after-*.wav) to listen to.
  python3 tests/freeze_test.py [build/host/grimm] [--wavs OLD_BIN]"""
import array
import os
import re
import subprocess
import sys
import wave
from pathlib import Path

args = [a for a in sys.argv[1:] if not a.startswith("--")]
BIN = args[0] if args else "build/host/grimm"
OLD = sys.argv[sys.argv.index("--wavs") + 1] if "--wavs" in sys.argv else None
if OLD and OLD == BIN:
    OLD = None
OUT = Path("build/freeze-wavs")
OUT.mkdir(parents=True, exist_ok=True)
FS = 44100
bad = 0


def check(what, ok, detail=""):
    global bad
    print(f"  {'ok' if ok else 'FAIL':4s}  freeze: {what}" + (f" ({detail})" if detail and not ok else ""))
    bad += not ok


FZ = lambda t: [(t, "down 2"), (t + 30, "keys 0x1"), (t + 60, "keys 0"), (t + 90, "up 2")]   # FX held, F3 tapped, FX let go
PAD = [(1000, "keys 0x880"), (3800, "keys 0")]
SETUP = [(400, "btn 8"), (410, "enc 0 4"), (420, "enc 2 100")]            # MIXER 1: the GRAIN tile, T1's GRAIN send up
DELAY0 = [(500, "btn 2"), (510, "btn 2"), (520, "btn 2"), (600, "enc 5 -127")]   # FX x3: DELAY, KNOB 4: MIX 0
SPACE0 = [(700, "btn 2"), (900, "enc 4 -127")]                           # FX once more: SPACE, KNOB 3: MIX 0


def run(binp, name, ev, end, probe=False):
    ev = SETUP + ev + FZ(3500) + PAD + ([(2000, "probe")] if probe else [])
    path = OUT / f"{name}.txt"
    path.write_text("".join(f"{t} {s}\n" for t, s in sorted(ev, key=lambda e: e[0])) + f"{end} end\n")
    raw = OUT / f"{name}.raw"
    out = subprocess.run([binp, str(OUT / name), str(path)], capture_output=True, text=True, check=True, env=dict(os.environ, GRIMM_RAW_OUT=str(raw))).stdout
    a = array.array("i")
    a.frombytes(raw.read_bytes())
    return a[0::2], out


def rms(x, t0, t1):
    s = x[FS * t0 // 1000:FS * t1 // 1000]
    return (sum(v * v for v in s) / max(1, len(s))) ** .5


def step(x, t0, t1):
    return max(abs(x[i] - x[i - 1]) for i in range(FS * t0 // 1000, FS * t1 // 1000))


def fxk(out):
    m = re.search(r" fxk ([\d,]+)", out)
    return [int(v) for v in m[1].split(",")] if m else []


# ---- DELAY and SPACE at MIX 0: the cloud alone
x, out = run(BIN, "off-d0s0", DELAY0 + SPACE0 + FZ(8000), 12000, probe=True)
k = fxk(out)
check("the setup: GRAIN MIX 100, DELAY MIX 0, SPACE MIX 0", len(k) == 16 and k[7] == 100 and k[11] == 0 and k[14] == 0, k)
fro = rms(x, 6000, 7900)
check("the frozen cloud sounds alone from the chord's end to the switch (6 .. 7.9 s)", fro > 5e4, fro)
w = [rms(x, 8000 + 200 * i, 8200 + 200 * i) for i in range(5)]
check("the cloud falls over the fade: every 0.2 s window below the one before, under 3 % by 8.8 .. 9.0 s", all(w[i + 1] < w[i] for i in range(4)) and w[4] < 0.03 * fro, [round(v / fro, 3) for v in w])
check("... and silence after it (9 .. 10 s and 10 .. 12 s under 1 %)", rms(x, 9000, 10000) < 0.01 * fro and rms(x, 10000, 12000) < 0.01 * fro, (rms(x, 9000, 10000) / fro, rms(x, 10000, 12000) / fro))
base = step(x, 6000, 7900)
check("no step at the switch (7.99 .. 9 s: the largest step not above the frozen sound's own)", step(x, 7990, 9000) <= base * 1.05, (step(x, 7990, 9000), base))
x1 = x
# ---- SPACE at its MIX: the reverb rings on
x, out = run(BIN, "off-d0", DELAY0 + FZ(8000), 14000, probe=True)
k = fxk(out)
check("the setup: DELAY MIX 0, SPACE MIX 100", len(k) == 16 and k[11] == 0 and k[14] == 100, k)
fro2 = rms(x, 6000, 7900)
t1, t2 = rms(x, 10000, 11000), rms(x, 12000, 13000)
check("SPACE's tail rings on seconds after (10 .. 11 s over 3 % of the frozen level, over 20 times the silent case; 12 .. 13 s lower)", t1 > 0.03 * fro2 and t1 > 20 * rms(x1, 10000, 11000) and t2 < t1, (t1 / fro2, t2 / fro2, rms(x1, 10000, 11000) / fro))
check("... no step at the switch there either", step(x, 7990, 9000) <= step(x, 6000, 7900) * 1.05, (step(x, 7990, 9000), step(x, 6000, 7900)))
# ---- FREEZE again inside the fade
x, _ = run(BIN, "refreeze", DELAY0 + SPACE0 + FZ(8000) + FZ(8300), 12000)
fr3 = rms(x, 6000, 7900)
check("FREEZE again at 8.3 s: the cloud is back and stays while frozen (11 .. 12 s over 40 % of before)", rms(x, 11000, 12000) > 0.4 * fr3, rms(x, 11000, 12000) / fr3)
check("... no step at either switch (7.99 .. 8.5 s; 8.2 .. 9 s)", step(x, 7990, 8500) <= step(x, 6000, 7900) * 1.05 and step(x, 8200, 9000) <= step(x, 6000, 7900) * 1.05, (step(x, 7990, 9000), step(x, 6000, 7900)))
# ---- after the fade the GRAIN records again
x, _ = run(BIN, "again", DELAY0 + SPACE0 + FZ(8000) + [(9500, "keys 0x880"), (10200, "keys 0")], 13000)
check("after the fade the GRAIN records again: a chord at 9.5 .. 10.2 s sounds in the cloud after it (10.4 .. 11 s over 10 % of the frozen level)", rms(x, 10400, 11000) > 0.1 * fro, rms(x, 10400, 11000) / fro)

if OLD:
    for nm, ev, end in (("d0s0", DELAY0 + SPACE0 + FZ(8000), 12000), ("space", DELAY0 + FZ(8000), 14000)):
        raws = {}
        for tag, b in (("before", OLD), ("after", BIN)):
            run(b, f"{tag}-{nm}", ev, end)
            raws[tag] = array.array("i")
            raws[tag].frombytes((OUT / f"{tag}-{nm}.raw").read_bytes())
        g = 0.7 * 32767 / (max(max(abs(v) for v in r) for r in raws.values()) or 1)
        for tag, r in raws.items():
            w = wave.open(str(OUT / f"{tag}-{nm}.wav"), "wb")
            w.setnchannels(2), w.setsampwidth(2), w.setframerate(FS)
            w.writeframes(array.array("h", (int(v * g) for v in r)).tobytes())
            w.close()
        print(f"  wav   build/freeze-wavs/before-{nm}.wav, after-{nm}.wav (one gain for both: the louder peak at 70 %)")

sys.exit(1 if bad else 0)
