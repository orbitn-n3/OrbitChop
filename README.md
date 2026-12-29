# OrbitChop: Chopping Sampler Plug-in for Logic Pro (Mac)

**English** · [한국어](README.ko.md)

[![Buy me a coffee](https://img.shields.io/badge/%E2%98%95_Buy_me_a_coffee-orbitn.n3-FFDD00?labelColor=333)](https://buymeacoffee.com/orbitn.n3)

**For:** Logic Pro on macOS 11 or later · **Format:** Audio Unit (AU) instrument · **Not available for:** Windows, VST

A free sampler for Logic Pro: play a track or a file, hit pads while it runs, and every hit makes a chop you can play at once.

![OrbitChop](screenshots/main-en.png)

Use it with the mouse, any MIDI pads or keyboard, or best of all with an Akai MPC Studio 2 and **[MPC Studio 2 Control Surface for Logic Pro](https://github.com/orbitn-n3/mpc-studio-2-logic-pro-control-surface)**. Then the MPC's buttons, jog wheel and display work with OrbitChop too.

> **This is a beta.** It has been used on one setup only: an Apple silicon Mac with macOS 26 and Logic Pro 13.0. If something is wrong on yours, please [open an issue](https://github.com/orbitn-n3/OrbitChop/issues).

## Install

Built for both Apple silicon and Intel Macs.

1. Download `OrbitChop-0.9.2.pkg` from [Releases](https://github.com/orbitn-n3/OrbitChop/releases).
2. Save your project and quit Logic Pro.
3. Open the installer. It is not notarized by Apple yet, so macOS stops it: go to **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.
4. Open Logic Pro, create a software instrument track and choose **AU Instruments > orbitn.n3 > OrbitChop**. Keep that track selected so the pads reach it.

It installs for your user account only and needs no administrator password.

**Coming from PadChop?** That was the first name of OrbitChop. The installer replaces it, and your projects open as before. Recordings you already made stay in `~/Music/PadChop`; do not move them.

To uninstall, move `~/Library/Audio/Plug-Ins/Components/OrbitChop.component` to the Trash. `~/Music/OrbitChop` holds the samples you recorded; keep it if a Logic project still uses them.

## Chop a Logic track live
1. Choose the track to sample under **Side Chain** at the top right of the plug-in window.
2. Press **Record** (MPC: Shift + Sample Select) and play Logic.
3. Hit any pad wherever you want a cut. Every hit makes a new chop.
4. Stop Logic. Pads 1, 2, 3... now play those chops.

## Chop an audio file
1. Drag the file onto the window (6 minutes at most).
2. Turn on **Chop mode** (MPC: Sample Select) and hit any pad: the music starts and that spot becomes chop 1. To skip an intro, click the waveform where you want to begin.
3. Keep hitting pads to cut. Stop, and play.

With **First pad starts** off, playback starts with **Play** (MPC: Tune) instead.

## Tempo
OrbitChop detects the sample's tempo and leaves the sound untouched until you choose otherwise in the bar below the waveform.

| Choice | Meaning |
|---|---|
| Original | Unchanged. The waveform is grey |
| Logic 120 | Follows the tempo of the Logic project (the number shown) |
| By hand | 25 to 400 % |

When the length changes, the waveform turns light blue and shows a `WARP` tag. If the detected tempo is half or double, press **/2** or **x2**, or type the number.

## Pitch and key
Pitch works the MPC way: lower is slower and heavier, higher is faster, and the punch of the hits stays intact.

| Control | What it does |
|---|---|
| Pitch − / + | Semitones, for **All** pads or for **This pad**. The number is the real pitch: with all pads at −4, raising one pad by 1 gives −3 |
| Fine | Cents (double-click for 0) |
| Match key | Finds the sample's key and tuning and moves it to the song's key, the short way |
| Listen | Listens to the Side Chain track for 12 seconds and finds the song's key. Logic does not tell plug-ins the project's key |
| Keep length | Off by default. Keeps the length when the pitch changes; hits get slightly softer |

## Playing and trimming

| Control | What it does |
|---|---|
| Hold Note Repeat + pad | Repeats in time; the touch strip sets 1/4 to 1/32T |
| Shift + 16 Level | Plays the last chop at 16 pitches; pad 8 is the original |
| Hold Program Select + jog | Pitch of the pad played last |
| Hold Sample Start or End + jog | Moves the start or end of the last chop |
| Shift + Erase | Deletes the last chop |
| Waveform: drag a line, double-click, right-click | Move, cut, delete |
| Drag chops out | Drag the chops as WAV files onto a Logic track or sampler. Clicking saves them to `~/Music/OrbitChop/Slices` |

**More** has the rest: level, pan, filter, fades and reverse per pad, velocity on/off, swing, 12-bit tone, snapping to hits, and tap offset (raise it if your cuts keep landing late).

Recordings are kept in `~/Music/OrbitChop/Recordings`, and Logic projects refer to them there, so do not move or delete them.

Notes in brackets such as (MPC: Tune) are the buttons of the MPC Studio 2.

## Language

OrbitChop is available in English, Korean and Japanese. Choose it at the top of the window.

## Build and test

You need the Xcode Command Line Tools and CMake. JUCE 8.0.4 is downloaded automatically, or pass `-DJUCE_DIR=<path>`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DORBITCHOP_CHECK=ON
cmake --build build --target OrbitChop_AU OrbitChopCheck -j 8
tests/run.sh
tests/check.sh build screenshots full
installer/build.sh          # writes the installer to dist/
```

## Support

OrbitChop is free. If it helps you make music, you can [buy me a coffee ☕](https://buymeacoffee.com/orbitn.n3).

## License

Free software under the [GNU AGPL v3](LICENSE), without any warranty. Other software it uses is listed in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Not affiliated with or endorsed by Akai Professional, inMusic or Apple. Akai, MPC and Logic Pro are trademarks of their owners and are used here only to describe compatibility.
