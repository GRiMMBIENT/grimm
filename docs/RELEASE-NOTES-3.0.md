GR!MM 3.0: three looks, a LEVELS page, a metronome, a scale for every track, a stronger song mode, and saves without a pop
for the dark ambient, dungeon synth and deathdream firmware for the M-VAVE FM-1.

**Install:** pick GR!MM on the [FM-1 Firmware Hub](https://thefirmwarehub.com/) in Chrome or Edge, or download
`grimm.fwsc` below and install it with `py tools\fm1_install.py grimm.fwsc`. Your sounds, slots, settings, MIDI LEARN
links and samples are kept. Installing firmware is at your own risk; the hub's Rescue page brings a stuck FM-1 back.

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

**Try it first:** the [web emulator](https://grimmbient.github.io/grimm/) runs the same firmware in your browser. The
[editor](https://grimmbient.github.io/grimm/editor.html) edits sounds live, sets the effects and the song chain, loads
samples and makes backups.

New:

**Looks**

- **Three themes** (SYSTEM 3: THEME): **EYE**, GR!MM's own pixel-art look as before; **BRUTAL**, black, red and concrete with hard edges; **MINIMAL**, black and grey with one amber accent and thin lines. Every page, the start-up screen and the header messages are drawn in all three, and the pages work the same in every theme. MINIMAL has a **GLOW** switch (SYSTEM 3, KNOB 4). The theme is saved with the settings
- **The eye follows you** (EYE theme): turn a track's VOLUME or pick another track and the eye on HOME looks at that track's candle for a couple of seconds, then goes back to looking about

**Mixing**

- **LEVELS page** (HOME's fourth page): the four knobs are the four tracks' LEVEL, so you can balance all of them at once, each with a live meter beside it
- **Level meters change colour with the volume**, in each theme's own colours. On LEVELS: green is safe, yellow means the four tracks could not all play this loud, red is where the output limiter starts to work
- **DRIVE is a send effect** now, like GRAIN, DELAY and SPACE: a track's DRIVE send (MIXER 1) says how much of it goes into the drive, and the DRIVE page (AMOUNT, TYPE, TONE, MIX) says what you hear of it. Raise one track's send to drive just that track. Old projects load as they are, but DRIVE sounds different in them: a DRIVE page above 0 with every send at 0 used to drive the whole mix and is now silent until a send goes up; sends up with AMOUNT at 0 are now silent; MIX is the return level, no longer a blend of the whole mix

**Playing**

- **CLICK, a metronome:** hold SEQ and press F#3. A click on every beat, a higher one on beat 1, following the tempo or the MIDI clock. It uses no voice, is never recorded, and is off at power-on
- **SCALE MODE MIX / SOLO** (SCALE page, KNOB 4): MIX is as before, one ROOT and SCALE for every track. In SOLO each track has its own ROOT and SCALE (or none), so one track can stay in one key while the others play in another. Saved with the project, the slots and undo
- **Chord mode is always visible:** the SEL light is lit while the selected track's chord mode is on and blinks slowly while the SCALE or CHORD page is open; HOME shows a small **CHD** under every track in chord mode
- **Chords stay whole:** a chord is no longer cut down to one note by other tracks' fading notes
- **VOICES FULL / NOTE TAKEN:** when the six voices run out, the header says so; SYSTEM 2 shows how many voices are in use
- **Key lights after an octave change** are right: a lit key pressed again switches its own note off, and a latched note at another octave blinks

**Generate and perform**

- **GENERATE is saved with the project:** a track that was generating starts generating by itself at power-on. Projects from before 3.0 load with GENERATE off
- **Four generative slots** (SAVE, third page) keep and recall each track's GENERATE on its own, apart from the project slots. Saving is instant, even while everything plays
- **FX LOCK:** hold FX and press OCT− and the FX layer stays open without holding FX (the FX light blinks slowly); HOME unlocks it
- **FREEZE off fades the cloud out** over 0.8 seconds instead of cutting it, and what it fed SPACE rings on

**Song mode**

- **The song never restarts a track:** a pass's end and a step's REPEATS used to put every track back to step 1, which cut shorter tracks (or tracks at a faster DIVISION) in the middle of their pattern. Now every track runs free and wraps only at its own length
- **MODE back to SONG while it plays carries on** where the chain was, instead of losing it
- **The editor's SEQUENCER section has the song chain:** read it from the FM-1, change it and send it back, with the MODE

**Saving and the newer flash chip**

- **Saves without a pop:** the autosave, SOUNDS saves and the settings' save wait until the output (after all the effects) has been quiet for a second, or go ahead 60 seconds after you stop touching things. A save that has to happen while something sounds fades the sound out and back in around the write (a short dip, no pop), and the header says SAVING. A slot saved by hand says when it waits (`SAVES WHEN SILENT`, `SAVES ON STOP`)
- **The newer FM-1 flash chip (UC25HQ80) is supported**, next to the original: the app, the USB rescue and the update loader accept both. A slow or busy flash chip no longer hangs the FM-1: it waits longer, then resets the chip and restarts

Fixed (also in 2.0):

- A VA sound at a very low cutoff could carry a steady DC offset that DRIVE turned into a crumbling bass; the filter is clean now

Good to know:

- A 3.0 project saved with GENERATE on loads in a firmware before 3.0 with two FM operators' values raised on that track (only an FM track plays them)
- The generative slots are not part of the editor's backups
- TRS MIDI IN works as in 2.0. TRS-to-DIN adapters come in different wirings, and which one the FM-1's jack needs is still being tested; if nothing arrives, try another adapter

The [manual](https://github.com/GRiMMBIENT/grimm/blob/main/MANUAL.md) starts with what's new and explains every page
and combo.

Package identity: `FM-1_966`. Free software under GPL-3.0; `LICENSE`, `LICENSING.md` and `LICENSES.zip` are attached.
Built on Dinghy (zvenson), Felucca (Leo Kuroshita, Hügelton Instruments) and SLOOP (isod89). The choir wavetables are
made from VocalSet (Julia Wilkins, Prem Seetharaman, Alison Wahl, Bryan Pardo, Northwestern University,
https://doi.org/10.5281/zenodo.1442513), licensed CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
