# OCTO

Eight free voices in four pairs: a drone synthesizer for the **M-VAVE FM-1**, by Mario Texture.
[In italiano](LEGGIMI.md)

![TUNE](docs/shots/tune.png) ![SORGENTE](docs/shots/sorgente.png) ![MANI](docs/shots/mani.png)

**Version 0.1.0, the first one.** Tested on a real FM-1 on 24 December 2026 and in the chip emulator (fm1-emu).

## What it is

OCTO is an instrument, not an effect. Its eight generators follow no scale: each has its own tuning, level and modulation. They live in pairs, and the voices of a pair can modulate each other, or be modulated by the next pair, by the LFO or by the whole instrument. Voices rise and fall slowly, as under a hand. A double delay and a distortion close the chain and belong to the sound.

The idea comes from coupled-voice organic synths such as SOMA Laboratory's Lyra-8, with bitwise modulation in the spirit of the RoAT. Code, name and graphics are our own.

## Goals

- An immediate instrument: **one encoder per voice**, three main pages (TUNE, LEVEL, MOD).
- Long, unstable sounds that keep changing.
- Three ways to play: sensors, notes, or automatic hands.
- All eight voices at once, with processor time to spare.
- Later: the same engine inside the Zoom L6max, as a source for channel 8 ([ZoomL6Max-extended](https://github.com/mongio/ZoomL6Max-extended)). An idea so far, nothing exists yet.

## Try it, install it

Files are in [`dist/0.1.0`](dist/0.1.0): `octo-editor-0.1.0.html` (simulator, presets, installer, guide) and `octo-0.1.0.fwsc` (the FM-1 package, identity FM-1_921).

- **Without an FM-1**: download the editor, open it in Chrome or Edge, press *Accendi OCTO*. It runs the firmware's own code.
- **On the FM-1**: connect it over USB, open the editor in Chrome or Edge, press *Installa OCTO* and stay on the page until it ends. OCTO replaces the current firmware; reinstall the other one to go back. If the install stops and the screen stays black, reconnect the cable without switching off and try again; failing that, switch on holding OCT− and reinstall.

## First steps

1. Hold one of the first eight white keys: the voice rises slowly.
2. Tap one of the eight white keys on the right: that voice stays on (HOLD).
3. Turn the four knobs: you are on TUNE, voices 1–4. HOME again for 5–8.
4. EDIT for MOD: raise it and hear the pairs bite.
5. ALGORITHM changes the tuning, PRESETS the preset, PLAY starts the automatic hands.
6. Hold HOME: silence.

## Keyboard

| Keys | ORGANICO mode |
| --- | --- |
| White F3–F4 | sensors of voices 1–8 |
| White G4–G5 | HOLD of voices 1–8 (tap to keep, tap to release) |
| F#3, A#3, C#4, D#4 | sensors of pairs 1-2, 3-4, 5-6, 7-8 |
| G#3 | every voice |
| G#4, A#4, D#5, F#5 | HOLD of the pairs |
| C#5 / F#4 | HOLD all / release all |

**TASTI**, on the AUDIO page, picks the mode: **ORGANICO** (sensors), **NOTE 4** (a note plays a pair, which keeps its interval), **NOTE 8** (a note plays a voice, which keeps its cents).

## Buttons and encoders

| Control | What it does |
| --- | --- |
| HOME | TUNE 1–4 / 5–8; held: silence |
| SEL, EDIT | LEVEL, MOD |
| ENV | TEMPO / FORMA |
| SEQ | INCROCIO / SORGENTE |
| LFO | the two LFOs |
| FX | DELAY / MOD DELAY / DISTORSIONE |
| ARP | MANI (automatic hands) |
| GLO | AUDIO / MIDI / SISTEMA |
| PLAY, REC | automatic hands on/off; HOLD all or none (in NOTE modes: keep the notes) |
| OCT− OCT+ | the whole instrument an octave down or up |
| SELECT, ALGORITHM, PRESETS | pages, fifteen tunings built on voice 1, presets |

## Pages

The display is in Italian; this is what the names mean.

| Page | One encoder per | What it sets |
| --- | --- | --- |
| TUNE | voice | free tuning, about 10 Hz to 2.6 kHz; one cent when turned slowly |
| LEVEL | voice | level |
| MOD | voice | amount of modulation received |
| TEMPO | pair | how slow the hand is, 3 ms to about 28 s; release takes twice as long |
| FORMA | pair | shape, from triangle toward square |
| INCROCIO | pair | what modulation does: FM, RING, LOGICA (XOR of 8-bit waves) |
| SORGENTE | pair | who modulates: COPPIA (each other), VICINA (the next pair), LFO, TUTTI (all voices) |

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| LFO | LFO A, 0.02–116 Hz | LFO B | UNIONE: sum, product, logic | VIBRATO |
| DELAY | time 1, 4 ms–1.4 s | time 2 | RITORNO: feedback, up to 120 % | MIX |
| MOD DELAY | depth 1 | depth 2 | CHI MUOVE: moved by the LFO or by the sound | SCAMBIO: cross-feed |
| DISTORSIONE | DRIVE | MIX | TONO: tone | RETROAZIONE: the sum fed back to every pitch |
| MANI | how often | DURATA: length | CASO TUNE: random detune per touch | DERIVA: slow drift |
| AUDIO | VOLUME | LARGHEZZA: stereo width | TASTI: keyboard mode | – |
| MIDI | CANALE: channel | LUCE TASTI: key light | INGRANDISCI: large knob display | HOLD PRESET: presets recall HOLDs |
| SISTEMA | VOCI: 4 or 8 voices | – | – | – |

SISTEMA also shows CPU load, governor, battery, flash chip and free presets.

## Presets

48 places, the first 16 from the factory; OCTO starts from the last one used. To save: SAVE, choose the place with PRESETS, write the name with the knobs (cursor, letter, random name, delete), SAVE again (held for a second if the place is taken). The editor reads them from the FM-1, sends them back, saves and opens them as files.

They live in the last 16 KB of GRANA's user sample space. GRANA's and VIRGO's presets are not touched. If GRANA's sample bank is over 260 KB OCTO does not save, and says so; sending GRANA a bank that long afterwards erases OCTO's presets.

## MIDI

USB and TRS, on all channels or one. In ORGANICO: notes 36–43 play voices 1–8, 44–51 flip their HOLDs, white keys 60–72 play voices 1–8. CC 1 and aftertouch: pressure. CC 64: HOLD. CC 120 and 123: silence. Program Change 1–48: presets.

| CC | Parameters | CC | Parameters |
| --- | --- | --- | --- |
| 20–27 | TUNE 1–8 | 65–67 | DELAY 2, RITORNO, MIX |
| 28–35 | LEVEL 1–8 | 68–71 | MOD DELAY 1, 2, CHI MUOVE, SCAMBIO |
| 36–43 | MOD 1–8 | 72–75 | DRIVE, MIX, TONO, RETROAZIONE |
| 44–47 | FORMA | 76–79 | MANI, DURATA, CASO TUNE, DERIVA |
| 48–51 | INCROCIO | 80–82 | VOLUME, LARGHEZZA, TASTI |
| 52–55 | SORGENTE | 84 | DELAY 1 |
| 56–59 | TEMPO | | |
| 60–63 | LFO A, LFO B, UNIONE, VIBRATO | | |

## Limits of 0.1.0

- In the emulator the engine takes 2.8 ms per audio block out of 5.8, with eight voices and nearly everything at maximum. A real FM-1 now and then shows a CPU spike, with no serious effect: to be looked into for the next version.
- Preset transfer over USB is still to be confirmed on a real FM-1.
- No Bluetooth, no MIDI clock sync. The display is in Italian only.

## Building

See [LEGGIMI.md](LEGGIMI.md#compilare). The engine is [`octo_dsp.c`](firmware/src/octo_dsp.c), integers only, 44.1 kHz.

## Licence and credits

GPL-3.0, see [LICENSE](LICENSE) and [LICENSING.md](LICENSING.md). OCTO uses the platform of [Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) with SLOOP's changes (isod89), [Dinghy](https://github.com/zvenson/dinghy) (zvenson), and grew out of [VIRGO](https://github.com/mongio/virgo-fm1) and [GRANA](https://github.com/mongio/grana-fm1). Tested with [fm1-emu](https://github.com/joakimeriksson/fm1-emu) (Joakim Eriksson). Written with the help of Claude.

Not affiliated with or endorsed by SOMA Laboratory or M-VAVE.
