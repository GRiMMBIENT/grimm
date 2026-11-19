# GR!MM 3.0: release notes (a draft, filled in as the work goes)

A new list: GR!MM 2.0's notes are `build/release-2.0/RELEASE-NOTES.md`. Only what has been added to it so far is here.

New:

- **GENERATE is saved with the project:** each track's GENERATE (on or off, MODE DRIFT / PULSE / STORM, OCTAVE, RANGE) is kept by the autosave, in slots A–D and in the editor's backups. At power-on a track that was generating starts generating by itself. NEW and projects and slots saved before 3.0 load with GENERATE off, DRIFT, OCTAVE 0, RANGE 2 OCT. Undo (EDIT + OCT−) takes it back with the other project settings. The saves keep their sizes: the settings sit in spare bits of the FM patches.
- **FX LOCK:** hold FX and press OCT− and the FX layer stays open without holding FX: the white keys' tricks, GENERATE's black keys and FREEZE all work as if FX were held, the PERFORM screen stays up and the FX light blinks slowly. The keys play no notes while it is locked. HOME unlocks it and opens HOME. Holding FX works as before. Never saved: off at power-on.

Good to know:

- A slot recalled brings back each track's GENERATE as it was saved: a slot saved before 3.0 switches GENERATE off on every track.
- A 3.0 project saved with GENERATE on or changed loads in a firmware before 3.0 with two FM operators' values raised on that track (only an FM track plays them).
