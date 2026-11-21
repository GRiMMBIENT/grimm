#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# GR!MM changes (file names): Copyright (C) 2026 GR!MM
"""GR!MM's visual manual as a PDF: every page of the FM-1 as its screenshot, with a table of its controls.

  py tools/make_visual_manual.py [OUT.pdf]          (default build/release-3.0/GRIMM-V3.0-manual.pdf)

Needs Chrome or Edge (BROWSER=path to pick one). Reads
  tools/manual/controls-3.0.csv   every control, message and light, taken from the code (the PAGES table, the key handling,
                                  the header messages, the lights): the V2.0 inventory brought to the code of V3.0. For the next
                                  version: change the rows the code changed, set "New in X" to yes for the new ones, and
                                  change VERSION / NEWIN below
  build/manual/screens/*.png      the screens, py tools/render_manual_screens.py --vm  (the firmware drawing itself, host mode)
  assets/fonts/                   Press Start 2P (headings) and IBM Plex Sans (text), SIL Open Font License 1.1
Then run the page layout below (SECTIONS) over them: its text is the manual's own; the tables' rows come from the CSV."""
import csv
import html
import os
import subprocess
import sys
import tempfile
from pathlib import Path

VERSION = "3.0"
NEWIN = "New in 3.0"
ROOT = Path(__file__).resolve().parent.parent
CSV = ROOT / "tools" / "manual" / "controls-3.0.csv"
SHOTS = ROOT / "build" / "manual" / "screens"
FONTS = ROOT / "assets" / "fonts"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "release-3.0" / f"GRIMM-V{VERSION}-manual.pdf"

with open(CSV, encoding="utf-8-sig", newline="") as f:
    CR = list(csv.DictReader(f))
PAGE, CTL, NAME, DOES, RANGE, DEFAULT, ONLY, NEW = ("Button / Page / Page order", "Control", "Name on screen", "What it does",
                                                    "Range / options", "Default", "Only on", NEWIN)
USED = set()


def e(s):
    return html.escape(s or "", quote=False)


def rows(*pages, only=None, ctl=None, skip=None):
    """the CSV's rows of these pages (exact names), in order; only: 'Only on' contains; ctl: the control starts with one of"""
    out = []
    for i, r in enumerate(CR):
        if r[PAGE].strip() not in pages: continue
        if only and only not in r[ONLY]: continue
        if ctl and not any(r[CTL].startswith(c) for c in ctl): continue
        if skip and any(r[CTL].startswith(c) for c in skip): continue
        USED.add(i)
        out.append(r)
    return out


def trow(r, label=None):
    new = '<span class="new">NEW</span>' if r.get(NEW, "").strip() == "yes" else ""
    return (f'<tr><td class="c"><b>{e(label or r[CTL])}</b>{new}</td><td class="o">{e(r[NAME])}</td><td>{e(r[DOES])}</td>'
            f'<td class="g">{e(r[RANGE])}</td><td class="g">{e(r[DEFAULT])}</td></tr>')


def custom(ctl, name, does, rng="", default="", new=False):
    return {CTL: ctl, NAME: name, DOES: does, RANGE: rng, DEFAULT: default, NEW: "yes" if new else "no"}


def table(rs, labels=None):
    if not rs: return ""
    head = "<tr><th>Control</th><th>On screen</th><th>What it does</th><th>Range / options</th><th>Default</th></tr>"
    return f'<table class="t">{head}{"".join(trow(r, (labels or {}).get(i)) for i, r in enumerate(rs))}</table>'


def img(name, cls="shot"):
    p = SHOTS / f"{name}.png"
    if not p.exists(): raise SystemExit(f"missing screen {p}")
    return f'<img class="{cls}" src="{p.as_uri()}">'


def lab(r):
    """the control as the tables of 'Every page' and 'Buttons' write it: PLAY: tap, REC: hold ~1 s, EDIT held + OCT- / OCT+"""
    p, c = r.get(PAGE, "").strip(), r[CTL]
    if p.endswith(("(button)", "(buttons)", "(held)")):
        b = p.split(" (")[0]
        return f"{b} held {c}" if c.startswith("+") else f"{b}: {c}"
    if p.startswith("any page, "):
        return p[len("any page, "):] + ": " + c
    return c


def card(title, trigger, rs=None, shot=None, shots=(), note="", body="", labels=None, cls=""):
    pics = "".join(img(s) for s in ([shot] if shot else []) + list(shots))
    if labels == "auto": labels = {i: lab(r) for i, r in enumerate(rs or [])}
    inner = f'<div class="cw">{pics and f"<div class=pics>{pics}</div>"}<div class="tb">{table(rs or [], labels)}{body}</div></div>' \
        if (pics or rs or body) else ""
    return (f'<section class="card {cls}"><header><h3>{e(title)}</h3><span class="trig">{e(trigger)}</span></header>'
            f'{inner}{f"<p class=note>{e(note)}</p>" if note else ""}</section>')


def sec(num, title, intro, *cards):
    return (f'<div class="sec"><div class="num">{num}</div><h2>{e(title)}</h2><p class="intro">{e(intro)}</p><hr></div>'
            + "".join(cards))


def simple_table(head, rs):
    th = "".join(f"<th>{e(h)}</th>" for h in head)
    tr = "".join("<tr>" + "".join(f'<td class="{"c" if k == 0 else ""}">{x}</td>' for k, x in enumerate(r)) + "</tr>" for r in rs)
    return f'<table class="t s2"><tr>{th}</tr>{tr}</table>'


def newtag(r):
    return '<span class="new">NEW</span>' if r.get(NEW, "").strip() == "yes" else ""


# ---------------------------------------------------------------- the pages of the manual
BUTTONS = ["EDIT (button)", "SEL (button)", "GLO (button)", "HOME (button)", "HOME (held)", "SAVE (button)", "ARP (button)",
           "ARP (held)", "SEQ (button)", "FX (button)", "FX (held)", "PLAY (button)", "REC (button)", "ENV, LFO (buttons)"]


def buttons_card():
    rs, labels = [], {}
    for b in BUTTONS:
        for r in rows(b, ctl=("tap", "hold ~0.6 s", "hold ~0.3 s")):
            labels[len(rs)] = b.split(" (")[0] + ": " + r[CTL]
            rs.append(r)
    return card("Buttons: tap and hold", "What each button opens", rs, labels="auto")


def sound_cards():
    srcs = [("VA tracks", "SOUND - VA: virtual analog", "edit-1-sound-va"), ("FM tracks", "SOUND - FM: six operators", "edit-1-sound-fm"),
            ("SAMPLE tracks", "SOUND - SAMPLE: your four samples", "edit-1-sound-sample"),
            ("VOICE tracks", "SOUND - VOICE: formant voice and choirs", "edit-1-sound-voice"),
            ("WHEEL tracks", "SOUND - WHEEL: tonewheel organ", "edit-1-sound-wheel"),
            ("PHYS tracks", "SOUND - PHYS: physical models", "edit-1-sound-phys"),
            ("PHASE tracks", "SOUND - PHASE: phase distortion", "edit-1-sound-phase")]
    out = [card(t, "Tap EDIT", rows("EDIT / SOUND / 1", only=o), shot=s) for o, t, s in srcs]
    out.append(card("SOURCE", "Tap EDIT twice (FM: four times)", rows("EDIT / SOURCE / 2 (FM tracks: 4)", "EDIT / SOURCE / 2"), shot="edit-2-source",
                    shots=("edit-2-source-voice",)))
    out.append(card("FM ALGO", "FM tracks: tap EDIT twice", rows("EDIT / FM ALGO / 2"), shot="edit-2-fmalgo"))
    out.append(card("FM OP", "FM tracks: tap EDIT 3 times", rows("EDIT / FM OP / 3"), shot="edit-3-fmop"))
    out.append(card("LINE 2", "PHASE tracks: tap EDIT 3 times", rows("EDIT / LINE 2 / 3"), shot="edit-3-line2"))
    out.append(card("PHASE ENV", "PHASE tracks: tap EDIT four times", rows("EDIT / PHASE ENV / 4"), shot="edit-4-phaseenv"))
    return out


def tricks():
    tr = rows("FX (held)", ctl=("+ F3", "+ G3", "+ A3", "+ B3", "+ C4", "+ D4", "+ E4", "+ F4"))
    return rows("FX / PERFORM (held)") + tr


def gen_rows():
    return rows("FX (held)", ctl=("+ F#3", "+ G#3", "+ A#3", "+ C#4", "+ D#4", "+ F#4", "+ A#4"))


def header_rows(kind):
    out = []
    for i, r in enumerate(CR):
        if r[PAGE].strip() == kind:
            USED.add(i)
            out.append(r)
    return out


def msg_cards():
    """the header messages, two cards (a table never breaks over a page): Message | When (a message's own explanation under the When)"""
    rs = [[e(r[NAME]) + newtag(r), e(r[CTL]) + (f"<br><span class=g>{e(r[DOES])}</span>" if r[DOES] else "")] for r in header_rows("header message")]
    h = (len(rs) + 1) // 2
    return [card("Header messages", "Shown at the top of the screen", body=simple_table(["Message", "When"], rs[:h]), cls="msg"),
            card("Header messages, continued", "Shown at the top of the screen", body=simple_table(["Message", "When"], rs[h:]), cls="msg")]


def build_sections():
    S = []
    S.append(sec("01", "Getting around",
                 "GR!MM has four tracks that play at the same time and share six voices. ALGORITHM picks the track you are editing, "
                 "PRESETS loads a sound into it, and the buttons open the pages. These controls work on every page.",
                 card("Every page", "No button needed",
                      rows("any page", "any page except SEQ's", "any page, LATCH ON", "any page, REC on", "PLAY (button)", "REC (button)", "REC (held)",
                           "EDIT (held)") + rows("SEL (held)", ctl=("+ OCT+",)) +
                      [custom("six voices", "header VOICES FULL / NOTE TAKEN", "The four tracks share six voices; a track never takes a voice another "
                              "track is sounding. A chord's 2nd and further notes may take another track's fading note. VOICES FULL: a note found "
                              "no voice. NOTE TAKEN: a track with no voice took one. SYSTEM 2 shows VOICES n/6.", new=True)], labels="auto"),
                 buttons_card()))
    S.append(sec("02", "Home and the mixer",
                 "HOME shows the four tracks with their candles and levels. Tap HOME again for MIXER 1 (level and effect sends), MIXER 2 (pan and "
                 "the track filter) and LEVELS (all four tracks' levels). Hold GLO to mute and solo.",
                 card("HOME", "Tap HOME", rows("HOME / HOME / 1"), shot="home-1-home", shots=("home-1-home-chd",),
                      note="A small red CUT under a track's name: its filter is closed. DRY: its FX is at 0, so it gets no effects. CHD: its chord mode is on."),
                 card("MIXER 1", "Tap HOME twice", rows("HOME / MIXER 1 / 2"), shot="home-2-mixer1"),
                 card("MIXER 2", "Tap HOME three times", rows("HOME / MIXER 2 / 3"), shot="home-3-mixer2"),
                 card("LEVELS", "Tap HOME four times", rows("HOME / LEVELS / 4"), shot="home-4-levels")))
    S.append(sec("03", "Sound: the seven sources",
                 "Each track plays one of seven sources. EDIT opens the SOUND page of the selected track's source; tap EDIT again for SOURCE, where "
                 "you pick the source, LATCH, the choir TYPE and GLIDE. FM tracks get two extra pages (FM ALGO, FM OP), PHASE tracks get LINE 2 and PHASE ENV.",
                 *sound_cards()))
    S.append(sec("04", "Envelope and LFO",
                 "ENV shapes how each note starts and fades. LFO slowly moves one setting of the track. Every track has its own.",
                 card("ENV", "Tap ENV", rows("ENV / ENV / 1"), shot="env-1-env"),
                 card("LFO", "Tap LFO", rows("LFO / LFO / 1"), shot="lfo-1-lfo")))
    chord_extra = [custom("SEL light", "the SEL button's light", "Lit and steady: the selected track's chord mode is on, on every page. A slow blink: the "
                          "SCALE or CHORD page is open and chord mode is off. Dark: neither. HOME shows CHD under every track in chord mode.", new=True)]
    S.append(sec("05", "Scales and chords",
                 "SCALE keeps every key, MIDI note and recorded step in key. With chord mode on, one key plays a whole chord. In SCALE MODE SOLO every track "
                 "has a scale of its own.",
                 card("SCALE", "Tap SEL", rows("SEL / SCALE / 1"), shot="sel-1-scale", shots=("sel-1-scale-solo",)),
                 card("CHORD", "Tap SEL twice. Hold SEL: chord mode on/off", rows("SEL / CHORD / 2") + rows("SEL (button)", ctl=("hold",)) + chord_extra,
                      shot="sel-2-chord")))
    S.append(sec("06", "Arpeggiator",
                 "Hold ARP to switch it on for the selected track, then hold a few keys or a chord.",
                 card("ARP", "Tap ARP. Hold ARP: on/off", rows("ARP / ARP / 1") + rows("ARP (held)"), shot="arp-1-arp")))
    S.append(sec("07", "Sequencer",
                 "Every track has a pattern of up to 64 steps. Press REC and play to record; stopped, each key writes its note into the selected step. "
                 "Hold SEQ and press a key for the tools, and F#3 for the metronome.",
                 card("GRID", "Tap SEQ", rows("SEQ / GRID / 1", "SEQ pages", "SEL (held) on SEQ pages"), shot="seq-1-grid", shots=("seq-1-grid-sel-held",)),
                 card("PATTERN SETTINGS", "Tap SEQ twice", rows("SEQ / PATTERN SETTINGS / 2"), shot="seq-2-pattern"),
                 card("Tools and CLICK", "Hold SEQ + keys", rows("SEQ (held)") + rows("SEL (held)", ctl=("+ OCT-",)), shot="seq-click")))
    S.append(sec("08", "Effects",
                 "Six effect pages. TAPE works per track: its page holds the tape's settings, and each track's TAPE tile on MIXER 1 sends it through the tape. "
                 "DELAY, SPACE, GRAIN and, since 3.0, DRIVE get their sends on MIXER 1 too; HOME's FX knob turns all of a track's sends up or down together.",
                 card("TAPE", "Tap FX once", rows("FX / TAPE / 1"), shot="fx-1-tape"),
                 card("GRAIN", "Tap FX twice", rows("FX / GRAIN / 2"), shot="fx-2-grain"),
                 card("DELAY", "Tap FX 3 times", rows("FX / DELAY / 3"), shot="fx-3-delay"),
                 card("SPACE", "Tap FX 4 times", rows("FX / SPACE / 4"), shot="fx-4-space"),
                 card("MASTER", "Tap FX 5 times", rows("FX / MASTER / 5"), shot="fx-5-master"),
                 card("DRIVE", "Tap FX 6 times", rows("FX / DRIVE / 6"), shot="fx-6-drive",
                      note="A send effect since 3.0: raise a track's DRIVE send on MIXER 1 to drive that track. Projects from 2.0 load, but DRIVE sounds different in them.")))
    S.append(sec("09", "Perform and GENERATE",
                 "Hold FX and the keys become a performance layer: the white keys are tricks, the black keys run GENERATE, which plays a track by itself in "
                 "its own SCALE. FX + OCT- locks the layer open.",
                 card("PERFORM tricks", "Hold FX + white keys", tricks(), shot="perform", shots=("perform-trick",)),
                 card("FX LOCK", "Hold FX + OCT-", rows("FX (held)", ctl=("+ OCT-",)), shot="perform-fxlock"),
                 card("GENERATE", "Hold FX + black keys", gen_rows(), shot="perform-generate")))
    S.append(sec("10", "Saving and song mode",
                 "Your work saves itself when you stop. Save single sounds into 64 sound slots, whole set-ups into project slots A-D, the tracks' GENERATE "
                 "into four generative slots, and chain the slots into a song.",
                 card("SOUNDS", "Tap SAVE", rows("SAVE / SOUNDS / 1"), shot="save-1-sounds"),
                 card("PROJECTS", "Tap SAVE twice", rows("SAVE / PROJECTS / 2", "SAVE pages") + rows("SAVE (button)"), shot="save-2-projects"),
                 card("GENERATE", "Tap SAVE 3 times", rows("SAVE / GENERATE / 3"), shot="save-3-generate"),
                 card("Slots A-D", "Hold SAVE + white keys", rows("SAVE (held)"), shot="save-held"),
                 card("SONG", "Tap GLO", rows("GLO / SONG / 1") + rows("GLO (button)"), shot="glo-1-song"),
                 card("Mute and solo", "Hold GLO + white keys", rows("GLO (held)"))))
    S.append(sec("11", "System and MIDI",
                 "Hold HOME for SYSTEM; tap HOME again for SYSTEM 2 and SYSTEM 3. These settings are kept for everything you do.",
                 card("SYSTEM", "Hold HOME", rows("HOME / SYSTEM / hold"), shot="system-1-system"),
                 card("SYSTEM 2", "Hold HOME, then tap HOME", rows("HOME / SYSTEM 2 / hold + HOME", "SYSTEM 2, MIDI LEARN", "SYSTEM 2, SAMPLES RESTORE"),
                      shot="system-2-system2"),
                 card("SYSTEM 3", "Hold HOME, then tap HOME twice", rows("HOME / SYSTEM 3 / hold + HOME x2"), shot="system-3-system3"),
                 f'<section class="card themes"><header><h3>THEME: EYE, BRUTAL, MINIMAL</h3><span class="trig">SYSTEM 3, KNOB 3</span></header>'
                 f'<p class="note">Every page, the start-up screen and the header messages are drawn in all three looks, and the pages work the same in each. '
                 f'HOME and LEVELS below; every other screen in this manual is EYE. MINIMAL has a GLOW switch (KNOB 4).</p>'
                 f'<div class="tg"><div><b>EYE</b>{img("theme-eye-home", "th")}{img("theme-eye-levels", "th")}</div>'
                 f'<div><b>BRUTAL</b>{img("theme-brutal-home", "th")}{img("theme-brutal-levels", "th")}</div>'
                 f'<div><b>MINIMAL</b>{img("theme-minimal-home", "th")}{img("theme-minimal-levels", "th")}</div></div></section>',
                 card("MIDI in and out", "USB, and the 3.5 mm TRS jack (MIDI in only)",
                      body=simple_table(["", "What happens"], [[e(r[CTL]), e(r[DOES]) + newtag(r)] for r in header_rows("MIDI")]))))
    chain = [("1. Sources", "Each track plays one source. 6 voices shared by the four tracks; a track never takes another track's sounding voice."),
             ("2. Tape (per track)", "Tracks with their TAPE tile up: WOW slips their notes, SAT and TONE crossfade in."),
             ("3. Track filter and mix", "CUTOFF, RESONANCE, TYPE, POS; LEVEL and PAN; sends to DELAY, REVERB, GRAIN and DRIVE."),
             ("4. GRAIN", "A grain cloud from the GRAIN sends; it also goes into SPACE."),
             ("5. DELAY", "Tape echo from the DELAY sends; it also goes into SPACE."),
             ("6. SPACE", "The big reverb, from the REVERB sends, GRAIN and DELAY."),
             ("7. DRIVE and HISS", "NEW: DRIVE is a send: the tracks' DRIVE sends go through the DRIVE page's drive and come back into the mix. HISS while any track uses the tape."),
             ("8. MASTER filter", "On the whole mix, at PRE, POST or END. CLICK (the metronome) is added after it."),
             ("9. Out", "Headroom, MASTER volume and a safety limiter, then speaker, headphones and USB. Saves fade the sound out and in around the flash write.")]
    boxes = "".join(f'<div class="box"><b>{e(t)}</b><span>{e(d).replace("NEW:", "<span class=new>NEW</span>")}</span></div>' for t, d in chain)
    lights = [r for r in header_rows("lights")]
    lights.append(custom("HOME candles", "", "One candle per track: only the wick while the track is silent; the flame lights when it sounds and grows with its "
                         "level, then shrinks and goes out."))
    S.append(sec("12", "Reference", "How the sound flows, what the lights mean, and every message the header can show.",
                 card("Signal chain", "From key to output", body=f'<div class="chain">{boxes}</div>'),
                 card("Lights", "Keys and buttons", body=simple_table(["", "What it shows"], [[e(r[CTL]), e(r[DOES]) + newtag(r)] for r in lights])),
                 card("Header", "The top of the screen", body=simple_table(["Where", "What"], [[e(r[CTL]), e(r[NAME]) + newtag(r)] for r in header_rows("header")])),
                 *msg_cards()))
    return S


CSS = """
@font-face { font-family: PS2P; src: url('%(fonts)s/PressStart2P-Regular.ttf'); }
@font-face { font-family: Plex; font-weight: 400; src: url('%(fonts)s/ibm-plex-sans/ibm-plex-sans-latin-400-normal.woff2'); }
@font-face { font-family: Plex; font-weight: 400; font-style: italic; src: url('%(fonts)s/ibm-plex-sans/ibm-plex-sans-latin-400-italic.woff2'); }
@font-face { font-family: Plex; font-weight: 600; src: url('%(fonts)s/ibm-plex-sans/ibm-plex-sans-latin-600-normal.woff2'); }
@page { size: A4; margin: 13mm 14mm 17mm 14mm; background: #0e0c0c; @bottom-center { content: "GR!MM V%(ver)s MANUAL  \\00B7  " counter(page); font: 7pt Plex, sans-serif; color: #5d5a55; } }
@page :first { margin: 0; background: #0e0c0c; @bottom-center { content: ""; } }
* { box-sizing: border-box; -webkit-print-color-adjust: exact; print-color-adjust: exact; }
html { background: #0e0c0c; }
body { margin: 0; background: #0e0c0c; color: #d8d1c3; font: 8.6pt/1.4 Plex, sans-serif; }
.cover { height: 297mm; width: 210mm; display: flex; flex-direction: column; align-items: center; justify-content: center; break-after: page; }
.cover .logo { width: 100mm; border: 0; image-rendering: pixelated; }
.cover h1 { font: 11pt/1.8 PS2P, monospace; color: #c7321d; text-align: center; margin: 14mm 0 0; font-weight: 400; letter-spacing: 1px; }
.cover p { position: absolute; bottom: 24mm; width: 120mm; text-align: center; font-size: 7.5pt; color: #6f6b64; margin: 0; }
.how h2 { margin-top: 4mm; }
.how li { margin: 3px 0; font-size: 9pt; }
.sec { break-before: page; margin-bottom: 5mm; }
.sec:first-of-type { break-before: auto; }
.sec .num { font: 9pt PS2P, monospace; color: #c7321d; margin-top: 2mm; }
h2 { font: 400 18pt/1.3 PS2P, monospace; color: #e8e2d4; margin: 3mm 0 4mm; }
.intro { font-size: 9.2pt; color: #aaa59a; max-width: 165mm; margin: 0 0 4mm; }
hr { border: 0; border-top: 1.5px solid #c7321d; margin: 0; }
.card { background: #171613; border: 1px solid #23201e; border-radius: 6px; padding: 3.2mm 4mm 3mm; margin: 4.5mm 0; break-inside: avoid; }
.card header { display: flex; justify-content: space-between; align-items: baseline; margin-bottom: 2.4mm; }
.card h3 { font: 400 8.2pt/1.3 PS2P, monospace; color: #e8e2d4; margin: 0; }
.trig { font-weight: 600; font-size: 7.5pt; color: #c7321d; text-align: right; }
.cw { display: flex; gap: 4mm; align-items: flex-start; }
.pics { width: 41mm; flex: none; display: flex; flex-direction: column; gap: 2mm; }
.shot { width: 100%; display: block; image-rendering: pixelated; border: 1px solid #000; break-inside: avoid; }
.tb { flex: 1; min-width: 0; }
table.t { border-collapse: collapse; width: 100%; font-size: 7.4pt; line-height: 1.32; }
table.t th { font: 400 4.7pt PS2P, monospace; color: #77736b; text-align: left; padding: 0 2mm 1.6mm 0; letter-spacing: .3px; }
table.t td { padding: 1.7mm 2mm 1.7mm 0; border-top: 1px solid #23201e; vertical-align: top; color: #d8d1c3; }
table.t td.c { width: 22mm; color: #e8e2d4; }
table.t td.o { width: 24mm; color: #df9a80; }
table.t td.g { color: #9a958a; }
table.s2 td.c { width: 45mm; }
.msg table.s2 td.c { width: 78mm; }
table.s2 td { color: #d8d1c3; }
.new { display: block; width: 8mm; margin-top: 1mm; background: #c7321d; color: #fff; font: 600 5pt/1 Plex, sans-serif; padding: 1px 0; border-radius: 2px; text-align: center; letter-spacing: .4px; }
td .new { display: inline-block; margin: 0 0 0 4px; width: auto; padding: 1px 3px; vertical-align: 1px; }
.note { font-size: 7.6pt; color: #aaa59a; margin: 2.4mm 0 0; padding-left: 2.5mm; border-left: 2px solid #c7321d; }
.chain { display: grid; grid-template-columns: repeat(3, 1fr); gap: 2.4mm; }
.box { border: 1px solid #2b2824; border-top: 2px solid #c7321d; padding: 2mm 2.4mm; display: flex; flex-direction: column; gap: 1mm; font-size: 7.3pt; color: #aaa59a; }
.box b { color: #e8e2d4; font-size: 7.8pt; }
.tg { display: grid; grid-template-columns: repeat(3, 1fr); gap: 3mm; }
.tg div { display: flex; flex-direction: column; gap: 2mm; align-items: stretch; }
.tg b { font: 400 6.5pt PS2P, monospace; color: #e8e2d4; }
.th { width: 100%; border: 1px solid #000; image-rendering: pixelated; display: block; }
.themes { break-inside: avoid; }
.themes .note { margin-bottom: 3mm; }
"""


def main():
    secs = "".join(build_sections())
    unused = [r for i, r in enumerate(CR) if i not in USED]
    if unused:
        print("rows of the CSV not placed in the manual:", file=sys.stderr)
        for r in unused: print("  ", r[PAGE], "|", r[CTL], "|", r[NAME], file=sys.stderr)
    how = ('<div class="how sec" style="break-before:page"><h2>HOW TO READ THIS MANUAL</h2><p class="intro">Every page of GR!MM is shown as it looks on the '
           "FM-1's screen, with a table of what its four knobs do. The four tiles at the bottom of the screen always belong to KNOB 1-4, left to right.</p>"
           "<ul><li><b>Tap</b> a button: open its page. Tap again: its next page. The page changes when you let go.</li>"
           "<li><b>Hold</b> a button: its second function (written as <i>held</i>).</li><li><b>A + B</b>: hold A, then press B.</li>"
           "<li><b>F3 ... G5</b>: the 27 keys from left to right. White keys F3-F4 and black keys F#3-A#4 are used for shortcuts.</li>"
           "<li><b>T1-T4</b>: the four tracks. Turn ALGORITHM to pick one; most pages show the selected track.</li>"
           f'<li><span class="new" style="display:inline-block;width:auto;padding:1px 4px;margin:0 4px 0 0">NEW</span>marks what is new in V{VERSION}.</li>'
           "<li>The screens are shown in the EYE theme; SYSTEM 3's THEME shows the other two looks.</li></ul></div>")
    cover = (f'<div class="cover">{img("boot", "logo")}<h1>VISUAL MANUAL<br>FOR THE M-VAVE FM-1</h1>'
             "<p>Unofficial firmware. Not made or supported by M-VAVE. Install at your own risk and back up your sounds first. "
             "You can always go back to the stock firmware.</p></div>")
    doc = (f'<!doctype html><html><head><meta charset="utf-8"><title>GR!MM V{VERSION} visual manual</title>'
           f'<style>{CSS.replace("%(fonts)s", FONTS.as_uri()).replace("%(ver)s", VERSION)}</style></head><body>{cover}{how}{secs}</body></html>')
    tmp = Path(tempfile.mkdtemp(prefix="grimm-vm-"))
    page = tmp / "manual.html"
    page.write_text(doc, encoding="utf-8")
    OUT.parent.mkdir(parents=True, exist_ok=True)
    cands = [os.environ.get("BROWSER", ""), r"C:\Program Files\Google\Chrome\Application\chrome.exe",
             r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", "google-chrome", "chromium"]
    exe = next((c for c in cands if c and (os.path.exists(c) or "\\" not in c)), None)
    subprocess.run([exe, "--headless=new", "--disable-gpu", "--no-pdf-header-footer", f"--print-to-pdf={OUT}",
                    f"--user-data-dir={tmp / 'profile'}", page.as_uri()], check=True, stderr=subprocess.DEVNULL)
    print("wrote", OUT)
    (ROOT / "build" / "manual").mkdir(parents=True, exist_ok=True)
    (ROOT / "build" / "manual" / "manual.html").write_text(doc, encoding="utf-8")


if __name__ == "__main__":
    main()
