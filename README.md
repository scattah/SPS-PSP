<p align="center"><img src="assets/brand/sps-logo.png" width="560" alt="SPS - Scattah Portable Studio"></p>

<p align="center"><b>Press START to cook up on the go.</b></p>

SPS (Scattah Portable Studio) is a full beat maker for the Sony PSP and PS Vita: channel rack, piano
roll, playlist, mixer with effect plug-ins, synths, a sampler, drum kits and a General MIDI bank, in
a glossy Y2K chrome-and-crimson look. It runs as homebrew from the Game menu.

Part of the Scattah family, next to [Scattah Studio](https://github.com/scattah/Scattah-Studio-DAW) for desktop.
Made by SK@H.

> **Status: preview.** SPS builds for PSP and Vita on every push, and every screen is checked in the
> PC simulator, but it hasn't been tested on real hardware yet. If you try it, tell us how it went
> in an [issue](../../issues).

## Download

Get the latest build from the **[Releases page](../../releases/latest)**, or from the newest run on
the [Actions page](../../actions) (`SPS-PSP` and `SPS-Vita`).

| You have | Download |
|---|---|
| PSP, first time | `SPS-<version>.zip` (the app, the sounds and empty folders for your stuff) |
| PSP, updating | `SPS-<version>-update.zip` (just the app, keeps your songs and kits) |
| PS Vita | `SPS.vpk` |

## Install

The full guide is in [docs/INSTALL.md](docs/INSTALL.md). The short version:

You need a PSP that runs homebrew (custom firmware like ARK-4 or PRO; [psp.cfw.guide](https://psp.cfw.guide/)
walks you through it) and about 120 MB free on the Memory Stick.

1. Unzip `SPS-<version>.zip`.
2. Connect the PSP to your PC (Settings > USB Connection) or put the Memory Stick in a card reader.
3. Copy the `PSP` folder to the top of the Memory Stick and merge it if asked. SPS ends up in `PSP/GAME/SPS`.
4. On the PSP, go to Game > Memory Stick and start **SPS**.

On PS Vita: copy `SPS.vpk` to `ux0:`, install it with VitaShell and open SPS from the home screen.
Your stuff lives in `ux0:data/SPS`. The Vita app also reads the PSP version's folder inside Adrenaline.

## What's inside

**Sounds**
- 21 drum kits, all made from scratch for SPS: Trap, Drill, Boom Bap, World Percussion, Jersey Club,
  Afrobeats, R&B, House, Lo-Fi, Phonk, Plugg, Rage, UK Garage, Amapiano, Reggaeton, Drum & Bass, Hyperpop,
  Dhol & Tabla, Daf & Tombak, Toronto Dark, and FX & Transitions.
- 6 instrument banks: Scattah Synths 1, 2 and 3 (49 synth basses, leads, pads, keys, plucks and vocals),
  Scattah World (17: santoor, setar, tar, oud, rubab, saz, ney, duduk, sarangi, kora and more, synthesized), Scattah Acoustic (piano, vibraphone, marimba, kalimba, harp,
  harpsichord and more, recorded instruments) and the 128 General MIDI sounds.

**Instruments**
| Instrument | What it does |
|---|---|
| Sampler | Plays any WAV or OGG. One-shots, or the Slicer (by hits, or 4 / 8 / 16 / 32 even slices) that spreads a loop across the keys. Reverse flips it. |
| Synth | Two oscillators, a filter and an envelope, with presets for leads, pads, keys, plucks and basses. Two saws together become a wide stereo super saw. |
| Wave Draw | Draw one cycle of a waveform and play it. |
| Prism | A wavetable synth with its own full-screen editor (OSC, MOD, FX, VOICE) and 87 presets. Load your own wavetables into it. |
| Quadrosphere | Four stacked layers for big pads, keys, bells, plucks and lo-fi sounds. 55 presets. |
| Banks | Any instrument from the six sound banks, across the whole keyboard. |

**Effects** - 28 plug-ins, three slots on every mixer insert and on the master (hold R and press △
to flip pages): Filter, Drive, Lo-Fi, Chorus, Phaser, Compressor, Widener, Tremolo, Delay, Flanger,
Limiter, Exciter, Tone EQ, Reverb, Tape Echo, Reverse, Pump, Step Gate, Noise Gate, Auto Wah, Ring Mod,
Resonator, Rotary, Vinyl, Radio, Wavefolder, Sub Boost and Punch. The CHAIN knob fills all three slots with
one of 16 ready-made chains. Every insert also has a 3-band EQ, delay and reverb sends and sidechain
ducking. **Chop Shop** adds half-speed, stutter and volume gating on the master or on up to 4 inserts.

**Visualizer** - SELECT > Visualizer: eight full-screen scenes that move with your beat, the heatwave first. △ puts one under the
Channel rack.

**Themes** - Glass, Scattah, Ice, Toxic, Gold, Violet, Chrome, Slate, Dark, Candy, Game Boy and your own.

**Mastering** - on the master strip press ✕ for **Master it**: Tone EQ, a glue compressor and a
limiter into a -0.3 dB ceiling, in one press (✕ again takes it off). Every knob stays yours to tweak.

**Melody tools** - in the piano roll press △ for **Chords + melody**: pick a key and scale (minor,
major, harmonic minor, dorian, phrygian, pentatonics, blues), then write a melody that follows your
chords, a chord progression (press again for the next one), a bassline from your chords, arpeggiate
chords, snap notes to the key or humanize them. Every tool can be undone with L + ○.

## The windows

- **Browser:** your samples, the kits, the instruments and presets. WAVs play when you stop on them.
  ✕ loads a sound in a new channel and △ on a kit folder loads the whole kit.
- **Channel rack:** neon step pads for every channel, hi-hat rolls (R + ✕), velocity and pitch per
  step, pattern length and swing. △ on a channel opens its settings.
- **Piano roll:** notes, chord stamps, slides for 808 glides and ghost notes. R + stick box-selects,
  L + □ duplicates, R + □ pastes, L + stick zooms.
- **Playlist:** 16 tracks and up to 256 bars, with automation clips for volume, pan, filter and sends.
- **Mixer:** 16 inserts and a master, with the effects above.

## Buttons

| Button | What it does |
|---|---|
| START (on the title screen) | Start cooking |
| L / R (tap) | Previous / next window |
| □ | Play / stop |
| START | Pattern or song mode |
| SELECT | Menu: new, open, save, export WAV, import MIDI, USB, tempo, swing, Chop Shop, settings, themes, help |
| L + ○ / R + ○ | Undo / redo |
| △ | Options for whatever is under the cursor |
| Analog stick | Turns the knob or value under the cursor |

SELECT > How to use SPS has a page of buttons for every window.

## Getting your sounds on it

In SPS press SELECT > USB: add sounds and plug the PSP into your PC. WAVs go in `PSP/GAME/SPS/samples`,
kit folders in `PSP/GAME/SPS/kits` and MIDI files in `PSP/GAME/SPS/midi`. Eject, press ○, and your
sounds are at the top of the browser. SPS opens 8 to 32-bit WAVs, float, ADPCM and OGG.

A `kit.txt` in a kit folder picks the sounds and their order: `01 Kick.wav|Kick|0` (file, channel
name, root key).

## Songs and export

- Songs save to `PSP/GAME/SPS/projects` (`.dsfl` files). Exports go to `PSP/GAME/SPS/exports` as WAV.
- Import MIDI turns a `.mid` into a project with your kit and the General MIDI sounds.
- SPS autosaves every 2 minutes and keeps a backup if the battery gets low.
- Share to phone (SELECT) shows a QR code: scan it on the same Wi-Fi to download your exports.

## Building it yourself

PSP: [pspdev](https://github.com/pspdev/pspdev) toolchain, then `make` (or
`docker run --rm -v "$PWD":/work -w /work pspdev/pspdev make`). Vita: vitasdk, then
`cmake -S vita -B build-vita && cmake --build build-vita`. `bash tools/package.sh v1.0.0` makes the release zips.

The PC simulator runs the real app, plays a button script and checks every screen:

```
make -f Makefile.host
bash tools/run_sim.sh tools/s_tour.txt shots
```

The art (logo, splash, icons, Vita LiveArea) is generated by `tools/art/make_sps_art.py`, and the
kits and synth banks by `tools/sounds/make_kits.py` and `tools/sounds/make_banks.py`.

| Folder | What's in it |
|---|---|
| `src/core`, `src/syrum` | The engine: audio, mixer, effects, instruments, files and the Prism synth |
| `src/ui` | The interface |
| `src/plat` | PSP, Vita and PC-simulator backends |
| `data/SPS` | What goes next to the app: the kits and the sound banks |
| `assets`, `vita/sce_sys` | Logo, splash and icons |
| `tools/`, `tests/` | Simulator scripts, the UI checker, art and sound generators, unit tests and fuzzers |

## Made with AI

SPS was designed and directed by SK@H and coded with Claude. Ideas, bug reports and pull requests are
welcome; see `CONTRIBUTING.md`.

## License

SPS is free software under the GPL-3.0 (see `LICENSE` and `NOTICE`). Third-party code, fonts and
sounds are listed in `THIRD_PARTY_NOTICES.md`.
