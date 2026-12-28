# Third-party notices

SPS is licensed under the GNU General Public License v3.0 (see `LICENSE` and `NOTICE`). It is built with,
or ships with, the following third-party pieces. Their full license texts are in `licenses/`.

## Linked into the app

| Component | Use | License | Text |
|---|---|---|---|
| [PSPSDK](https://github.com/pspdev/pspsdk) | PSP system libraries (graphics, audio, controls, power, USB) and the kubridge import stubs | BSD-3-Clause | `licenses/PSPSDK-BSD.txt` |
| [newlib](https://github.com/pspdev/newlib) (pspdev port) | C library | newlib licenses (BSD and other permissive licenses) | `licenses/newlib.txt` |
| [stb_vorbis](https://github.com/nothings/stb) by Sean Barrett | decodes Ogg Vorbis, `src/core/stb_vorbis.h` | Public domain (or MIT, your choice) | in the file |
| [QR Code generator](https://github.com/nayuki/QR-Code-generator) by Project Nayuki | the QR code on the Share to phone screen, `src/core/qrcodegen.c` | MIT | in the file |
| [Inter](https://github.com/rsms/inter) | the UI font, rasterised into `src/core/font_data.h` | SIL Open Font License 1.1 | `licenses/Inter-OFL-1.1.txt` |
| [Saira](https://github.com/Omnibus-Type/Saira) | the SPS logo and title-screen lettering (`assets/brand/fonts`) | SIL Open Font License 1.1 | `licenses/Saira-OFL-1.1.txt` |

## Shipped as data

| Component | Use | License | Text |
|---|---|---|---|
| TimGM6mb SoundFont by Tim Brechbill | the General MIDI bank (`PSP/GAME/SPS/rompler/General MIDI/`) | GPL-2.0 | `licenses/GPL-2.0.txt` |
| [VCSL](https://github.com/sgossner/VCSL) (Versilian Community Sample Library) | the recorded instruments in Scattah Acoustic and the Vol 4 World Percussion kit | CC0 1.0 | `licenses/VCSL-CC0.txt` |

All other kits and the Scattah Synths banks are synthesized from scratch by `tools/sounds/` and are free to use.
