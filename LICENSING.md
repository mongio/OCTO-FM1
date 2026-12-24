# Licensing

Mario Texture's OCTO is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text
in `LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| OCTO: `firmware/src/octo.c`, `octo_dsp.c`, `octo_ui.c`, `octo_panel.c`, `vgfx.c`, `midi_uart.c` changes, the editor `web/`, `tools/gen_aafont.py`, `README.md`, `LEGGIMI.md` | Copyright (C) 2026 Mario Texture, written with the help of Claude (Anthropic) |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` (the build) | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The starting point: [Dinghy](https://github.com/zvenson/dinghy) — the wiring `platform.c`, the host mode `tests/host.c` | zvenson |
| The firmware OCTO grew out of: [VIRGO](https://github.com/mongio/virgo-fm1) and [GRANA](https://github.com/mongio/grana-fm1) | Mario Texture |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Inter (Rasmus Andersson and the Inter Project Authors), rasterised into `firmware/gen/octo_font.h` | SIL OFL 1.1 | `assets/fonts/Inter-LICENSE.txt` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package (and inside the built editor `octo-editor.html`, which carries the packages); in this tree they are only inside the ready files of `dist/` | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE" and "FM-1" belong to their
owners. OCTO is not made or endorsed by them, nor by SOMA Laboratory, whose instruments inspired its idea.

