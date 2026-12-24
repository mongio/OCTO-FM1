# OCTO

A drone synthesizer of eight free voices in four pairs, for the M-VAVE FM-1. By Mario Texture. In Italian: [LEGGIMI.md](LEGGIMI.md).

![TUNE](docs/shots/tune.png) ![MOD](docs/shots/mod.png) ![SORGENTE](docs/shots/sorgente.png)

- One encoder per voice on the TUNE, LEVEL and MOD pages; white keys are eight touch sensors and their eight HOLDs.
- Each pair picks how it is modulated (FM, ring, bitwise logic) and by whom (each other, the next pair, the LFO, everything).
- Double LFO, two cross-fed delays that can be moved by the sound itself, distortion, fifteen tunings, hands that play by themselves.
- Also playable by notes (four pairs or eight voices), over USB and TRS MIDI. 48 presets.
- Editor in one HTML file: simulator (the same code in WebAssembly), presets, USB install.

**Status: 0.1.0, tested in the fm1-emu chip emulator, not yet confirmed on a real FM-1.** No Bluetooth build. The display is in Italian.

Building and testing: see [LEGGIMI.md](LEGGIMI.md). Licence: GPL-3.0, details in [LICENSING.md](LICENSING.md). Inspired by coupled-voice drone instruments such as SOMA Laboratory's; not affiliated with SOMA or M-VAVE.
