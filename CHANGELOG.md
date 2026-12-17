# Changelog

Tutte le modifiche rilevanti di **mux76 MIDI Assistant** sono documentate in questo file.

## [0.1.1] - 2026-12-17

### Risolto
- Risolto crash `EXC_BAD_ACCESS` all'apertura della finestra editor in Cubase 15 (e altri host VST3): `setSize()` nel costruttore di `Mux76MidiAssistantEditor` invocava `resized()` prima che `captureDragPill_` e `progDragPill_` fossero allocati.
- Aggiunti null-guard difensivi in `resized()` e `juce::Component::SafePointer` nei callback asincroni di `FileChooser`.
- Eliminato il warning `-Wswitch-enum` su `VoicingProfile::Count`.

## [0.1.0] - 2026-12-17

### Aggiunto
- Prima release pubblica **VST3 nativo macOS** (Universal Binary `arm64` + `x86_64`) sviluppata interamente in C++20 + JUCE 8.
- Libreria pura C++20 `harmonic_core` con suite di test unitari CTest:
  - Catalogo di 16 scale con calcolo accordi diatonici e 6 profili `Color` (`Triads`, `7ths`, `9ths`, `Sus/Add9`, `6ths`, `Power`).
  - Riconoscimento accordi MIDI real-time e da file `.mid` (`Detect MIDI`) con ranking automatico delle scale.
  - Motore `VoiceLeading` con 8 profili (`Off`, `Dynamic`, `Dynamic C2-B3`, `Dynamic C3-B4`, `Open`, `Drop 2`, `Drop 3`, `Guitar`).
  - Motore `ModulationEngine`: suggerimenti contestuali (*Diatonic*, *Borrowed*, *Adventurous*), trasformazioni Neo-Riemannian (`P`, `L`, `R`, `Slide`, `HexPole`), medianti cromatiche e Circolo delle Quinte.
  - Motore `PerformanceEngine`: *Chord Binding*, *Keyswitches* (`C1–G1`), *Keys Lock* (6 modalità), *Motion Engine* (8 pattern ritmici/arpeggio + `Humanize`).
- Interfaccia grafica 100% nativa JUCE 8 con tema dark, Circolo delle Quinte vettoriale, barra *Main Progression* persistente, tastiera interattiva a 5 ottave (`C1–C6`) e Drag & Drop MIDI diretto verso la DAW.
- Synth polifonico di anteprima integrato a 16 voci (`Warm EP`, `Felt Pad`, `Crystal Pluck`, `MIDI Only`).
- Persistenza stato VST3 in JSON, export/import progressioni JSON e Standard MIDI File (`.mid`).
- Manuale d'uso completo in italiano (`docs/MANUALE_USO.md`).
