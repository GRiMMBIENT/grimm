# GR!MM manual

Version 3.0 · for the M-VAVE FM-1

![GR!MM HOME screen](docs/screens/home.png)

---

## What's new in 3.0

- **Three themes:** SYSTEM 3's **THEME** switches the screens between **EYE** (GR!MM's pixel-art look, as in 2.0), **BRUTAL** (black, red and concrete) and **MINIMAL** (black and grey with one amber accent; its **GLOW** switch is SYSTEM 3's KNOB 4). Every page, the start-up screen and the header messages are drawn in all three. See [System](#11-system-hold-home).
- **LEVELS page:** HOME's fourth page puts the four tracks' LEVEL on the four knobs, each with a live meter whose colour shows the headroom (green, yellow, red). See [HOME](#2-home).
- **DRIVE is a send effect**, like GRAIN, DELAY and SPACE: a track's DRIVE send says how much of it goes into the drive, and the DRIVE page says what you hear. **Projects from 2.0 load, but DRIVE sounds different in them**: see [Effects](#9-effects-fx).
- **CLICK:** hold SEQ and press F#3 for a metronome. See [Sequencer](#7-sequencer-seq-play-rec).
- **SCALE MODE MIX / SOLO:** in SOLO every track has its own ROOT and SCALE (or none). See [Scales and chords](#5-scales-and-chords-sel).
- **Chord mode always visible:** the SEL light and HOME's **CHD** tag show which tracks are in chord mode; **chords stay whole** when other tracks' notes are fading. **VOICES FULL / NOTE TAKEN** say when the six voices run out. See [Scales and chords](#5-scales-and-chords-sel) and [Good to know](#14-good-to-know).
- **GENERATE is saved with the project**, and SAVE's third page keeps **four generative slots**. **FX LOCK** (hold FX + OCT−) keeps the FX layer open, and letting go of **FREEZE** fades the cloud out instead of cutting it. See [Slots and songs](#8-slots-and-songs-save-glo) and [Performance](#10-performance-hold-fx).
- **Song mode keeps every track running:** a pass's end and a step's REPEATS no longer put tracks back to step 1, and MODE back to SONG while playing carries on where the chain was. See [Slots and songs](#8-slots-and-songs-save-glo).
- **The eye follows you** in the EYE theme: it looks at the track whose VOLUME you turn or which you select. See [HOME](#2-home).
- **Saves without a pop,** and the **newer flash chip** (UC25HQ80) is supported next to the original. See [The basics](#1-the-basics).
- **The editor** has the song chain in its SEQUENCER section. See [The editor](#15-the-editor).
- **Nothing is lost when you update:** your sounds, slots A–D, settings, MIDI LEARN links and samples carry over, and projects from 2.0 load (mind DRIVE, above).
- **A newer FM-1 running GR!MM 1.0–2.0.2?** The normal install won't work on it: see [Installing or updating to 3.0](#installing-or-updating-to-30).

---

## What's new in 2.0

- **Two new effects** on the FX pages: **MASTER**, a stereo filter over everything (LP, HP or BP, at one of three places in the chain), and **DRIVE** (SOFT, FUZZ, CLIP or FOLD, with TONE and MIX; since GR!MM 3.0 a send effect, like GRAIN, DELAY and SPACE). See [Effects](#9-effects-fx).
- **Each track's filter** can be a low-pass, high-pass or band-pass, and can sit before or after the effect sends: MIXER 2's **TYPE** and **POS**. See [HOME](#2-home).
- **MIDI:** the **TRS jack is a MIDI input** now; **MIDI clock** in (USB or TRS) and out (USB): SYSTEM 2's **CLOCK**; MIDI CHANNEL **CH n > SEL** plays the selected track from one channel. See [System](#11-system-hold-home).
- **Faster playing:** **hold SEL + OCT+** switches the track's LATCH; **hold REC** (~1 s) clears the track's pattern; SYSTEM 3's **LATCH** decides whether a sound you load brings its own LATCH or always starts unlatched; SYSTEM 3's **VELOCITY** lets MIDI notes play as loud as they were played; SOURCE's **GLIDE** slides each note from the one before.
- **PHASE's LINE 2:** a new page after SOURCE on PHASE tracks gives the second line its own **WAVE** and **DCW**, **RING** (line 1 × line 2) and **NOISE**, as on a Casio CZ; the **PHASE ENV** page after it adds a DCW envelope and a pitch envelope to every note. See [Sounds](#3-sounds-edit).
- **VOICE choirs from real singers:** the VOICE source has a **TYPE** (SOURCE page, KNOB 3): SOLO (one voice, as in 1.0), or a choir of six singers on every note, made from recordings of real singers: GREGORIAN, NUNS or CATHEDRAL. Four choir sounds use them: GREGORIAN (set to FIFTH chords: switch chord mode on to hear parallel fifths), PLAINCHANT, CATHEDRAL CHOIR and NUNS. See [Sounds](#3-sounds-edit).
- **GENERATE:** hold FX and tap a black key to let a track play random notes of the scale by itself, in three moods (DRIFT, PULSE, STORM), each track with its own mode, octave and range, shown on the PERFORM screen. See [Performance](#10-performance-hold-fx).
- **MIXER 1 as six tiles:** LEVEL with a live meter, the DELAY, REVERB and GRAIN sends, and two new per-track sends, **TAPE** and **DRIVE**. TAPE now works per track: only the tracks whose TAPE tile is up go through the tape (0 = untouched), and its **WOW** is random tape slips instead of a steady wobble. See [HOME](#2-home).
- **Warnings:** HOME shows a red **CUT** under a track whose filter is closed and **DRY** under a track whose FX is at 0; SYSTEM 2 counts **USB REC DROPS**; the header says **CPU FULL: NOTE DROPPED** when the FM-1 has too much to play. See [HOME](#2-home) and [System](#11-system-hold-home).
- **Darker screens:** spider webs on HOME, fangs in the VOICE mouth, bats at start-up, and a live level meter on MIXER 1.
- **The editor:** new FX and SETTINGS sections, backups now hold the four samples too, and a NORMALISE switch for samples. See [The editor](#15-the-editor).
- **Cleaner and lighter:** samples uploaded with the editor no longer crackle, PHYS uses much less of the processor (at most four PHYS notes at once), and long backups, DAW loops, latched PHYS notes and the `SAVES WHEN SILENT` message all behave as they should.
- **Headroom:** every sound plays clean at LEVEL 100, chords and four tracks included. The output has 6 dB of headroom, MASTER's top quarter brings the old loudness back, and a limiter at the very end catches any peak, so nothing ever clips. SPACE and DELAY take their sends 6 dB lower (and give them back), so loud chords no longer grind inside the reverb or the echoes. Up to three quarters of MASTER everything is 6 dB quieter than before: turn MASTER further, or your amp, for the old level.
- **Nothing is lost when you update:** your sounds, slots A–D, settings, MIDI LEARN links and samples carry over, and backups from 1.0 restore.

---

## 1. The basics

![The boot screen](docs/screens/boot.png)

GR!MM has **four tracks (T1–T4)**. Each track plays one sound, has its own sequence, and goes through the shared effects. Six voices are shared by all four tracks.

**The controls you use all the time:**

| Control | What it does |
|---|---|
| **ALGORITHM** knob | Picks the track you're working on (T1–T4). Every page shows that track. |
| **PRESETS** knob | Loads the next or previous sound into the selected track. (On the sequencer pages it sets the tempo instead.) |
| **SELECT** knob | On HOME: tempo. On MIXER 1: picks the tile. On the sequencer: moves the cursor. |
| **KNOB 1–4** | The four values at the bottom of the screen, whatever page you're on. |
| **MASTER** knob | Volume. Its top quarter adds up to 6 dB more (at the very top: as loud as GR!MM 1.0); a limiter keeps the output from ever clipping. |
| **OCT− / OCT+** | Octave down / up. In save menus: back / confirm. |
| **Keys** | Play the selected track. |

**How buttons work:** tap a button to open its first page; tap it again for its next page. The header always shows where you are, e.g. `SEL > CHORD`. Many buttons also do something when **held** while you press a key or turn a knob (see [Combos](#13-combos-at-a-glance)).

**Knobs speed up:** turn slowly for fine steps, quickly to sweep the whole range.

**Saving is automatic:** when the sequencer is stopped and you haven't touched anything for 2.5 seconds, GR!MM saves your work. Switch off any time; it comes back exactly as you left it. (Writing to the flash stops the audio for a moment, so it never saves while a note sounds or while the output is louder than -60 dBFS (after all the effects): it waits until the output has been that quiet for a whole second, so the end of a reverb or a delay tail is not cut. The header says `SAVES WHEN SILENT` for 2 seconds when it starts waiting, then gets out of the way; the save still waits. With a tail that never ends (DELAY feeding back, SPACE on INF, GRAIN frozen) it would wait for ever, so the saves (the project, a sound, the settings) go ahead 60 seconds after you last touched anything. Whenever a save, a sample upload or the editor writes while something is still audible, the sound is faded out over a few milliseconds, held silent while the flash works (the header says `SAVING`) and faded back in: a short dip, no pop. Sample uploads and editor writes go ahead 10 seconds after the last note. While a computer records the FM-1 over USB, autosave waits until you have left the FM-1 alone for 60 seconds, and saves straight away when the recording stops.)

**Undo:** hold **EDIT** and press **OCT−** to undo the last edit, **OCT+** to redo it.

**At the first start** after installing, GR!MM writes its four factory samples into any sample slot that is still empty (the boot screen says `INSTALLING SAMPLES` for a few seconds). A few seconds later it does the same for any slot that holds something that cannot play, such as data left by another firmware or an upload that was cut short (the header says `SAMPLES RESTORED: 1 2`). A slot with a working sample is never touched.

### Installing or updating to 3.0

**A newer FM-1 running GR!MM 1.0–2.0.2? The normal install won't work on it. Do this instead.**

FM-1s sold since autumn 2026 have a newer flash chip (UC25HQ80). GR!MM 1.0, 2.0, 2.0.1 and 2.0.2 can't save on it and
can't install an update on it, so the Hub and the installer can't reach it.

You have one if, on GR!MM 1.0–2.0.2:

- nothing ever saves, and the header says `SAVE ERROR: RETRYING`;
- the sample slots are empty, and the editor refuses uploads;
- the installer or the Hub stops without installing anything (the installer says the FM-1 "stopped answering … nothing
  was written");
- the USB rescue (hold OCT− while switching on) shows `UNKNOWN FLASH`.

Then install GR!MM 3.0 through the FM-1's download mode. The Hub's
[FM-1 rescue page](https://thefirmwarehub.com/tools/rescue/) has step-by-step help for Windows, Mac and Linux.

1. Charge the FM-1 and connect it over USB. Never unplug it while something is being written.
2. Back up the whole flash first. M-Flasher and the Unbricker (MvaveFM1Unbricker) do this by themselves before they
   write; the Hub's rescue script doesn't, so make the backup with one of the other two.
3. Put the FM-1 into download mode: press **DOWNLOAD MODE** in M-Flasher, or use step 1 of the Rescue box on the
   [Hub](https://thefirmwarehub.com/#rescue) ("Send the FM-1 to its bootloader", in Chrome or Edge). The screen stops
   and the computer sees a USB drive called UBOOT1.00 (on a Mac: click Ignore, never initialise it).
4. Install `grimm.fwsc` from the [V3.0 release](https://github.com/GRiMMBIENT/grimm/releases/tag/v3.0) with M-Flasher
   (**Install firmware (.fwsc)**), the Unbricker (1.2.1 or later), or the Hub's rescue script (Linux only; give it the
   grimm.fwsc file).
5. Switch the FM-1 off and on.

Nothing of yours is lost: GR!MM 1.0–2.0.2 never saved anything on these units, so there is nothing to carry over.
Don't use fm1-recover for this: its releases up to 1.6.1 don't support the newer chip.

A newer FM-1 on M-VAVE's own firmware, or on another firmware that saves on the newer chip: install from the Hub as
usual. If the Hub can't install, use the steps above.

An FM-1 with the original chip: install or update as usual; your sounds, slots, settings and samples stay.

Support for the newer chip has been tested on a simulated chip, not yet on a real FM-1. If you have a newer FM-1,
please tell us how it went: [open an issue](https://github.com/GRiMMBIENT/grimm/issues).

---

## 2. HOME

The main screen: the eye, two spider webs in the top corners (dew glints on them, more the louder it plays), a candle per track (its flame follows the track's volume and what it's playing) and the four tracks along the bottom. In the EYE theme the eye looks at the track you work on: when you turn a track's VOLUME (KNOB 1, or a MIDI-learned CC for it) or select another track (ALGORITHM), its pupil glides, a step at a time, to that track's candle (T1 far left to T4 far right, a little down), stays there about 2 seconds after the last change, then goes back to its own looking about. It still blinks meanwhile, and a sleeping eye wakes up. The header shows the selected track and its sound (the factory or saved sound you loaded, by name), with the tempo and the battery level on the right.

![HOME](docs/screens/home.png)

**HOME's knobs act on the selected track:**

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| VOLUME | CUTOFF | RESONANCE | FX |

- **CUTOFF / RESONANCE:** a filter at the end of the track, for every source: a low-pass unless MIXER 2 says otherwise. Fully open = no filtering.
- **FX:** turns all five of the track's effect sends (MIXER 1's DELAY, REVERB, TAPE, GRAIN, DRIVE) up or down together. 0 = dry, 100 % = as set on MIXER 1, 200 % = twice as wet.
- **CUT and DRY:** a small red **CUT** under a track's name on HOME means its filter is closed (nothing gets through); a red **DRY** means its FX is at 0, so it gets no effects although a send is up. On MIXER 1 such a track's send tiles are dimmed and show **FX0**.
- **CHD:** a small red **CHD** under a track's name means that track's chord mode is on (each track has its own). With CUT or DRY as well, CHD is the first line and CUT or DRY sits under it.

Press **HOME** again for the mixer pages (and **HOME** once more after LEVELS to come back to HOME):

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| MIXER 1 | the tile SELECT picks | | | |
| MIXER 2 | PAN | TYPE | POS | |
| LEVELS | T1's LEVEL | T2's LEVEL | T3's LEVEL | T4's LEVEL |

![MIXER 1](docs/screens/mixer1.png)

- **MIXER 1** is six tiles for the selected track: **LEVEL**, **DELAY**, **REVERB** on top, **TAPE**, **GRAIN**, **DRIVE** below. Turn **SELECT** to move the red outline from tile to tile; **KNOB 1** sets the outlined tile (its bar and number turn red). **ALGORITHM** picks the track, as everywhere. The other knobs do nothing here.
- **LEVELS** (the fourth page, after MIXER 2): the four knobs are the four tracks' **LEVEL**, **KNOB 1** T1's to **KNOB 4** T4's, so you can balance all four at once without picking a track. The slabs are HOME's (T1..T4 and their level in %); the header says what you turned (`T3 VOL 079`). Each track's column on the screen is two halves: on the left the LEVEL you set (white; dim if the track is muted), on the right a live meter of what the track adds to the mix: its sound after its LEVEL, PAN, filter and TAPE send, with the driven sound its DRIVE send makes through the DRIVE page (not the shared GRAIN, DELAY and SPACE). The colours share the output's headroom among the four tracks: green, all four could play at this level without reaching the output limiter (below -12 dBFS); yellow, they could not all (from -12 dBFS); red, two like it would (from -6 dBFS; with MASTER at the top the limiter starts at -0.1 dBFS). It falls back smoothly when the sound stops, and it is only measured while LEVELS or MIXER 1 is on the screen. It is the same value as HOME's VOLUME and MIXER 1's LEVEL, saved with the project; a MIDI CC linked to a level, MIDI LEARN (turn a LEVELS knob, then the CC) and the editor move it and the page follows.

![LEVELS](docs/screens/levels.png)

- **LEVEL:** the bar is a live meter: it moves with the track's sound, and its top two segments turn red at the peak. The meter's colour shows the LEVEL (dim grey when low, white when full). The small notch under it marks where LEVEL is set; the number is the LEVEL setting.
- **DELAY, REVERB, GRAIN:** how much of the track goes to DELAY, SPACE and GRAIN.
- **DRIVE send:** how much of the track goes into the drive. The drive itself is the **DRIVE page** (FX): its AMOUNT, TYPE, TONE and MIX decide what is heard of everything the sends feed it, as the GRAIN, DELAY and SPACE pages do for their sends. The driven sound joins the dry mix in the middle (not panned) and isn't sent on to GRAIN, DELAY or SPACE; the track's own sound stays as it is beside it. With the DRIVE page's **AMOUNT at 0** or **MIX at 0** no drive is heard anywhere, whatever the sends; all DRIVE sends at 0 = off completely. So you can drive one track and leave the others clean by raising only its send.
- **TAPE:** how much of this track goes through the tape. **0 = untouched**: the track doesn't go through the tape at all. The tape sits first on the track, so the track's other sends (DELAY, REVERB, GRAIN, DRIVE) hear the taped sound. It uses the TAPE page's **WOW**, **SATURATION** and **TONE**; **HISS** plays while at least one track uses the tape. **WOW** is random tape slips on the track's notes: the pitch stays steady, then every few seconds the tape briefly jerks or sags off and back. The TAPE page's knob only sets how big the slips are. All TAPE tiles at 0 = the tape is off completely.
- **TYPE** (MIXER 2): the track filter is a low-pass (`LP`), high-pass (`HP`) or band-pass (`BP`). `LP` open (CUTOFF at the top) or `HP` open (CUTOFF at the bottom) means no filtering. A band-pass is gentle at RESONANCE 0 and narrows as you turn it up.
- **POS** (MIXER 2): `PRE`: the effect sends hear the filtered sound (as GR!MM 1.0). `POST`: only the track's dry sound is filtered; GRAIN, DELAY and SPACE hear it unfiltered (a dark track with a bright reverb, say).

---

## 3. Sounds: EDIT

**EDIT** opens the selected track's sound. Pages: **SOUND → SOURCE** (FM tracks have two more, see below).

### SOURCE page

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| SOURCE: VA, FM, SAMPLE, VOICE, WHEEL, PHYS, PHASE | LATCH: OFF / ON | TYPE (VOICE only): SOLO, GREGORIAN, NUNS, CATHEDRAL | GLIDE: OFF, 10 MS – 2.5 S |

- **LATCH OFF:** a note sounds while you hold the key, like a normal keyboard.
- **LATCH ON:** press once to start a note, press again to stop it. For drones. A note latched from MIDI (a DAW, a keyboard) stops with its key on the FM-1 too, and switching LATCH off stops every note of the track, wherever it came from. (After a DAW's STOP, notes it latched stay on: with LATCH ON a note-off doesn't end a note, as in GR!MM 1.0.)
- **Latched notes and the octave:** a latched note keeps its pitch when you change the octave. Its key stays lit steady while it is the note that key plays at the current octave; after OCT− or OCT+ the key plays another pitch, so its light **blinks slowly** (lit about 0.8 s, dark about 0.8 s) instead. Strike a lit or blinking key and **its own note stops** (and the light goes out), whatever the octave. A key that plays the same pitch as a latched note stops it too. The arpeggiator's list works the same. Notes from MIDI and the sequencer are lit by their pitch, as before, and never blink.
- **Hold SEL + OCT+** switches the selected track's LATCH on or off from any page, while you play. Switching it off lets go of the latched notes.
- A sound you load brings its own LATCH, as in GR!MM 1.0, unless SYSTEM 3's LATCH is set to ALWAYS OFF: then a sound you load sets the track's LATCH off. Either way, EDIT's LATCH and SEL + OCT+ work at any time.
- **GLIDE** (portamento): each new note starts at the pitch of the track's last note and slides to its own, fast at first, then easing in. The knob sets how long the slide takes, from 10 ms (a quick scoop) to about 2.5 s (a slow siren). OFF (the default, and every sound made before) jumps straight to the note, as in 1.0. It works with every source, with chords (every note of the chord slides by the same amount), the sequencer, ARP and GENERATE, and is saved with the sound.

### SOUND page: the source's four knobs

![SOUND page of a VA track](docs/screens/va.png)

| Source | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 | What it is |
|---|---|---|---|---|---|
| **VA** | WAVE | DETUNE | CUTOFF | RESONANCE | Analog-style: saw, square, supersaw |
| **FM** | PATCH | BRIGHT | DECAY | DETUNE | 6-operator FM; PATCH loads a starting point (BELL, ORGAN, SOFT PAD, REED) |
| **SAMPLE** | SLOT | START | LENGTH | REVERSE | A sample slot (1–4) played as a loop; the key sets the speed, like tape |
| **VOICE** | VOWEL | SHIFT | BUZZ | BREATH | Sung vowels; BREATH adds air and noise |
| **WHEEL** | DRAWBARS | PERC | CLICK | DRIVE | Tonewheel organ with rotary speaker |
| **PHYS** | MODEL | STRUCTURE | DAMP | BOW | Bowed and struck strings, bars, plates, membranes |
| **PHASE** | WAVE | WAVE2 | DCW | DETUNE | CZ-style phase distortion |

On PHYS, STRUCTURE and BOW change meaning with the model; the screen shows the current name.

**VOICE's TYPE** (SOURCE page, KNOB 3) turns each note into a choir of six singers. SOLO is VOICE's own synthesized voice; the choirs are made from **recordings of real singers** (single cycles of their sung vowels, like the vocal wavetables of a "vocal pad" synth), each singer a little out of tune with the others, drifting a little on its own, with a vibrato and a slow sway of their own:

| TYPE | Who sings each note |
|---|---|
| SOLO | One synthesized voice, as in GR!MM 1.0 (the default; every sound made before 2.0 is SOLO) |
| GREGORIAN | Six men (three singers, two parts each), almost no vibrato |
| NUNS | Six women (three singers, two parts each), a gentle vibrato |
| CATHEDRAL | Three men and three women an octave above them, a gentle vibrato |

On a choir, the knobs do this:

- **VOWEL** morphs between the singers' A, E, I, O and U (E, I and U made a little clearer than the recordings have them; it glides as you turn it, without steps).
- **SHIFT** spreads the singers: −12 = all in tune (unison), 0 (the middle) = as designed, +12 = twice as wide.
- **BUZZ** is the tone: low = dark and soft, high = open and bright.
- **BREATH** adds breath noise; at the very top the singing fades into a whisper.

With chord mode, every note of the chord is a choir. The men sound most natural from about F#2 to F#4, the women from about F#3 to F#5 (each singer was recorded at two pitches, men C3 and C4, women C4 and C5; further from them the vowels get boomier or thinner). A choir uses a little more of the processor than SOLO, and a little more again while VOWEL sits between two vowels.

**Reverb for the choirs** (a sound doesn't store these: set them on the FX pages and MIXER 1): SPACE **SIZE** about 10 s, **DAMP** about 47 % (a darker tail), **MIX** 79 % (as it starts), **PRE-DELAY** about 40 ms, and the track's **REVERB** on MIXER 1 at about 80 %. For a long, cathedral wash, SIZE up to 15–20 s.

The choir recordings are from **VocalSet** (Wilkins, Seetharaman, Wahl, Pardo, Northwestern University, 2018, <https://doi.org/10.5281/zenodo.1442513>), licensed under Creative Commons Attribution 4.0 (<https://creativecommons.org/licenses/by/4.0/>); GR!MM made single cycles from them (see LICENSING.md).

### PHASE's LINE 2 page

On a **PHASE** track, EDIT has one more page after SOURCE: **LINE 2**. PHASE plays two lines, like a Casio CZ: line 1 is WAVE / WAVE2 bent by DCW; line 2 joins in when DETUNE is up (a copy of line 1, DETUNE cents higher) or when this page asks for it, and here it can have a wave and a bend of its own (as the CZ's two lines). Everything on it is saved with the sound (and with the project); every sound made before has it all off, so it sounds as it did.

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| WAVE: SAME, SAW, SQR, PLS, DSIN, SPLS, RSAW, RTRI, RTRP | DCW: SAME, 1–100 % | RING: OFF / ON | NOISE: OFF / ON |

- **WAVE:** line 2's wave. SAME (the default) plays line 1's (with WAVE2 every other cycle, as before); any other wave plays that one every cycle, mixed with line 1. It brings line 2 in by itself, at line 1's pitch unless DETUNE is up: a SAW over a DSIN, an RTRI over a SQR…
- **DCW:** line 2's bend. SAME (the default) follows line 1's DCW; any other value bends line 2 that much, so one line can stay soft while the other bites. It also brings line 2 in by itself.

- **RING:** line 1 × line 2 (ring modulation, as the CZ's) instead of the two mixed: metallic, bell-like, clangorous. Try it with DETUNE up: the further apart the two lines, the stranger.
- **NOISE:** noise roughens line 2 (as the CZ's noise modulation): breathy, gritty, for winds, ghosts and broken radios. It brings line 2 in by itself; with RING too, the noise rings against line 1.

### PHASE's PHASE ENV page

After LINE 2 comes **PHASE ENV**: two envelopes that every PHASE note plays by itself. Each one jumps at the start of the note and then decays back, as fast or as slow as its DECAY says. With both at OFF (the default, and every sound made before) PHASE sounds as it did.

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| DCW ENV: OFF, 1–100 % | DCW DECAY: 10 MS – 9.7 S | PITCH ENV: −64 … +63 ST (OFF at 0) | PITCH DECAY: 10 MS – 9.7 S |

- **DCW ENV:** how much brighter each note starts: the bend jumps up by this much (on top of DCW, and of LINE 2's own DCW) and falls back over **DCW DECAY**. Short: a pluck, a bell's strike; long: a slow sweep that closes as the note sounds.
- **PITCH ENV:** each note starts this many semitones away (+ above, − below) and slides back over **PITCH DECAY**. A few semitones and a short decay: a blip, a zap, a kick; an octave or two and a long one: a falling siren.
- The screen draws both: DCW on the left (up from the floor), PITCH on the right (up or down from the middle), over about a second.

| PHYS MODEL | What it is | STRUCTURE | DAMP | BOW |
|---|---|---|---|---|
| MODAL | a bar, bell or plate: a set of resonating modes | harmonic (bar) → inharmonic (bell, metal) | how long it rings: low = short, high = long | 0: struck; up: excited by a stream of tiny random strikes, so it keeps sounding |
| STRING | a plucked string (Karplus-Strong) | a buzzy bridge → a stiff string (its overtones pulled out of tune) | as MODAL | 0: plucked; up: excited by noise, so it keeps sounding |
| MEMBRANE | a struck drum head | HARM: an ideal head → a tuned (tabla-like) one | as MODAL | BEND: the pitch drop after the strike (no bowing) |
| SYMPATH | a plucked string with three strings ringing along | CHORD of the sympathetic strings | as MODAL | BUZZ: a buzzing bridge (no bowing) |

PHYS's "bow" is not a smooth violin bow: it keeps the model sounding with many tiny random hits (MODAL) or noise (STRING). With DAMP low each hit dies at once and you hear a stream of little plucks; turn **DAMP up** (long ring) for a smooth, sustained, swelling tone. MEMBRANE and SYMPATH can't be bowed: on them the fourth knob is BEND and BUZZ. A bowed STRING with STRUCTURE high can sound unsteady and break up while you hold it: that is the string model itself (GR!MM 1.0 sounds the same).

The four sample slots come with GR!MM's factory samples: **1 URCHIN, 2 LEAVE, 3 NIKOLAI, 4 M-SOFT**. Replace them with your own from the [editor](#15-the-editor) (see also [Good to know](#14-good-to-know)).

### FM editor (FM tracks only)

On an FM track, EDIT steps **SOUND → FM ALGO → FM OP → SOURCE**.

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| FM ALGO | ALGO (1–32) | FEEDBACK | OP (picks operator 1–6) | FINE (that operator) |
| FM OP | RATIO | LEVEL | ATTACK | DECAY |

| FM ALGO | FM OP |
|---|---|
| ![FM ALGO](docs/screens/fm-algo.png) | ![FM OP](docs/screens/fm-op.png) |

The screen draws how the six operators are wired: carriers (the ones you hear) outlined in colour, modulators dark, the selected operator lit. Pick an operator with OP, then shape it on the next page. Turning PATCH on the SOUND page loads a fresh starting point over your edits (undo brings them back).

---

## 4. ENV and LFO

**ENV** (per track): how each note starts and ends.

![ENV](docs/screens/env.png)

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| ATTACK (1 ms – 10 s) | DECAY (10 ms – 10 s) | SUSTAIN | RELEASE (10 ms – 20 s) |

**LFO** (per track): slow movement. It runs all the time and never restarts with a note, so drones keep breathing.

![LFO](docs/screens/lfo.png)

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| RATE (60 s per cycle – 20 Hz) | DEPTH (0 = off) | DESTINATION | SHAPE |

- **Destinations:** PITCH, VOLUME, PAN, the source's four knobs (by name), REV SEND, GRAIN SEND, the track filter's CUTOFF
- **Shapes:** SINE, TRIANGLE, SAW UP, SAW DOWN, SQUARE, RANDOM (stepped), DRIFT (slow uneven wander)

---

## 5. Scales and chords: SEL

**SEL** opens **SCALE → CHORD**. **Hold SEL** (and let go) to switch **chord mode** on or off for the selected track.

The **SEL light** shows the chord mode of the selected track, on every page: **lit and steady** = chord mode on, **a slow blink** (lit about 0.8 s, dark about 0.8 s) = the SCALE or CHORD page is open and chord mode is off, **dark** = neither. Change tracks (ALGORITHM) and it follows. On HOME every track with chord mode on shows **CHD** under its name.

| SCALE | CHORD |
|---|---|
| ![SEL > SCALE](docs/screens/scale.png) | ![SEL > CHORD](docs/screens/chord.png) |

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| SCALE | ROOT (C–B) | SCALE | | MODE (MIX / SOLO) |
| CHORD | CHORD TYPE | VOICING | | |

- **SCALE** (shared by all tracks in MIX, see MODE): OFF, NATURAL MINOR, MAJOR, DORIAN, PHRYGIAN, LYDIAN, MIXOLYDIAN, LOCRIAN, HARMONIC MINOR, PHRYGIAN DOMINANT, HUNGARIAN MINOR, DOUBLE HARMONIC, MINOR PENTATONIC, MAJOR PENTATONIC. With a scale set, every key snaps to the nearest note in it.
- **MODE** (one setting for the whole project, SCALE page KNOB 4): **MIX** (the default) = every track follows the shared ROOT and SCALE, as above. **SOLO** = every track has its own ROOT and SCALE: with a track selected, KNOB 1 and KNOB 2 show and set *that track's* own (the header reads **SCALE SOLO**). Everything that follows the scale follows the track's own: its keys, MIDI notes, recorded steps, GENERATE, GRID's NOTE knob, SEQ's RANDOM and MUTATE, and the SCALE chord type and the chord steps. The first time you switch to SOLO, every track that has no scale of its own yet gets a copy of the shared one, so nothing changes key; a track that already has its own keeps it, and the own scales are kept (but ignored) in MIX, so MIX → SOLO → MIX → SOLO loses nothing. Each track's own scale is saved with the project, the slots and undo like its chord type; MODE and the shared ROOT and SCALE are saved with the project only, never in a slot. A MIDI-learned ROOT or SCALE knob acts on what KNOB 1 and KNOB 2 show for its track. Projects from before load in MIX, with no own scales.
- **A track free of the scale:** in SOLO, give that track its own SCALE **OFF** and switch its chord mode off. Its keys, MIDI notes, recorded steps and GENERATE then play exactly the notes they are, and GRID's NOTE knob and SEQ's MUTATE move it by semitones; the other tracks keep their scales.
- **CHORD TYPE** (per track): SCALE (the scale's own chord on that note, always in key), MIN, MAJ, SUS2, SUS4, FIFTH, MIN7, MAJ7, DIM, ADD9, CLUSTER
- **VOICING:** CLOSE, OPEN, SPREAD, +OCT, DROP

With chord mode on, one key plays the whole chord. Big chords use more of the six voices; close voicings leave the most room.

---

## 6. Arpeggiator: ARP

**ARP** opens the page; **hold ARP** to switch it on or off for the selected track.

![ARP](docs/screens/arp.png)

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| MODE | RATE | OCTAVES (1–4) | GATE |

- **Modes:** UP, DOWN, UP-DOWN, RANDOM, AS PLAYED, CHORD
- **Rates:** 1/1 to 1/32, plus triplets
- It plays the keys you hold (with chord mode: whole chords). With **LATCH ON** it keeps running after you let go; press a key again to take it out.
- It follows the sequencer's clock when playing, otherwise the tempo.

---

## 7. Sequencer: SEQ, PLAY, REC

Every track has its own 64-step pattern. All four play together on one tempo.

![The 64-step grid](docs/screens/seq.png)

**SEQ** opens **GRID → PATTERN SETTINGS**. **PLAY/STOP** starts and stops. **REC** records.

**GRID** (the selected step):

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| NOTE (all the way down = OFF) | CHANCE | RATCHET (1–4 hits) | LENGTH (in steps) |

**PATTERN SETTINGS:**

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| STEPS (1–64) | DIVISION | SWING | PLAY MODE (FORWARD, BACKWARD, PINGPONG, RANDOM) |

**On the sequencer pages:**
- **SELECT** moves the cursor; **hold SEQ + turn SELECT** changes the pattern length.
- **PRESETS** sets the tempo (BPM shows in the panel on the right).

**Recording:**
- **Stopped + REC:** each key writes its note into the selected step and moves on.
- **Playing + REC:** what you play lands on the nearest step.
- With chord mode on, recorded steps keep their chord (shown in colour).
- **Hold REC** (about 1 second) clears the selected track's pattern; the screen says `T1 CLEARED`. REC stays as it was before you pressed it, so you can clear and keep recording. EDIT + OCT− brings the pattern back. A short press of REC works as always. (On the SONG page REC only arms song recording.)

**Step locks:** on the sequencer pages, **hold SEL** and the four knobs become the track's sound knobs. Turn one to lock that value to the selected step (a small mark appears). **Hold SEL + OCT−** clears the step's locks.

**Tools: hold SEQ + a white key** (selected track, all undoable):

| F3 | G3 | A3 | B3 | C4 | D4 | E4 | F4 |
|---|---|---|---|---|---|---|---|
| CLEAR | RANDOM | SHIFT ← | SHIFT → | COPY | PASTE | DOUBLE | MUTATE |

**Metronome: hold SEQ + F#3** switches CLICK on or off (the screen says `CLICK ON` or `CLICK OFF`; F#3 lights while you hold SEQ if CLICK is on). While CLICK is on and the sequencer plays, the F#3 key also flashes with every click (a short flash a beat, a longer one on beat 1); if a note is lighting F#3 (held, latched, or played by the sequencer or arpeggiator on the selected track), its steady light wins and the flash is not shown. With CLICK on, whenever the sequencer plays (REC on or off) you hear a short click on every beat, and a higher, louder one on beat 1 of the bar. It follows the tempo and an external MIDI clock, and there is no count-in. The click is not a track: it uses none of the six voices, is never recorded into a pattern, and goes to the normal output and the USB audio, under the MASTER knob. CLICK is not saved: it is always off when you switch the FM-1 on.

---

## 8. Slots and songs: SAVE, GLO

### Slots A–D

A slot holds the four tracks' sounds, sequences and mix. Tempo and effects are shared, and so is GENERATE: a slot does not keep it (see [the GENERATE page](#generate-slots-save--generate-page)): recalling a slot leaves every track's GENERATE as it is.

- **Hold SAVE + C4, D4, E4 or F4:** save into A, B, C or D. If the slot is already used, press the key again within 3 seconds to overwrite.
- **Hold SAVE + F3, G3, A3 or B3:** recall A, B, C or D. While playing, it switches on the next bar. Keys light up for slots that are in use. Recalling a slot (this, PROJECTS' LOAD, a song step) leaves GENERATE as it is.
- **SAVE → PROJECTS page:** SLOT (A–D) and ACTION (LOAD, SAVE, ERASE, NEW), confirmed with **OCT+**. NEW gives you empty tracks and patterns, and also puts the mixer back to its defaults and switches GENERATE off on every track (DRIFT, OCTAVE 0, RANGE 2 OCT).
- **A slot saved while the sequencer plays or a track generates** is in the FM-1 at once (recalling it works) but cannot be written to the flash until the sequencer stops and every voice has fallen silent. The header says so (`A: SAVES WHEN SILENT`, `A: SAVES ON STOP`) and keeps saying `SAVING WHEN SILENT` or `SAVING ON STOP` until the flash has it; switching slots meanwhile loses nothing. A track that generates all the time (STORM, a drone) keeps it waiting: switch GENERATE off, or stop the sequencer, to let it be written. Until it is written, a power-off loses it.

### GENERATE slots: SAVE → GENERATE page

SAVE's third page (after SOUNDS and PROJECTS: tap SAVE three times) keeps **four generative slots, A–D**. Each holds the four tracks' GENERATE and nothing else: which tracks generate, and each track's MODE, OCTAVE and RANGE. It is laid out and used like PROJECTS: **KNOB 1** SLOT (A–D), **KNOB 4** ACTION (LOAD, SAVE, ERASE), **OCT+** confirms, **OCT−** backs out. The slots show which tracks each switches on (`T1 T3`, `ALL OFF`) or `EMPTY`.

![SAVE > GENERATE](docs/screens/save-generate.png)

- **SAVE** writes at once, also while tracks generate and the sequencer plays: no waiting for silence. The sound dips for about 50 ms (it fades out and back in around the flash write, as every save does while something sounds). A used slot asks again first, like PROJECTS: `AGAIN: OVERWRITE GEN A`, press OCT+ again within 3 seconds. The header says `GEN A SAVED`.
- **LOAD** applies at once: a track the slot switches on starts generating as if you had switched it on; a track it switches off stops, and its own pattern is heard again. `GEN B LOADED`. An empty slot says `GEN C EMPTY` and changes nothing.
- **ERASE** empties the slot (`GEN A ERASED`).
- The slots are kept with the settings (they survive power-off and firmware updates; they are not part of the editor's backups). They are separate from the project slots A–D: recalling a project slot never touches GENERATE, and loading a generative slot never touches the project.

### Your own sounds

![SAVE > SOUNDS](docs/screens/save.png)

**SAVE → SOUNDS page:** 64 slots for your own sounds (source, its knobs, FM patch, ENV, LFO, latch, chord settings).

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| SLOT | CATEGORY | TYPE (filters by source) | ACTION: LOAD / SAVE / CLEAR |

Confirm with **OCT+**, back out with **OCT−**. Saved sounds appear in PRESETS after the factory sounds of their category. Factory sounds can't be overwritten.

A saved sound is called by its category and number (`PAD 03`), or by the name you give it in the [editor](#15-the-editor) (up to 10 characters), on this page, in PRESETS and in HOME's header. Saving over a named sound on the FM-1 keeps its name; a sound saved into an empty slot has none until you name it.

### Song mode: GLO

![SONG](docs/screens/song.png)

**GLO** opens the **SONG** page: a chain of up to 16 steps, each a slot and how many times it plays.

| KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|
| SECTION (chain step) | PATTERN (A–D / END) | REPEATS (1–16) | MODE |

- **MODE OFF:** PLAY loops the current slot (normal).
- **MODE OFF while a song plays:** the slot plays on and the chain waits where it was (the step, its passes left, how far into the pass). **MODE back to SONG or SONG LOOP** while it still plays: the chain carries on from there, the same step with the same passes left, and moves on at the next pass end; the time spent in OFF is not counted. If you recalled another slot meanwhile, the chain resumes at its step anyway. If you stopped (STOP) meanwhile, the chain is gone: PLAY with MODE on starts it from step 1.
- **MODE SONG:** PLAY runs the chain once, then stops.
- **MODE SONG LOOP:** the chain repeats.
- **A pass and REPEATS:** a pass is as long as the slot's longest pattern (its STEPS times its DIVISION). The song only counts passes, to know when the next chain step is due; it never restarts a track. **Every track runs free**: its position goes back to step 1 only by its own wrap at its own length (or when you press PLAY, or a MIDI START arrives). Tracks with different DIVISIONS or lengths (T1 at 1/16 and T3 at 1/8T, 64 steps each, say) each repeat on their own, through a pass's end and a step's REPEATS alike.
- **At the next chain step** (and when you recall a slot while playing) the new slot's patterns come in at the bar and each track keeps its place, wrapped into its new length if that is shorter: nothing starts over. A step in the middle of a pattern carries on in the new slot's pattern at the same step. Only PLAY starts the first chain step from step 1.
- While a song mode is on, the header shows `SONG` on every page.
- **Record a song:** on the SONG page press **REC**, then **PLAY**, and switch slots with hold SAVE + F3–B3. The order you play is written into the chain. STOP ends it.

**Mute and solo: hold GLO + a white key.** F3–B3 mute T1–T4, C4–F4 solo T1–T4.

---

## 9. Effects: FX

![FX > TAPE](docs/screens/tape.png)

**FX** steps through **TAPE → GRAIN → DELAY → SPACE → MASTER → DRIVE**. Tracks feed GRAIN, DELAY, SPACE and DRIVE through their sends (MIXER 1, or FX on HOME), and MIXER 1's TAPE tile sends a track through the tape (see [HOME](#2-home)). The tape works per track, first on the track; MASTER acts on the whole mix.

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| TAPE | WOW (random slips) | SATURATION | TONE | HISS |
| GRAIN | SIZE | DENSITY | SCATTER | MIX |
| DELAY | TIME | FEEDBACK | WEAR | MIX |
| SPACE | SIZE (to ~32 s, then INF) | DAMP | MIX | PRE-DELAY |
| MASTER | CUTOFF | RESONANCE | TYPE (LP / HP / BP) | POSITION (PRE FX / POST REVERB / END) |
| DRIVE | AMOUNT | TYPE (SOFT / FUZZ / CLIP / FOLD) | TONE | MIX |

GRAIN and DELAY both pour into SPACE. The TAPE page sets the tape; each track's TAPE tile on MIXER 1 sets how much of that track goes through it (0 = untouched), so with every TAPE tile at 0 the tape is off completely.

- **MASTER** filters everything, in stereo. **POSITION** says where: `PRE FX` filters the tracks' dry mix, with the driven sound, before the effects return (the reverb and echoes stay bright), `POST REVERB` filters the tracks and the effects together, `END` filters the very end, after the PERFORM tricks. `LP` with CUTOFF at the top or `HP` at the bottom switches it off completely.
- **DRIVE** is a send effect, like GRAIN, DELAY and SPACE: each track's DRIVE send (MIXER 1) says how much of it goes into the drive, and this page says what is heard of it; the dry track stays beside it. **AMOUNT** is how hard (**0 = no drive heard anywhere**, whatever the sends), **TYPE** the character: `SOFT` (warm saturation), `FUZZ` (lopsided, buzzy), `CLIP` (hard), `FOLD` (a wavefolder: the harder you drive it, the more it folds back into new overtones). All four are about equally loud at the same AMOUNT, so switching TYPE doesn't jump in volume, and turning AMOUNT all the way up makes it at most ~6 dB louder. **TONE** darkens it (`OPEN` at the top), **MIX** is how much of the driven sound returns to the mix (0 = none heard). The output limiter at the very end keeps even the loudest settings from clipping. The page's picture says which tracks are driven, or why nothing is (AMOUNT 0, MIX 0, no send up).
  - *Projects saved before GR!MM 3.0 load as they are, but DRIVE sounds different in them:* a DRIVE page above 0 with all sends at 0 used to drive the whole mix and is now silent until a send goes up; sends up with the page's AMOUNT at 0 used to be driven by a fixed amount and are now silent; with both up the sends are driven by the page's AMOUNT; MIX is now the return level, not a wet/dry blend of the whole mix.
![FX > DRIVE](docs/screens/drive.png)

- MASTER and DRIVE belong to the project (saved with it, like the other effects); TYPE and POS belong to each track.

---

## 10. Performance: hold FX

![PERFORM](docs/screens/perform.png)

**Hold FX** for a moment and the PERFORM screen appears. Each trick lasts only while you hold its key; the sequencer keeps running underneath, and you land back in time when you let go.

| F3 | G3 | A3 | B3 | C4 | D4 | E4 | F4 |
|---|---|---|---|---|---|---|---|
| FREEZE | REV THROW | ECHO THROW | TAPE STOP | REVERSE | FILTER DOWN | FILTER UP | STUTTER |

FREEZE is the exception: tap it to hold the grain cloud, tap again to release. The release does not cut the cloud: it fades out over about 0.8 seconds, and what it has put into SPACE rings on by SPACE's own settings (SIZE, DAMP, MIX); with SPACE at MIX 0 it simply fades away. GRAIN takes the live sound again once the fade is over; tap FREEZE again within the fade and the cloud comes back. (GRAIN's cloud goes to the output and to SPACE; DELAY has only what the tracks' DLY sends give it.)

### FX LOCK: hold FX + OCT−

To use the FX layer without holding FX: **hold FX and press OCT−**. The layer stays open after you let go of FX: every key does what it does with FX held (the tricks on the white keys, GENERATE and FREEZE, below), the PERFORM screen opens and stays, and the **FX light blinks slowly** while it is locked. Meanwhile:

- The keys play no notes (the ones with no FX function do nothing), and **OCT−** and **OCT+** do nothing (a second FX + OCT− changes nothing).
- The other buttons work as ever (you can open other pages, set knobs and still use the FX keys; tapping FX goes through the FX pages). Holding FX works exactly as before.
- **HOME** unlocks it and takes you to the HOME page; the tricks switch off.
- The lock is never saved: after power-on it is off.

### GENERATE: hold FX + a black key

A track can play by itself: random notes of the **SCALE** (with chord mode on: random chords, the track's chord on each), on the tempo (or the MIDI clock it follows, SYSTEM 2's CLOCK), whether the sequencer plays or not. It rests now and then and varies its note lengths, so it breathes, and every note gets a volume and an attack of its own. Each track has its own **MODE**, **OCTAVE** and **RANGE**.

| Hold FX + | F#3 | G#3 | A#3 | C#4 | D#4 | F#4 | G#4 | A#4 |
|---|---|---|---|---|---|---|---|---|
| | T1 | T2 | T3 | T4 | MODE | OCTAVE − | OCTAVE + | RANGE |

- **A track's key (F#3, G#3, A#3, C#4), tapped:** GENERATE on or off for that track. It switches when you let the key go, and only if you pressed no other key while holding it.
- **D#4, F#4, G#4, A#4 with a track's key held:** that track's MODE, OCTAVE or RANGE only (its on/off stays as it is). **Alone** (no track's key held): all four tracks together, all set to the same value (the next one after T1's).
- **MODE** steps through **DRIFT → PULSE → STORM**:
  - **DRIFT:** few notes, long (2–8 beats), soft, slow attacks: ambient.
  - **PULSE:** a melody on eighths, mostly on the beat, walking the scale in small steps: steadier.
  - **STORM:** dense, short sixteenths, the volume swinging wildly.
- **OCTAVE** (−3 … +3) is the generator's own, separate from the keyboard's OCT: at 0 its notes start at C3. **RANGE** (1, 2 or 3 OCT) is how far up from there it may play: OCTAVE 0 with RANGE 2 plays C3–B4.
- Every note stays in the SCALE and in the range. A chord's notes that would go past the range are folded back into it by whole octaves (they stay in the scale and the chord stays the same chord, voiced closer); two notes landing on the same pitch sound once.
- The header shows what changed for a moment: `T1 GENERATE PULSE`, `T1 GENERATE OFF`, `T2 PULSE`, `T1 OCT -1`, `ALL RANGE 2 OCT`.
- **The PERFORM screen** (FX held) shows a tile for each track under the tricks: lit while it generates, its MODE, its range (`C3-B4`), and a small square that flashes each time it plays a note.
- While FX is held, the eight black keys glow and the keys of the tracks that generate are lit.
- **The pattern:** while a track generates, its own pattern is not heard; it keeps running silently underneath, so when you switch GENERATE off it comes back in time, exactly as it was. GENERATE never writes into it.
- It plays the track's own sound through its own voices, like your keys: it never takes another track's voices (a full track skips a note). Mute and solo (GLO) work on it as usual.
- **Two or more tracks generating:** they share the six voices fairly. Each generating track gets an equal share of the voices the other tracks' keys, sequence and arp leave free (with all four generating: 2, 2, 1 and 1 voices for T1–T4), and a new note replaces that track's own oldest note (its fading tail) instead of cutting another track's. With chord mode on, a track plays as many of the chord's notes as its share holds, the root first. Keys, the sequencer and the arp keep the usual voice rules.
- **On a SAMPLE track** its notes can be much longer: from the mode's shortest up to the whole sample loop (the SOUND page's LENGTH), so you hear a sample play out instead of only its start. Other sources keep the mode's note lengths.
- **Saved with the project:** each track's GENERATE (on or off, MODE, OCTAVE, RANGE) is kept by the autosave with the rest of the project, so at the next power-on GENERATE is as you left it: a track that was generating starts generating by itself when the FM-1 starts (on the tempo, as if you had switched it on). NEW, and projects saved before this, give all off, every track DRIFT, OCTAVE 0, RANGE 2 OCT. EDIT + OCT− undoes it with the other project settings. The autosave waits for every voice to fall silent, so with a track that generates all the time it may not happen: to keep a setup that is always sounding, save it into a generative slot (SAVE → GENERATE), which writes at once. Slots A–D do not keep it.
- **FX LOCK** (above): hold FX + OCT− and the black keys, the white keys and FREEZE work without holding FX.

---

## 11. System: hold HOME

**Hold HOME** opens **SYSTEM**; press HOME again for **SYSTEM 2**, again for **SYSTEM 3**, and again to go back to SYSTEM. These are settings for the device, not the project.

| SYSTEM | SYSTEM 2 | SYSTEM 3 |
|---|---|---|
| ![SYSTEM](docs/screens/system.png) | ![SYSTEM 2](docs/screens/system2.png) | ![SYSTEM 3](docs/screens/system3.png) |

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| SYSTEM | COLOUR (red, amber, teal, violet) | MIDI CHANNEL | TUNE (±50 cents) | SCREEN OFF |
| SYSTEM 2 | MIDI LEARN | SEQ MIDI OUT | SAMPLES | CLOCK |
| SYSTEM 3 | LATCH | VELOCITY | THEME | – |

- **MIDI CHANNEL:** `1-4` puts T1–T4 on channels 1–4 (or start higher, up to `13-16`); `ALL > SEL` sends every channel to the selected track; `CH 1 > SEL` … `CH 16 > SEL` sends only that channel to the selected track and ignores the others (notes and CCs). The same for USB and the TRS jack.
- **SCREEN OFF:** the screen goes dark after the chosen time; the music keeps going. Your first touch only wakes it.
- **MIDI LEARN:** set LEARN, turn any knob on the FM-1, then move a knob on your controller. Up to 32 links. CLEAR ALL removes them (confirm with OCT+).
- **SEQ MIDI OUT:** sends the sequencer's and arp's notes out over USB on each track's channel.
- **SAMPLES:** turn it to RESTORE and press **OCT+** to write the four factory samples back into all four sample slots (a few seconds; stop the sequencer and let the sound die out first). **OCT−** keeps your samples.
- **CLOCK:** where the tempo comes from.
  - `INT`: the FM-1's own tempo (SELECT on HOME, PRESETS on the sequencer pages).
  - `INT+OUT` (`I+OUT` on the knob): the same, and the FM-1 sends MIDI clock over USB: 24 pulses a beat (also while stopped), START when you press PLAY (it starts on the next pulse), STOP when it stops. Set your DAW to follow it. The pulses are timed to the microsecond, and when you change the tempo they glide to the new one over about two beats, so the DAW follows smoothly. While the FM-1 saves your work (a couple of seconds after you stop touching it, only while stopped) the clock pauses for a moment (about 50 ms), so a following DAW may show a brief wobble then.
  - `USB` or `TRS`: the FM-1 follows the MIDI clock coming in over USB or the TRS jack. START plays from step 1, CONTINUE carries on where STOP left it, STOP stops; PLAY and STOP on the FM-1 still work (PLAY starts on the next pulse). HOME shows `EXT` and the tempo it measures; SELECT and PRESETS don't change the tempo meanwhile. The arp, song mode and slots changed "at the next bar" all follow the clock. If the clock stops for half a second, the FM-1 carries on at its own tempo.
- SYSTEM 2 also shows the voices in use (**VOICES 4/6**; it lists four MIDI LEARN links, then "+N MORE"), the processor load (CPU NOW / PEAK) and **USB REC DROPS**: how many gaps there have been in the audio sent over USB while a computer records the FM-1. Stopping or pausing the DAW also adds to it. OCT− + OCT+ together resets both.
- **LATCH** (SYSTEM 3): what loading a sound does to a track's LATCH.
  - `FROM SOUND` (`SOUND` on the knob; the default, as GR!MM 1.0): the sound brings the LATCH it was saved with.
  - `ALWAYS OFF` (`OFF` on the knob): loading a sound sets the track's LATCH off (latched notes stop), so every sound starts unlatched, whatever was saved in it. You can still latch it by hand any time, with EDIT's LATCH or **SEL + OCT+**.
  - Projects and slots A–D keep the LATCH they were saved with, and a NEW project's tracks start unlatched.
- **VELOCITY** (SYSTEM 3): `OFF` (as GR!MM 1.0): every note at full volume. `ON`: a MIDI note (USB or the TRS jack) plays as loud as it was played (soft notes much quieter). The FM-1's own keys, the sequencer and GENERATE stay at full volume either way, and so do notes the arpeggiator plays.
- **THEME** (SYSTEM 3, GR!MM 3.0): how the screens look. `EYE` is GR!MM's own pixel-art look (as in 2.0). `BRUTAL` is black, red and concrete with hard edges: the header is a grey bar with the name of the button you pressed as a small black chip, the page's title, the battery at the right end, and a red tag (the track, the tempo or the version); the knob blocks are concrete with a thin bar showing how far each knob is turned, and the knob you turned last is black with a red frame; a message (CHORD ON, VOICES FULL ...) turns the whole header red for a moment. In BRUTAL, HOME shows the four tracks as tiles (the selected one black with a red frame; CHD, CUT, DRY and MUTE as small chips) and its knob blocks are VOLUME, CUTOFF, RESONANCE and FX of the selected track. Every other page is drawn the BRUTAL way too, from the same live values as in EYE: pages of tiles (SOURCE, PERFORM, MIXER 2, LEVELS, SOUNDS, PROJECTS, PATTERN, SONG, SYSTEM 3) are concrete tiles with the selected one black with a red frame; the sound pages (the waves, envelopes, LFO with its red dot, the effects' curves and bars, the FM algorithm blocks, the sample, the vowels, the drawbars, the physical model) are thick black lines and blocks on concrete with red for what is set or playing; SCALE and CHORD are a keyboard, ARP bars, SYSTEM and SYSTEM 2 rows. MIXER 1 and SEQ GRID keep exactly EYE's layout (the sequencer's grid has the look of the Baudgirl V93): the same tiles, segments, cells, playhead, marks and legend, only in BRUTAL's colours (concrete, black, red) and fonts. `MINIMAL` is black with greys and one amber accent, thin 1 px lines and only Terminus text: the header is the page's name and a tag over a thin rule, the knob row has thin dividers, each knob's label dim and its value bold with a thin bar under it, the knob you turned last amber with an amber underline; HOME is four rows (T1 .. T4: the source, CHD / CUT / DRY, the level as a bar and in %, MUTE, and under it the first 16 steps of the pattern, the one playing light). Every other page is drawn the MINIMAL way from the same live values: tiles are dark with the selected one a little lighter and an amber underline; waves, envelopes and curves are thin light lines (the second one grey), the echoes and the reverb thin stems, the tape's reels hollow, the FM algorithm's operators dark blocks on 1 px lines, the drawbars thin rails with small handles, SCALE and CHORD a keyboard of dark keys, ARP caps on thin stems, SYSTEM and SYSTEM 2 rows. MIXER 1 and SEQ GRID keep exactly EYE's layout, only in MINIMAL's colours and fonts. **GLOW** (SYSTEM 3, KNOB 4, there only in MINIMAL) puts a dimmer halo 1 px round the light lines and text (and the lit dots of the boot); dark or black ink, such as black text on an amber bar, never glows. The page logic is the same in every theme, only the drawing differs. The theme is saved with the settings and is already in force at the start-up screen (EYE's is the eye, the bats and the drips; MINIMAL's is a field of faint dots (every 8 px) that fades in from the middle, a ripple runs out over it, the dots along an eye's outline light up one by one (the iris amber) and the eye becomes a thin outline that opens, trembles, looks round and blinks exactly as EYE's does, then GR!MM fades in under it, a thin line draws out below it, the version line (just V3.0: in MINIMAL the SYSTEM pages' header carries the build's whole stamp, like 3.0-d1234) fades in, the eye shuts, the dots fade out from the edges inward, and a clean cut to HOME; the dots run at 30 frames a second, the ripple crosses the field in about 0.8 s; BRUTAL's is a concrete door: two slabs slam shut with a red seam between them, the same eye opens in the seam, looks around and blinks, GR!MM is stamped on the door, and the door slides open on HOME. All last 5.6 seconds.).

**The three themes**, HOME and LEVELS in each:

| EYE | BRUTAL | MINIMAL |
|---|---|---|
| ![HOME in EYE](docs/screens/theme-eye-home.png) | ![HOME in BRUTAL](docs/screens/theme-brutal-home.png) | ![HOME in MINIMAL](docs/screens/theme-minimal-home.png) |
| ![LEVELS in EYE](docs/screens/theme-eye-levels.png) | ![LEVELS in BRUTAL](docs/screens/theme-brutal-levels.png) | ![LEVELS in MINIMAL](docs/screens/theme-minimal-levels.png) |

---

## 12. Factory sounds

Turn **PRESETS** to step through them by category, then your own.

| Category | Sounds |
|---|---|
| PAD | Crypt Pad, Ash Veil, Frozen Hall, Last Light, Moss, Black Velvet |
| DRONE | Monk Drone, Abyss, Iron Lung, Tomb Hum, Static Prayer, Deep Well |
| BELL | Iron Bell, Funeral Chime, Rust Gong, Glass Harp, Bowed Bell, Shrine |
| VOICE | Choir of Ghosts, Monks, Whisper Chorus, Vigil, Hollow Hymn, Gregorian, Plainchant, Cathedral Choir, Nuns |
| ORGAN | Funeral Organ, Chapel |
| KEYS | Dead Harpsichord, Music Box, Cathedral Keys, Bone Piano, Wraith, Lantern, Spider Pluck, Lute, Candle |
| OTHER | Haunted Strings, Dungeon Brass, War Horn, Cello Grave, Sorrow Strings |
| TEXTURE | Wind Thru Stone |

---

## 13. Combos at a glance

| Hold | + | Does |
|---|---|---|
| EDIT | OCT− / OCT+ | Undo / redo |
| SAVE (tap, three times) | OCT+ / OCT− | The GENERATE page (the third of SAVE's pages): SLOT, ACTION (LOAD, SAVE, ERASE), OCT+ confirms, OCT− backs out |
| FX | OCT− | FX LOCK: the FX layer stays open without holding FX (the FX light blinks slowly; the keys play no notes); HOME unlocks and opens HOME |
| FX | white keys F3–F4 | Performance tricks (FREEZE … STUTTER) |
| FX | black key F#3 / G#3 / A#3 / C#4, tapped | GENERATE on/off for T1 / T2 / T3 / T4 (on letting go) |
| FX | a track's black key held + D#4 | That track's GENERATE MODE: DRIFT → PULSE → STORM |
| FX | a track's black key held + F#4 / G#4 | That track's GENERATE OCTAVE down / up |
| FX | a track's black key held + A#4 | That track's GENERATE RANGE: 1 → 2 → 3 OCT |
| FX | D#4 / F#4 / G#4 / A#4 alone | The same for all four tracks |
| SEL | (alone, let go) | Chord mode on/off |
| SEL | a knob (sequencer pages) | Lock that value to the selected step |
| SEL | OCT− (sequencer pages) | Clear the step's locks |
| SEL | OCT+ | The selected track's LATCH on/off |
| SEQ | white keys F3–F4 | Sequencer tools |
| SEQ | F#3 | CLICK (metronome) on/off |
| SEQ | turn SELECT | Pattern length |
| SAVE | F3–B3 / C4–F4 | Recall / save slots A–D |
| GLO | F3–B3 / C4–F4 | Mute / solo T1–T4 |
| ARP | (alone) | Arpeggiator on/off |
| REC | (alone, ~1 s) | Clear the selected track's pattern |
| HOME | (alone) | System settings |
| — | OCT− + OCT+ together | Reset CPU PEAK and USB REC DROPS |

---

## 14. Good to know

- **Six voices** are shared by all tracks. A track never takes a voice another track is using: when all six are busy, a new note on a track takes one of that track's own fading (released) notes; if it has none, the extra note isn't played. So a latched drone on one track keeps sounding however many keys you press on another. Only a track with no voice at all may take one, from the track holding the most, so no track is ever locked out. **Chords stay whole:** the second and further notes of a chord may also take the quietest fading (released) note of another track, never a note that is sounding (held, latched or playing). So a chord on one track is not cut down to a single note by the release tails of the others; the other tracks keep all their notes, and the tails of their last notes may end a little early. If there is still no voice free, the extra note isn't played and the header says **VOICES FULL**.
- **VOICES FULL / NOTE TAKEN:** when the voices run out the header says so for about 1.5 s: **VOICES FULL** = a note found no voice and was not played; **NOTE TAKEN** = a track with no voice took one from the track holding the most. It says it at most once every 1.5 s, however many notes it happens to. SYSTEM 2 always shows how many voices are in use (**VOICES 4/6**: notes held, latched notes, and releases still sounding).
- **PHYS plays at most four notes at once** (it's the heaviest source). A fifth PHYS note takes the voice of a PHYS note that is fading out (released) if there is one; only when four PHYS notes are all on (held or latched) does it take the oldest of them.
- **Looping MIDI from a DAW:** if a note arrives again before its note-off (a loop point), the note simply goes on: the arp isn't restarted, and the late note-off of the earlier one doesn't stop the new one. ALL NOTES OFF (CC 123, which DAWs send on stop) lets go of every note MIDI is holding; latched notes stay.
- **Your sounds, slots A–D, settings and samples survive firmware updates.**
- **CPU FULL: NOTE DROPPED:** the FM-1 has too much to play at once. It lets go of fading and generated notes first and keeps the notes you hold and the latched ones.
- **After an unexpected restart** the header says why for a moment at power-on: `WATCHDOG RESET` (the FM-1 froze and restarted itself) or `LOW VOLTAGE RESET` (the power supply dipped).
- **Factory sounds never switch chord mode on** when you load them. GREGORIAN, CATHEDRAL CHOIR and NUNS have their chord type set (GREGORIAN: FIFTH), so hold SEL to hear them as chords.
- **Loudness:** GR!MM 2.0 keeps 6 dB of headroom: up to three quarters of MASTER everything plays 6 dB quieter than in 1.0 (sounds and projects are unchanged, only the output), and the last quarter of MASTER brings it back up to 1.0's level. A limiter at the very end means the output never clips, whatever LEVEL, chords or DRIVE do; at the top of MASTER the loudest chords are limited a little.
- **MIDI IN:** over USB, and on the **TRS jack** (3.5 mm, MIDI IN only) with a TRS-to-DIN MIDI adapter. (TRS adapters come in different wirings; which one the FM-1's jack needs is still being tested, and this manual will say once it's confirmed.) Notes and CCs from the jack go exactly where USB's do (MIDI CHANNEL, MIDI LEARN); SysEx from the jack is ignored.
- **Flash chip:** the FM-1 stores your work in a small flash chip, and some units have a newer one (UC25HQ80) than others (P25Q80). GR!MM 3.0 works with both: the app, the USB rescue and the update installer accept either, and a slow or busy chip makes the FM-1 wait a little longer, then reset the chip and restart, instead of freezing.
- **Samples:** load your own WAV files into the four slots with the [editor](#15-the-editor) (or, optionally, `tools/fm1_sample_upload.py`, see the README). SYSTEM 2's SAMPLES brings the factory samples back.
- **Stuck?** Use the Rescue page on the [FM-1 Firmware Hub](https://thefirmwarehub.com/).

---

## 15. The editor

**[grimmbient.github.io/grimm/editor.html](https://grimmbient.github.io/grimm/editor.html)**, in Chrome or Edge on a computer. Connect the FM-1 over USB, press **CONNECT FM-1 (USB)** and allow MIDI when the browser asks. **TRY WITHOUT AN FM-1** runs GR!MM's own code in the page instead.

- **SOUND EDITOR:** the four tracks' sounds (T1–T4), every setting on screen with the FM-1's names. Every move plays on the FM-1 at once, like turning its knobs, and in the page's own GR!MM, whose screen and keys are beside the sliders (play them with the mouse or the computer keyboard: `Z`–`/`, `S`–`'`, `Q`–`O`). **STORE IN SLOT** saves the sound into one of your 64 slots, with the name you give it.
- **SOUNDS:** your 64 slots and the 44 factory sounds; **LOAD TO T1–T4** puts one on a track. Rename, clear, import and export single sounds.
- **SAMPLES:** drop a WAV on a slot and **UPLOAD** it; **RESTORE FACTORY SAMPLES**. **NORMALISE** (on unless you untick it) brings every WAV to the same loudness; off, a sample keeps its own level.
- **FX:** the project's effects (TAPE, GRAIN, DELAY, SPACE, MASTER, DRIVE), each track's filter TYPE and POS, and each track's five sends (MIXER 1), live: **READ FROM FM-1**, then every move plays on the FM-1 at once.
- **SETTINGS:** MIDI CHANNEL, CLOCK, LATCH (FROM SOUND / ALWAYS OFF) and VELOCITY (OFF / ON), read from the FM-1 and written back (the rest of the settings stay as they are).
- **SEQUENCER:** the four tracks' patterns, step by step, and (GR!MM 3.0) the **SONG** chain: up to 16 blocks, each a slot A–D and its REPEATS, with the MODE (OFF, SONG, LOOP). **READ FROM FM-1** shows what the FM-1 has, **SEND TO FM-1** applies it at once (not while the FM-1 plays). Older firmware says NEEDS GR!MM 3.0.
- **BACKUP:** one file with all your sounds, slots A–D, settings and the four sample slots, and a restore that makes a backup of what's there first. A restore puts the samples back too; a slot that already holds the same sample isn't written again, and a slot that was empty in the backup is emptied. Backups from GR!MM 1.0 (they have no samples) restore too and leave your samples as they are.

The FM-1 only writes to its memory (store, upload, restore) while the sequencer is stopped and nothing sounds; the editor tells you when to wait. Nothing is written without you pressing a button.

---

## 16. The web emulator

**[grimmbient.github.io/grimm/](https://grimmbient.github.io/grimm/)**: the FM-1's panel in your browser, running the same firmware. Press **Switch on**, then play it with the mouse or the computer keyboard. Each button shows its key in its corner.

| Key | Does |
|---|---|
| `Z X C V B N M , . /` | The white keys from F3 |
| `S D F H J L ; '` | The black keys |
| `Q W E R T Y U I O` | B4 to G5 |
| `1 2 3 4 5 6` | FX, SCL (SEL), ENV, LFO, EDIT, GLO |
| `7 8 9 0 - =` | HOME, SAVE, ARP, SEQ, PLAY, REC |
| `[` `]` | OCT−, OCT+ |
| `↑` `↓` | SELECT |
| `←` `→` | ALGORITHM (the track) |

**Combos:** hold a button's key and press other keys, as on the FM-1 (for example hold `8` for SAVE and press `Z`). With the mouse, right-click or Shift-click a button to keep it held until you click it again. Drag or scroll a knob to turn it.

**MIDI in:** the web emulator plays notes and CCs from a MIDI keyboard or controller through Web MIDI (pick the input under the panel). It has no MIDI clock: CLOCK USB / TRS and INT+OUT only work on the FM-1 itself.
