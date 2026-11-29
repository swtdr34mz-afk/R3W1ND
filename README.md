# R3W1ND · SWTD AUDIO

**The recorder that never misses the best jam.** R3W1ND records every input of your audio interface
all the time, in the background, but always keeps only the last 10 to 60 minutes. Then the moment
comes: the best jam of the night, and nobody pressed record. One press on **SAVE** keeps the last
minutes as separate WAV files, one per instrument, properly named.
Spoken "rewind". Free, offline, no account, no tracking. Windows 10/11, macOS 11 or newer, and Linux.

**Download:** [Releases](https://github.com/swtdr34mz-afk/R3W1ND/releases) ·
**Bugs & ideas:** [Discord](https://discord.gg/38wPnGZb7) · **Support:** [Ko-fi](https://ko-fi.com/swtdr34mz)

![R3W1ND at a live show](docs/r3w1nd.png)

| Rehearsal: zoom in, drag, save exactly that | The morning after: last night's tape is still there |
| --- | --- |
| ![Rehearsal](docs/scene-rehearsal.png) | ![Rescue](docs/scene-rescue.png) |

## How it works

- **The tape:** R3W1ND writes every input to a ring file on your disk (the "tape"). When it is full, the
  oldest minute is recorded over. It barely uses any memory, and a crash does not take the recording with it.
- **SAVE (the red key, or S / space):** saves the last 2, 5 or 10 minutes, or the whole tape (*HOW MUCH*).
  Drag across the tape to save exactly that stretch instead. Each take gets its own folder:
  *Documents/R3W1ND Recordings/<date>/<time> Take 01/* with one 24-bit WAV per input, all starting at the
  same moment: drop them into your DAW at bar 1 and they line up. `R3W1ND Take.txt` lists times, interface and levels.
- **Pressed again:** if you press SAVE again later, the same take grows instead of making a second,
  overlapping one. Saved takes are marked amber on the tape and listed under *TAKES* (click one to open its folder).
- **Silent inputs are left out** (*SKIP SILENT*): only the instruments that were actually played end up in the folder.
- **Names and stereo:** click a name left of the tape: rename it, take a name from your BR41NROD rig,
  join two inputs into one stereo file, or switch an input off.
- **Hands-free:** *OPTIONS → MIDI save → Learn*, then press a pad, a key or a footswitch: from now on it presses SAVE.
  Footswitches count once per press. Shift-click on LEARN removes it.
- **Show blackbox with BR41NROD:** with *Add BR41NROD MIDI* on, every MIDI file that BR41NROD's show recorder wrote
  during the take is copied into the take's folder (*MIDI (BR41NROD)*). Audio and notes of the same moment, together.
- **Old tape found:** when you quit (or the computer crashes) the tape stays on disk. The next time R3W1ND starts,
  a banner above the tape offers to save it. Changing the tape length or the interface works the same way: the old
  tape is kept until you save or throw it away.
- **Tape length:** 10, 20, 30 or 60 minutes. The disk space it needs is reserved right away
  (8 inputs at 48 kHz: about 70 MB per minute), so a full disk shows up before the show, not during it.
  R3W1ND always leaves 2 GB free.

## The window

Same layout as BR41NROD. Header: how much is on the tape, inputs, free disk space, REC. Left: the tape, one lane per
input, the newest sound at *NOW* on the right, clock times above it; hover to see the time, drag to select.
**Zoom** with the mouse wheel (or + / −, 0 = whole tape) down to 30 seconds; **Shift + wheel** (or sideways on a
trackpad) goes back in time, *NOW ▸* jumps back to the live end.
Right: the amber **SAVE** key with *HOW MUCH*, the turning reels with the tape length, your takes, and the options.

## Languages

English, and Russian (Русский) under *Menu → Language*.

## Install

- **Windows:** unzip, start `R3W1ND.exe`. SmartScreen: *More info* → *Run anyway*. In *Menu → Audio interface* choose your
  interface; with *Windows Audio (Exclusive Mode)* most interfaces show all their inputs.
- **macOS:** unzip, move `R3W1ND.app` to *Applications*, double-click. macOS asks for the microphone: that means
  the inputs of your interface. macOS 15: when it says it cannot check the app, open *System Settings → Privacy &
  Security* and click *Open Anyway*. Still blocked? In *Terminal*: `xattr -cr /Applications/R3W1ND.app`
- **Linux:** unpack and run `R3W1ND/R3W1ND` (ALSA or JACK).

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release      # core tests: tape, WAV files, saving
```

The demo film and these pictures are made by the app itself: `-DR3W1ND_FILM_TOOL=ON` builds `R3W1NDFilm`
(`film OUTDIR` films one minute frame by frame with a made-up eight-device jam, `scene 1|2|3 OUT.png` makes the
screenshots); `tools/edit_film.py OUTDIR OUT.mp4` cuts the film and writes its subtitles.

JUCE 8.0.10 is downloaded by CMake (or use `-DSWTD_JUCE_PATH=...`). `-DR3W1ND_SELFTEST=ON` builds a test
version with eight made-up instruments instead of an interface (for checking the interface without hardware).

Releases happen by themselves: raise the version in `CMakeLists.txt` and add a *New in* section to
`RELEASE_NOTES.md`; after the merge the three downloads are built and published, and the release is posted
in Discord (repository secret `DISCORD_WEBHOOK_R3W1ND`).
