# GR!MM 3.0: release notes (a draft, filled in as the work goes)

A new list: GR!MM 2.0's notes are `build/release-2.0/RELEASE-NOTES.md`. Only what has been added to it so far is here.

New:

- **GENERATE is saved:** each track's GENERATE (on or off, MODE DRIFT / PULSE / STORM, OCTAVE, RANGE) is kept by the autosave with the project: at power-on a track that was generating starts generating by itself. NEW and projects saved before 3.0 load with GENERATE off, DRIFT, OCTAVE 0, RANGE 2 OCT. Undo (EDIT + OCT−) takes it back with the other project settings. The saves keep their sizes: the settings sit in spare bits of the FM patches.
- **SAVE's GENERATE page:** a third SAVE page (after SOUNDS and PROJECTS) with four generative slots A–D, each the four tracks' GENERATE and nothing else. Laid out and used like PROJECTS: SLOT, ACTION (LOAD, SAVE, ERASE), OCT+ confirms, OCT− backs out; the header says `GEN A SAVED`, `GEN B LOADED`, `GEN C EMPTY`. SAVE writes at once, also while tracks generate and the sequencer plays (a ~50 ms fade around the flash write); LOAD applies at once. The slots are kept with the settings, survive updates, and are separate from the project slots: recalling a project slot (PROJECTS LOAD, SAVE held + F3–B3, a song step) leaves every track's GENERATE as it is.
- **A project slot saved by hand now says when it waits:** while the sequencer plays or a track generates, a slot saved with SAVE is in the FM-1 at once but is written to the flash only when everything is silent. The header shows `A: SAVES WHEN SILENT` or `A: SAVES ON STOP`, then `SAVING WHEN SILENT` or `SAVING ON STOP` until it is written (before, it said nothing after two seconds). A slot saved by hand is also written as soon as the hands rest 2.5 s, no longer up to 20 s after the last autosave.
- **FX LOCK:** hold FX and press OCT− and the FX layer stays open without holding FX: the white keys' tricks, GENERATE's black keys and FREEZE all work as if FX were held, the PERFORM screen stays up and the FX light blinks slowly. The keys play no notes while it is locked. HOME unlocks it and opens HOME. Holding FX works as before. Never saved: off at power-on.

Good to know:

- A 3.0 project saved with GENERATE on or changed loads in a firmware before 3.0 with two FM operators' values raised on that track (only an FM track plays them).
- Slots saved by an earlier 3.0 test build (V3.0-d97f1) carry GENERATE bits that are ignored now; saving the slot again clears them.
- The generative slots are not part of the editor's backups.
