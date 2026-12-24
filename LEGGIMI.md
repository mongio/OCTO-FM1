# OCTO 0.1.0

Drone synth a otto voci libere in quattro coppie per M-VAVE FM-1, di Mario Texture. GPL-3.0.

## Compilare
    ./build.sh --release 0.1.0            # build/octo-0.1.0.fwsc (toolchain JieLi, SDK AC79)
    APP_VER=0.1.0 sh web/build_wasm.sh    # il simulatore
    python3 web/make_page.py 0.1.0        # web/octo-editor.html

## Provare
    cc -O2 -DDINGHY_HOST -DAPP_VER='"0.1.0"' -Ifirmware/src -Ifirmware/gen -o build/host/octo firmware/src/octo.c
    python3 tests/presets.py              # livelli, continua, code; tutte le combinazioni al massimo
    python3 tests/shots.py                # le schermate
    node tests/sysex.mjs                  # i preset via SysEx
    python3 tests/web.py file://$PWD/web/octo-editor.html

I comandi e le pagine sono spiegati nell'editor. I preset stanno in 0xDC000-0xE0000: GRANA (0x97000) e VIRGO (0x93000) non vengono toccati.
Se la banca utente di GRANA supera 260 KB, OCTO non salva e lo dice.
