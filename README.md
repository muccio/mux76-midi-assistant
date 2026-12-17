# mux76 MIDI Assistant

**Plugin VST3 nativo per macOS (C++20 + JUCE 8)** — assistente armonico e MIDI real-time per la composizione di scale, accordi, modulazioni, voice-leading, arpeggi/motion e performance live nella tua DAW.

- **100% nativo C++20 / JUCE 8** (zero WebView, zero dipendenze runtime esterne)
- **Solo VST3** (Universal Binary macOS `arm64` Apple Silicon + `x86_64` Intel)
- **Core armonico modulare e testato** (`libs/harmonic_core`, C++20 puro + unit test CTest)
- **Synth di anteprima integrato** (`Warm EP`, `Felt Pad`, `Crystal Pluck`, oppure `MIDI Only`) + **MIDI Out** verso qualsiasi strumento virtuale della DAW

---

## Funzionalità principali (v0.1.0)

- **Browse & Scale Engine:** 16 scale (Ionian, Natural/Harmonic/Melodic Minor, modi greci, Phrygian Dominant, Double Harmonic, Pentatoniche, Blues, Whole Tone, Diminished) con colori diatonici (`Triads`, `7ths`, `9ths`, `Sus/Add9`, `6ths`, `Power`).
- **Detect MIDI:** riconoscimento accordi in tempo reale da controller/DAW o tramite import di file `.mid`, con ranking automatico delle scale più compatibili e aggiunta rapida alla progressione.
- **Create & Suggest:**
  - **Circle of Fifths** vettoriale interattivo (anello esterno Maggiore, interno Minore relativo).
  - **Suggest Engine** contestuale (*Diatonic*, *Borrowed / Modal Interchange*, *Adventurous*).
  - **Trasformazioni Neo-Riemannian** (`P`, `L`, `R`, `Slide`, `HexPole`) e **Medianti Cromatiche** (`±m3`, `±M3`).
- **Arrange, Voice Leading & Motion:**
  - **Main Progression** fino a 16 slot con durata configurabile, rivolti, riordino e salvataggio/caricamento JSON.
  - **8 profili di Voicing:** `Off`, `Dynamic`, `Dynamic C2-B3`, `Dynamic C3-B4`, `Open`, `Drop 2`, `Drop 3`, `Guitar`.
  - **Motion Engine sincronizzato al BPM della DAW:** `Block Chord`, `Arp Up`, `Arp Down`, `Arp Up-Down`, `Strum Up`, `Strum Down`, `Rhythmic Pulse`, `Bass + Chord` con divisioni `1/4`, `1/8`, `1/16`, `1/8T` e **Humanize**.
- **Performance Live:**
  - **Chord Binding** su `Main Progression` o `Current Scale` (layout *White Keys*, *All Keys*, *Scale Keys*; nota iniziale configurabile).
  - **Keyswitches (`C1–G1`)** per cambiare profilo di voicing al volo.
  - **Keys Lock (6 modalità):** *Scale Notes Mapped*, *Scale Notes Only*, *Scale White Keys*, *Chord Notes*, *Chord Extensions*, *Chord Scales*.
- **Capture MIDI & Export:** cattura continua del MIDI emesso con **Drag & Drop diretto nella DAW** (`Drag Cap .mid`, `Drag Prog .mid`) ed export file Standard MIDI (`.mid`).

---

## Installazione rapida (macOS)

1. Scarica `mux76-MIDI-Assistant-v0.1.0-macOS-VST3.zip` dalla pagina [Releases](../../releases).
2. Decomprimi l'archivio e copia `mux76 MIDI Assistant.vst3` in una delle cartelle standard VST3:
   - Per l'utente corrente: `~/Library/Audio/Plug-Ins/VST3/`
   - Per tutti gli utenti: `/Library/Audio/Plug-Ins/VST3/`
3. Riavvia la DAW ed esegui una scansione plugin VST3.

> Consulta il [Manuale d'Uso completo](docs/MANUALE_USO.md) per la configurazione del routing MIDI nelle DAW (Ableton Live, Reaper, Cubase, Bitwig, Studio One) e la guida dettagliata a ogni controllo.

---

## Build da sorgente (macOS)

Prerequisiti: **Xcode** (Command Line Tools), **CMake >= 3.22**, **Ninja**.

```bash
# Configura e compila (Universal Binary arm64 + x86_64)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DBUILD_TESTING=ON
cmake --build build --parallel

# Esegui i test unitari del motore armonico
ctest --test-dir build --output-on-failure

# Impacchetta la release VST3
./scripts/package_macos_vst3.sh
```

Il bundle generato si trova in:
`build/apps/vst3_plugin/mux76MidiAssistant_artefacts/Release/VST3/mux76 MIDI Assistant.vst3`

---

## Architettura

```text
libs/harmonic_core/   -> Libreria C++20 pura (teoria musicale, scale, accordi, voicing, modulazione, motion, test)
apps/vst3_plugin/     -> Shell VST3 JUCE 8 nativa, synth anteprima lock-free, sequencer DAW Sync, UI vettoriale
docs/MANUALE_USO.md   -> Manuale d'uso completo in italiano
scripts/              -> Script di packaging release macOS VST3
```

## Licenza

Distribuito sotto licenza [MIT](LICENSE).
