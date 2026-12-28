# Compatibility

## Consoles

SPS is a preview: it builds for every target below and runs in the PC simulator, but nobody has run it
on real hardware yet. If you try it, please open an issue with how it went, even if it works.

| Model | Status | Notes |
|---|---|---|
| PSP-2000 (Slim), PSP-3000 (Brite), PSP Street (E1000) | Should work | 64 MB of memory. |
| PSP Go (N1000) | Should work | Install to internal storage or the Memory Stick Micro. |
| PSP-1000 (Fat) | Should work | 32 MB of memory instead of 64, so very big projects or sample sets may run out sooner. |
| PS Vita / PS TV (Adrenaline) | Should work | PSP mode on a modded Vita. |
| PS Vita, native app (SPS.vpk) | Should work | Its own Vita build: sharp 960x544 picture, touch screen, rear touch as L / R, Wi-Fi share. No USB mode (use VitaShell). |

## Firmware

SPS needs custom firmware on 6.60 or 6.61.

| Firmware | Status |
|---|---|
| ARK-4 | Supported |
| PRO (PRO-C, PRO-C Infinity) | Supported |
| ME / LME | Should work, not tested |
| No custom firmware | Won't start |

**USB: add sounds** (connecting to a computer without quitting SPS) uses a kernel bridge that
ARK-4 and PRO provide. On other firmware, quit SPS and use the PSP's own Settings > USB
Connection instead. Everything else works the same.

## Emulators

| Emulator | Notes |
|---|---|
| PPSSPP (Windows, Mac, Linux, Android, iOS) | Good for trying it out. Timing and latency feel different from a real PSP. |
| PPSSPP (Nintendo Switch, Atmosphere) | See [INSTALL.md](INSTALL.md#nintendo-switch-ppsspp). L and R may need mapping in PPSSPP's controls. |

USB mode doesn't do anything in an emulator: put sounds straight into the `SPS` folder on your
computer.

## Songs

Songs are `.dsfl` files in `PSP/GAME/SPS/projects`. If a song uses samples, copy those into `samples`
too. SPS uses the built-in sounds for any samples it can't find and tells you.

## Sound files

| File | Works |
|---|---|
| WAV, 8 / 16 / 24 / 32-bit or 32 / 64-bit float, mono, stereo or more channels | Yes (16-bit loads fastest) |
| WAV with IMA or Microsoft ADPCM, A-law or u-law | Yes |
| WAVs with Ogg Vorbis inside | Yes |
| OGG (Ogg Vorbis) | Yes |
| MIDI (`.mid`) | Yes, with SELECT > Import MIDI |
| MP3 (also MP3 saved as .wav), M4A, FLAC | No: convert to WAV on your computer first |
