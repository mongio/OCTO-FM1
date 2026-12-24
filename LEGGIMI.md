# OCTO

Otto voci libere in quattro coppie: un drone synth per **M-VAVE FM-1**, di Mario Texture.
[In English](README.md)

![TUNE](docs/shots/tune.png) ![SORGENTE](docs/shots/sorgente.png) ![MANI](docs/shots/mani.png)

**Versione 0.2.0**: Bluetooth, controller USB, profili per SMC-Mixer e SMK-25. La 0.1.0 è provata su un FM-1 vero; la 0.2.0 per ora solo nell'emulatore. La 0.1.0 resta in [`dist/0.1.0`](dist/0.1.0).

## Che cos'è

OCTO è uno strumento, non un effetto. Ha otto generatori che non seguono una scala: ognuno ha la sua intonazione, il suo livello e la sua modulazione. Stanno a coppie, e le voci di una coppia possono modularsi a vicenda, farsi modulare dalla coppia vicina, dall'LFO o da tutto lo strumento. Le voci si accendono e si spengono piano, come sotto una mano. In fondo ci sono un doppio delay e una distorsione, che fanno parte del suono.

L'idea viene dai synth organici a voci accoppiate come il Lyra-8 di SOMA Laboratory, con la modulazione a bit presa dallo spirito del RoAT. Codice, nome e grafica sono nostri.

## Obiettivi

- Uno strumento immediato: **un encoder per voce**, tre pagine principali (TUNE, LEVEL, MOD).
- Suoni lunghi e instabili, che cambiano da soli senza ripetersi uguali.
- Suonabile in tre modi: con i sensori, con le note, o lasciando che le mani automatiche facciano da sé.
- Tutte e otto le voci insieme, con margine di processore.
- Più avanti: portare lo stesso motore dentro la Zoom L6max, come sorgente del canale 8 ([ZoomL6Max-extended](https://github.com/mongio/ZoomL6Max-extended)). È un'idea, non c'è ancora.

## Provarlo e installarlo

I file sono in [`dist/0.2.0`](dist/0.2.0):

| File | A che serve |
| --- | --- |
| `octo-editor-0.2.0.html` | simulatore, preset, installazione e guida in una pagina sola |
| `octo-0.2.0.fwsc` | il pacchetto per l'FM-1 (identità FM-1_922) |

**Senza FM-1**: scarica l'editor, aprilo in Chrome o Edge e premi *Accendi OCTO*. È lo stesso codice del firmware.

**Sull'FM-1**: collegalo via USB, apri l'editor in Chrome o Edge e premi *Installa OCTO*. Resta sulla pagina finché non ha finito. OCTO prende il posto del firmware che c'è; per tornare indietro si reinstalla l'altro. Se l'installazione si interrompe e lo schermo resta nero, ricollega il cavo senza spegnere e riprova; se non basta, accendi tenendo premuto OCT− e reinstalla.

## Primi passi

1. Tieni premuto uno dei primi otto tasti bianchi: la voce sale piano.
2. Tocca uno degli otto tasti bianchi a destra: quella voce resta accesa (HOLD).
3. Gira i quattro knob: sei su TUNE, voci 1–4. HOME di nuovo per le voci 5–8.
4. EDIT per MOD: alza la modulazione e senti le coppie che si mordono.
5. ALGORITHM cambia accordatura, PRESETS cambia preset, PLAY fa suonare le mani automatiche.
6. HOME tenuto premuto: silenzio.

## La tastiera

| Tasti | Modo ORGANICO |
| --- | --- |
| Bianchi Fa3–Fa4 | sensori delle voci 1–8 |
| Bianchi Sol4–Sol5 | HOLD delle voci 1–8 (un tocco tiene, un altro lascia) |
| Fa#3, La#3, Do#4, Re#4 | sensori delle coppie 1-2, 3-4, 5-6, 7-8 |
| Sol#3 | tutte le voci |
| Sol#4, La#4, Re#5, Fa#5 | HOLD delle coppie |
| Do#5 / Fa#4 | HOLD di tutte / nessun HOLD |

Il modo si sceglie con **TASTI** nella pagina AUDIO:

- **ORGANICO**: gli otto sensori.
- **NOTE 4**: ogni nota suona una coppia, che mantiene il proprio intervallo. Quattro note insieme.
- **NOTE 8**: ogni nota suona una voce, che mantiene i suoi centesimi. Otto note insieme.

## Pulsanti ed encoder

| Comando | Che cosa fa |
| --- | --- |
| HOME | TUNE 1–4 / 5–8; tenuto: silenzio (lascia tutto e svuota i delay) |
| SEL | LEVEL 1–4 / 5–8 |
| EDIT | MOD 1–4 / 5–8 |
| ENV | TEMPO / FORMA |
| SEQ | INCROCIO / SORGENTE |
| LFO | i due LFO |
| FX | DELAY / MOD DELAY / DISTORSIONE |
| ARP | MANI |
| GLO | AUDIO / MIDI / USB / BLUETOOTH / SISTEMA |
| PLAY | mani automatiche sì / no |
| REC | HOLD su tutte le voci, o su nessuna; nei modi NOTE tiene le note |
| OCT− OCT+ | tutto lo strumento un'ottava sotto o sopra |
| SAVE | salva il preset |
| SELECT | scorre tutte le pagine |
| ALGORITHM | quindici accordature costruite sulla voce 1 |
| PRESETS | i preset |

## Le pagine

**Per voce** (un encoder ciascuna)

| Pagina | Che cosa regola |
| --- | --- |
| TUNE | intonazione libera, da circa 10 Hz a 2,6 kHz. Girando piano si sposta di un centesimo, veloce fa salti grandi |
| LEVEL | livello della voce |
| MOD | quanta modulazione riceve |

Nel disegno ogni braccio è una voce: LEVEL lo allunga, MOD lo increspa, la punta si accende quando suona, l'anello bianco segna l'HOLD.

**Per coppia** (un encoder ciascuna: 1-2, 3-4, 5-6, 7-8)

| Pagina | Che cosa regola |
| --- | --- |
| TEMPO | quanto è lenta la mano, da 3 ms a circa 28 s. Il rilascio dura il doppio |
| FORMA | dal triangolo verso la quadra |
| INCROCIO | che cosa fa la modulazione: FM, RING, LOGICA (XOR fra onde a 8 bit) |
| SORGENTE | da chi arriva: COPPIA (le due voci a vicenda), VICINA (la coppia accanto), LFO, TUTTI (la somma delle voci) |

**Per tutto lo strumento**

| Pagina | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| LFO | LFO A, 0,02–116 Hz | LFO B | UNIONE: somma, prodotto, logica | VIBRATO sull'intonazione |
| DELAY | tempo 1, 4 ms–1,4 s | tempo 2 | RITORNO, fino al 120 % | MIX |
| MOD DELAY | profondità 1 | profondità 2 | CHI MUOVE: LFO o il suono stesso | SCAMBIO fra le due linee |
| DISTORSIONE | DRIVE | MIX | TONO | RETROAZIONE: la somma torna nell'intonazione |
| MANI | quanto spesso toccano | DURATA | CASO TUNE: ogni tocco un po' stonato | DERIVA lenta di ogni voce |
| AUDIO | VOLUME | LARGHEZZA stereo | TASTI: il modo | – |
| MIDI | CANALE | LUCE TASTI: piena, mezza, spenta | INGRANDISCI il knob girato | HOLD PRESET: richiama anche gli HOLD |
| SISTEMA | VOCI: 4 o 8 | – | – | – |

SISTEMA mostra anche carico del processore, governatore, batteria, chip di memoria e preset liberi.

## Preset

48 posti, i primi 16 di fabbrica. All'accensione OCTO riparte dall'ultimo usato.

Per salvare: SAVE, scegli il posto con PRESETS, scrivi il nome con i knob (cursore, lettera, nome a caso, cancella), poi ancora SAVE. Se il posto è occupato tieni SAVE premuto un secondo.

Dall'editor si possono prendere i preset dall'FM-1, rimandarli, salvarli su file e riaprirli.

I preset stanno negli ultimi 16 KB dello spazio campioni di GRANA: i preset di GRANA e VIRGO non vengono toccati. Se la banca campioni di GRANA supera 260 KB, OCTO non salva e lo dice. Al contrario, mandare a GRANA una banca così lunga cancella i preset di OCTO.

## SMC-Mixer e SMK-25 (0.2)

Un controller via Bluetooth e uno via USB, anche insieme. Il profilo si sceglie da solo dal nome (PROFILO: AUTO), oppure a mano: MIDI, SMC, SMK-25.

- **Bluetooth**: GLO fino a BLUETOOTH. OCT+ lo accende e cerca per 10 secondi; il knob 2 sceglie il controller, OCT+ lo collega. OCTO se lo ricorda. In questa pagina OCT+ non cambia ottava.
- **USB**: GLO fino a USB, knob 1 su CONTROLLER. L'FM-1 non dà i 5 V: serve un hub USB alimentato. Un controller alla volta. Mentre la porta è su CONTROLLER il computer non vede l'FM-1: per installare, rimettila su COMPUTER. Il soccorso (OCT− all'accensione) è sempre su COMPUTER.

| SMC-Mixer | OCTO |
| --- | --- |
| Fader 1–8 | LEVEL 1–8, con aggancio |
| Manopole 1–8 | gli otto parametri della pagina |
| MUTE, SOLO | della voce, non salvati |
| REC del canale | HOLD della voce |
| Quadratini 1–8 | pagine TUNE, MOD, TEMPO, INCROCIO, LFO, DELAY, DISTORSIONE, MANI |
| PLAY / pausa / REC | mani / silenzio / tutti gli HOLD |
| Frecce | pagine, preset; cursori: ottava, accordature |

| SMK-25 | OCTO |
| --- | --- |
| Pad, banco A | voci 1–8, con la dinamica |
| Pad, banco B | HOLD 1–8 |
| Tasti (ORGANICO) | bianchi Do–Do: voci 1–8; bianchi dopo: HOLD 1–7; neri: coppie |
| Tasti (NOTE 4, NOTE 8) | note |
| Manopole 1–8 | gli otto parametri della pagina |
| Strisce pitch / mod | ±2 semitoni su tutto / pressione |
| PLAY / STOP / REC | mani / ferma, poi silenzio / tutti gli HOLD |
| << >> , pedale | preset, HOLD |

## MIDI

Da USB e dalla presa TRS, su tutti i canali o su uno solo.

| Messaggio | Effetto |
| --- | --- |
| Note 36–43 | voci 1–8 (ORGANICO) |
| Note 44–51 | HOLD 1–8 (ORGANICO) |
| Tasti bianchi 60–72 | voci 1–8 (ORGANICO) |
| Tutte le note | nei modi NOTE 4 e NOTE 8 |
| CC 1, aftertouch | pressione |
| CC 64 | HOLD |
| CC 120, 123 | silenzio |
| Program Change 1–48 | i preset |

| CC | Parametri | CC | Parametri |
| --- | --- | --- | --- |
| 20–27 | TUNE 1–8 | 65–67 | DELAY 2, RITORNO, MIX |
| 28–35 | LEVEL 1–8 | 68–71 | MOD DELAY 1, 2, CHI MUOVE, SCAMBIO |
| 36–43 | MOD 1–8 | 72–75 | DRIVE, MIX, TONO, RETROAZIONE |
| 44–47 | FORMA | 76–79 | MANI, DURATA, CASO TUNE, DERIVA |
| 48–51 | INCROCIO | 80–82 | VOLUME, LARGHEZZA, TASTI |
| 52–55 | SORGENTE | 84 | DELAY 1 |
| 56–59 | TEMPO | | |
| 60–63 | LFO A, LFO B, UNIONE, VIBRATO | | |

## Limiti

- Nell'emulatore il motore usa 2,8 ms per blocco audio su 5,8, con otto voci e quasi tutto al massimo. Sull'FM-1 vero ogni tanto si vede un picco di CPU, senza conseguenze gravi: da guardare per la prossima versione. Il carico si legge in SISTEMA.
- Lo scambio dei preset via USB è ancora da confermare sull'FM-1 vero.
- Niente sincronia al clock MIDI. Un solo controller per porta.
- Lo schermo è solo in italiano.

## Compilare

Servono la toolchain JieLi (`tools/get_toolchain.sh`) e lo SDK AC79.

    ./build.sh --release 0.2.0            # build/octo-0.2.0.fwsc
    APP_VER=0.2.0 sh web/build_wasm.sh    # il simulatore
    python3 web/make_page.py 0.2.0        # web/octo-editor.html

Prove sul computer:

    mkdir -p build/host
    cc -O2 -DDINGHY_HOST -DAPP_VER='"0.2.0"' -Ifirmware/src -Ifirmware/gen -o build/host/octo firmware/src/octo.c
    python3 tests/presets.py              # livelli, continua, code; tutte le combinazioni al massimo
    python3 tests/shots.py                # le schermate
    node tests/sysex.mjs                  # i preset via SysEx
    node tests/ctl.mjs                    # i profili SMC-Mixer e SMK-25
    cc -fsanitize=address,undefined -Ifirmware/src/usbhost -o build/host/usb_host tests/usb_host.c && build/host/usb_host   # l'host USB
    python3 tests/web.py file://$PWD/web/octo-editor.html

Il motore è in [`octo_dsp.c`](firmware/src/octo_dsp.c), tutto in numeri interi a 44,1 kHz.

## Licenza e crediti

GPL-3.0, vedi [LICENSE](LICENSE) e [LICENSING.md](LICENSING.md). OCTO usa la piattaforma di [Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) con le modifiche di SLOOP (isod89), [Dinghy](https://github.com/zvenson/dinghy) (zvenson) e nasce da [VIRGO](https://github.com/mongio/virgo-fm1) e [GRANA](https://github.com/mongio/grana-fm1). Bluetooth: [Optimist](https://github.com/w0ts/optimist) (w0ts), con idee da fm1-dock (Joakim Eriksson) e Hortator (DeadActive). Host USB (MPL-2.0): Adrien Tibi, Kerem Kilic, vedi `firmware/src/usbhost/NOTICE`. Provato con [fm1-emu](https://github.com/joakimeriksson/fm1-emu) (Joakim Eriksson). Scritto con l'aiuto di Claude.

Non è legato né approvato da SOMA Laboratory o M-VAVE.
