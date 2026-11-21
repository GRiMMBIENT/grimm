#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# GR!MM changes (file names): Copyright (C) 2026 GR!MM
"""The manual's screenshots (docs/screens/*.png, 480x480) drawn by the firmware itself in host mode.

  py tools/render_manual_screens.py            (needs WSL with cc, and Pillow)

Builds build/shots/grimm from firmware/src/grimm.c (APP_VER "3.0"), runs one script of button / knob / key events per
screen after the boot screen, and keeps the frame at the end of each. EYE is the default theme; the THEME section's
BRUTAL and MINIMAL screens come from the "theme N" host event."""
import os
import subprocess
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = "build/shots/grimm"
TMP = os.path.join(ROOT, "build", "shots", "tmp")
OUT = os.path.join(ROOT, "docs", "screens")
T0 = 6000
P = {"CRYPT PAD": 7, "FROZEN HALL": 9, "CHOIR OF GHOSTS": 31, "FUNERAL ORGAN": 19, "BOWED BELL": 17, "WRAITH": 25,
     "GREGORIAN": 36}
EDIT, HOME, ENV, LFO, SEL, GLO, SAVE, ARP, SEQ, FX, REC, OCTU = 6, 8, 4, 5, 3, 7, 9, 10, 11, 2, 13, 1
CHORD3 = (1 << 0) | (1 << 5) | (1 << 7)          # F3 A#3 C4


class S:
    """a script: events from T0, the frame at its end"""

    def __init__(self):
        self.t, self.ev = T0, []

    def at(self, e, dt=120):
        self.ev.append((self.t, e)); self.t += dt
        return self

    def btn(self, b, n=1):
        for _ in range(n): self.at(f"btn {b}")
        return self

    def preset(self, name):
        return self.at(f"enc 6 {P[name]}", 300)

    def system(self):
        return self.at(f"down {HOME}", 800).at(f"up {HOME}", 200)

    def keys(self, mask):
        return self.at(f"keys {mask:#x}", 400)


def sh(cmd):
    subprocess.run(["wsl", "-e", "sh", "-c", f"cd /mnt/c/Dev/mvave/grimm && {cmd}"], check=True)


def build():
    os.makedirs(TMP, exist_ok=True)
    sh('cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER="\\"3.0\\"" -Ifirmware/src -Ifirmware/gen '
       f'-o {BIN} firmware/src/grimm.c')


def run(name, s, extra_ms=600):
    end = s.t + extra_ms
    txt = os.path.join(TMP, name + ".txt")
    with open(txt, "w", newline="\n") as f:
        f.write("".join(f"{t} {e}\n" for t, e in sorted(s.ev, key=lambda q: q[0])) + f"{end} end\n")
    for f in os.listdir(TMP):
        if f.startswith(name + "-") and f.endswith(".ppm"): os.remove(os.path.join(TMP, f))
    sh(f"{BIN} build/shots/tmp/{name} build/shots/tmp/{name}.txt 4 > /dev/null")
    fr = sorted(f for f in os.listdir(TMP) if f.startswith(name + "-") and f.endswith(".ppm"))
    k = min(len(fr) - 1, (end - 150) // 250)    # (the frame just before the end)
    Image.open(os.path.join(TMP, fr[k])).convert("RGB").resize((480, 480), Image.NEAREST).save(os.path.join(OUT, name + ".png"))


R = {}
b = S(); b.t = 0
R["boot"] = (b, 4500)
R["home"] = S().preset("CRYPT PAD").keys(CHORD3)
R["mixer1"] = S().preset("CRYPT PAD").btn(HOME).at("enc 0 1").at("enc 2 50").keys(CHORD3)
R["levels"] = S().preset("CRYPT PAD").btn(HOME, 3).at("enc 2 30").at("enc 3 -12").at("enc 5 -25").keys(CHORD3)
R["va"] = S().preset("CRYPT PAD").btn(EDIT)
R["fm-algo"] = S().preset("FROZEN HALL").btn(EDIT, 2)
R["fm-op"] = S().preset("FROZEN HALL").btn(EDIT, 3)
R["env"] = S().preset("CRYPT PAD").btn(ENV)
R["lfo"] = S().preset("CRYPT PAD").btn(LFO).at("enc 3 50")
R["scale"] = S().btn(SEL).at("enc 2 9").at("enc 3 1")
R["chord"] = S().btn(SEL, 2).at("enc 2 6")
R["arp"] = S().btn(ARP)
g = S().preset("CRYPT PAD").btn(SEQ).btn(REC)
for k in (0, 2, 4, 5, 7, 9, 11, 12):
    g.at(f"keys {1 << k:#x}", 80).at("keys 0", 80)
R["seq"] = g.btn(REC).at("enc 0 -8")
R["save"] = S().btn(SAVE)
R["save-generate"] = S().btn(SAVE, 3)
R["song"] = S().btn(GLO).at("enc 3 -4").at("enc 4 1").at("enc 2 1").at("enc 3 -3").at("enc 5 1")
R["tape"] = S().btn(FX).at("enc 2 30").at("enc 3 50")
R["drive"] = S().btn(FX, 6).at("enc 2 60")
R["perform"] = S().preset("CRYPT PAD").at(f"keys {CHORD3:#x}").at(f"down {FX}", 600)
R["system"] = S().system()
R["system2"] = S().system().btn(HOME)
R["system3"] = S().system().btn(HOME, 2)
for th, nm in ((0, "eye"), (1, "brutal"), (2, "minimal")):         # the THEME section: HOME and LEVELS in each
    R[f"theme-{nm}-home"] = S().at(f"theme {th}", 300).preset("CRYPT PAD").keys(CHORD3)
    R[f"theme-{nm}-levels"] = S().at(f"theme {th}", 300).preset("CRYPT PAD").btn(HOME, 3).at("enc 2 30").at("enc 3 -12").at("enc 5 -25").keys(CHORD3)

if __name__ == "__main__":
    only = sys.argv[1:]
    build()
    os.makedirs(OUT, exist_ok=True)
    for name, v in R.items():
        if only and name not in only: continue
        s, extra = v if isinstance(v, tuple) else (v, 600)
        run(name, s, extra)
        print("screen", name)
