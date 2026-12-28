# PadChop + MPC Studio 2 for Logic Pro

**English** · [한국어](README.ko.md)

A free sampler for Logic Pro that you chop by playing pads while the music runs, and a script that turns the **Akai MPC Studio 2 (mk2)** into a Logic Pro control surface.

![PadChop](PadChop/screenshots/main-en.png)

> **This is a beta.** It has been used on one setup only: an Apple silicon Mac with macOS 26, Logic Pro 13.0 and an MPC Studio 2. If something is wrong on yours, please [open an issue](https://github.com/orbitn-n3/PadChop/issues).

- **PadChop** is an Audio Unit instrument. It works without an MPC too, with the mouse or any MIDI pads.
- **The MPC Studio 2 script** connects the buttons, jog wheel, pads, touch strip, lights and display. Logic reads it directly; no extra app has to run.

## Install

Built for macOS 11 or later, Apple silicon and Intel.

1. Download `PadChop-0.9.0.pkg` from [Releases](https://github.com/orbitn-n3/PadChop/releases).
2. Save your project and quit Logic Pro.
3. Open the installer. It is not notarized by Apple yet, so macOS stops it: go to **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.
4. If you do not own an MPC Studio 2, you can leave that part out in the installer.
5. Open Logic Pro.

It installs for your user account only and needs no administrator password. Do not run Akai's MPC software (MPC 3, MPC Beats) at the same time, because it controls the same lights.

### Uninstall

Move these two to the Trash and restart Logic:

```
~/Library/Audio/Plug-Ins/Components/PadChop.component
~/Music/Audio Music Apps/MIDI Device Scripts/Akai Professional/MPC Studio.device
```

`~/Music/PadChop` holds the samples you recorded. Keep it if a Logic project still uses them.

# PadChop

Create a software instrument track, choose **AU Instruments > orbitn.n3 > PadChop**, and keep that track selected so the pads reach it.

### Chop a Logic track live
1. Choose the track to sample under **Side Chain** at the top right of the plug-in window.
2. Press **Record** (MPC: Shift + Sample Select) and play Logic.
3. Hit any pad wherever you want a cut. Every hit makes a new chop.
4. Stop Logic. Pads 1, 2, 3... now play those chops.

### Chop an audio file
1. Drag the file onto the window (6 minutes at most).
2. Turn on **Chop mode** (MPC: Sample Select) and hit any pad: the music starts and that spot becomes chop 1. To skip an intro, click the waveform where you want to begin.
3. Keep hitting pads to cut. Stop, and play.

With **First pad starts** off, playback starts with **Play** (MPC: Tune) instead.

### Tempo
PadChop detects the sample's tempo and leaves the sound untouched until you choose otherwise in the bar below the waveform.

| Choice | Meaning |
|---|---|
| Original | Unchanged. The waveform is grey |
| Logic 120 | Follows the tempo of the Logic project (the number shown) |
| By hand | 25 to 400 % |

When the length changes, the waveform turns light blue and shows a `WARP` tag. If the detected tempo is half or double, press **/2** or **x2**, or type the number.

### Pitch and key
Pitch works the MPC way: lower is slower and heavier, higher is faster, and the punch of the hits stays intact.

| Control | What it does |
|---|---|
| Pitch − / + | Semitones, for **All** pads or for **This pad**. The number is the real pitch: with all pads at −4, raising one pad by 1 gives −3 |
| Fine | Cents (double-click for 0) |
| Match key | Finds the sample's key and tuning and moves it to the song's key, the short way |
| Listen | Listens to the Side Chain track for 12 seconds and finds the song's key. Logic does not tell plug-ins the project's key |
| Keep length | Off by default. Keeps the length when the pitch changes; hits get slightly softer |

### Playing and trimming

| Control | What it does |
|---|---|
| Hold Note Repeat + pad | Repeats in time; the touch strip sets 1/4 to 1/32T |
| Shift + 16 Level | Plays the last chop at 16 pitches; pad 8 is the original |
| Hold Program Select + jog | Pitch of the pad played last |
| Hold Sample Start or End + jog | Moves the start or end of the last chop |
| Shift + Erase | Deletes the last chop |
| Waveform: drag a line, double-click, right-click | Move, cut, delete |
| Drag chops out | Drag the chops as WAV files onto a Logic track or sampler. Clicking saves them to `~/Music/PadChop/Slices` |

**More** has the rest: level, pan, filter, fades and reverse per pad, velocity on/off, swing, 12-bit tone, snapping to hits, and tap offset (raise it if your cuts keep landing late).

Recordings are kept in `~/Music/PadChop/Recordings`, and Logic projects refer to them there, so do not move or delete them.

# MPC Studio 2 in Logic

After installing, **MPC Studio** appears by itself under Logic Pro > Control Surfaces > Setup.

| Button | Normal | With Shift |
|---|---|---|
| Play | Play | – |
| Play Start | Play from the beginning | Play from the left locator |
| Stop | Stop | Go to the beginning |
| Rec | Record | Flashback Capture |
| Overdub | Cycle | Autopunch |
| << / >> | Rewind / forward | Previous / next marker |
| < / > | Move by division | Nudge the selected region |
| Locate | Create marker | Cycle the selection |
| TC On/Off | Metronome | Count-in |
| Tap Tempo | Tap tempo | Low Latency Mode |
| Undo | Undo | Redo |
| Copy | Repeat regions | Copy |
| Erase | Delete | Delete a PadChop chop |
| Quantize | Quantize | Undo quantize |
| Note Repeat | PadChop note repeat (while held) | Logic's note repeat |
| Sample Start / End | Set left / right locator | Set punch in / out |
| Pad Mute | Mute the track | Solo the track |
| Track Select | Choose a track (hold + jog) | Record enable |
| Automation R/W | Read | Touch |
| + / − | Next / previous track | Next / previous patch |
| Program Select | Instrument window (hold + jog: pad pitch) | All plug-in windows |
| Main | Mixer | Smart Controls |
| Browse | Browser | Inspector |
| Mode | Piano Roll | Step Sequencer |
| Sample Select | PadChop chop mode | PadChop record |
| Tune | PadChop play/stop | Audio Track Editor |

- **Jog wheel:** moves the playhead; with Shift by division; with Track Select chooses tracks; with Zoom zooms (add Shift for vertical). Press it to zoom to fit.
- **Pads:** 1 to 16 play C1 (36) upwards, as in Drum Machine Designer. Pad Bank A to D, Full Level and 16 Level work as on an MPC.
- **Touch strip:** volume of the selected track. The Touch Strip button switches between volume, pan, send 1 and send 2.
- **Display:** the last function and its state, or PadChop's waveform and cuts while you use it.

To change a button, use Logic Pro > Control Surfaces > Controller Assignments, or edit the `MAP` table in `config.lua`. A new version keeps your edited file as `config.lua.previous`.

## Language

PadChop is available in English, Korean and Japanese. The MPC display is in English or Korean and follows PadChop when Logic starts. It may start in English; load PadChop once and restart Logic. To fix it, set `LANGUAGE` in `config.lua` to `'en'` or `'ko'`.

## Build and test

You need the Xcode Command Line Tools and CMake. JUCE 8.0.4 is downloaded automatically, or pass `-DJUCE_DIR=<path>`.

```
cmake -S PadChop -B build -DCMAKE_BUILD_TYPE=Release -DPADCHOP_CHECK=ON
cmake --build build --target PadChop_AU PadChopCheck -j 8
PadChop/tests/run.sh
PadChop/tests/check.sh build PadChop/screenshots full
lua tests/test.lua "MIDI Device Scripts/Akai Professional/MPC Studio.device/config.lua"
installer/build.sh          # writes the installer to dist/
```

Hardware numbers: [bcrowe306/MPC-Studio-Mk2-Midi-Sysex-Charts](https://github.com/bcrowe306/MPC-Studio-Mk2-Midi-Sysex-Charts)

## Support

PadChop is free. If it helps you make music, you can [buy me a coffee ☕](https://buymeacoffee.com/orbitn.n3).

## License

Free software under the [GNU AGPL v3](LICENSE), without any warranty. Other software and the font it uses are listed in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Not affiliated with or endorsed by Akai Professional, inMusic or Apple. Akai, MPC and Logic Pro are trademarks of their owners and are used here only to describe compatibility.
