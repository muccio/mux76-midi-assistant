# Manuale d'Uso — mux76 MIDI Assistant (v0.1.0)

Benvenuto nel manuale ufficiale di **mux76 MIDI Assistant**, plugin **VST3 nativo per macOS** progettato per assistere compositori, producer e musicisti nella scoperta di scale, costruzione di progressioni armoniche, voice-leading automatico, arpeggi/motion e performance MIDI live.

---

## Indice

1. [Requisiti di sistema e installazione su macOS](#1-requisiti-di-sistema-e-installazione-su-macos)
2. [Configurazione del routing MIDI nella DAW](#2-configurazione-del-routing-midi-nella-daw)
3. [Panoramica dell'interfaccia e Barra Header](#3-panoramica-dellinterfaccia-e-barra-header)
4. [Scheda Browse & Detect](#4-scheda-browse--detect)
5. [Scheda Create & Suggest](#5-scheda-create--suggest)
6. [Scheda Arrange & Motion](#6-scheda-arrange--motion)
7. [Barra Main Progression e Tastiera Interattiva](#7-barra-main-progression-e-tastiera-interattiva)
8. [Capture MIDI, Drag & Drop ed Export/Import](#8-capture-midi-drag--drop-ed-exportimport)
9. [Risoluzione dei problemi (Troubleshooting)](#9-risoluzione-dei-problemi-troubleshooting)

---

## 1. Requisiti di sistema e installazione su macOS

### Requisiti minimi
- **Sistema operativo:** macOS 12.0 (Monterey) o successivo.
- **Architettura:** Universal Binary nativo per **Apple Silicon (`arm64`)** e **Intel (`x86_64`)**.
- **Host compatibili:** qualsiasi DAW o host macOS con supporto **VST3** (Ableton Live, Reaper, Cubase/Nuendo, Studio One, Bitwig Studio, FL Studio, Maschine, ecc.).

### Installazione
1. Decomprimi il file `mux76-MIDI-Assistant-v0.1.0-macOS-VST3.zip`.
2. Copia il bundle **`mux76 MIDI Assistant.vst3`** nella cartella VST3 di macOS:
   - **Solo utente corrente:** `~/Library/Audio/Plug-Ins/VST3/`
   - **Tutti gli utenti (richiede password admin):** `/Library/Audio/Plug-Ins/VST3/`
3. Apri la tua DAW e avvia la scansione dei plugin VST3. Troverai il plugin sotto il produttore **`mux76`** con il nome **`mux76 MIDI Assistant`**.

> **Nota Gatekeeper (build ad-hoc):** se macOS mostra un avviso di sviluppatore non identificato su una release open-source non notarizzata, puoi autorizzare il bundle da *Impostazioni di Sistema > Privacy e sicurezza* oppure rimuovere l'attributo quarantine dal Terminale:
> ```bash
> xattr -cr "/Library/Audio/Plug-Ins/VST3/mux76 MIDI Assistant.vst3"
> ```

---

## 2. Configurazione del routing MIDI nella DAW

`mux76 MIDI Assistant` include un **synth di anteprima interno** per ascoltare subito accordi e motion, ma il suo utilizzo principale è inviare **MIDI Out** verso altri strumenti virtuali (synth, pianoforti, sampler, hardware esterno).

- **Modalità ascolto rapido:** inserisci `mux76 MIDI Assistant` su una traccia strumento e seleziona `Warm EP`, `Felt Pad` o `Crystal Pluck` nel menu del synth nell'header.
- **Modalità pilotaggio strumenti esterni (MIDI Out):** imposta il menu del synth su **`MIDI Only (Mute)`** e indirizza l'uscita MIDI della traccia verso la traccia del tuo synth preferito:
  - **Ableton Live:** crea una traccia MIDI A con `mux76 MIDI Assistant`. Crea una traccia MIDI B con il tuo synth, imposta *MIDI From* = traccia A e seleziona *mux76 MIDI Assistant* nel secondo menu a tendina, quindi imposta *Monitor* su *In* o arma la traccia B.
  - **Reaper:** inserisci `mux76 MIDI Assistant` nella stessa catena FX **prima** del tuo strumento virtuale (Reaper inoltra automaticamente il MIDI Out al plugin successivo).
  - **Bitwig Studio:** inserisci `mux76 MIDI Assistant` direttamente prima dello strumento nella Device Chain.
  - **Cubase / Studio One:** carica `mux76 MIDI Assistant` su una traccia strumento e seleziona `mux76 MIDI Assistant - MIDI Out` come ingresso MIDI della traccia di destinazione.

---

## 3. Panoramica dell'interfaccia e Barra Header

La finestra del plugin è ridimensionabile liberamente (`960×640` fino a `1600×1020`) ed è divisa in 4 fasce:

1. **Header superiore:** controlli di trasporto, sync, Capture MIDI, Panic e synth di anteprima.
2. **Barra delle schede:** `Browse & Detect`, `Create & Suggest`, `Arrange & Motion`.
3. **Area di lavoro attiva:** cambia in base alla scheda scelta.
4. **Sezione inferiore persistente:** **Main Progression** (sempre visibile) + **Tastiera vettoriale a 5 ottave** (`C1–C6`).

### Controlli dell'Header
- **Play / Stop:** avvia o arresta la riproduzione della *Main Progression*.
- **Loop:** ripete ciclicamente la progressione.
- **DAW Sync:** quando attivo, il plugin segue automaticamente BPM, play/stop e posizione PPQ della DAW. Quando disattivato, utilizza il clock interno.
- **BPM:** visualizza il tempo corrente (dalla DAW in sync o dal clock interno).
- **Capture MIDI / Stop Cap:** registra in tempo reale tutte le note MIDI emesse dal plugin (da click, tastiera, Bind, Keys Lock o sequencer).
- **Drag Cap .mid:** trascina questo pulsante direttamente su una traccia MIDI della DAW per importare la registrazione appena catturata.
- **Save .mid:** salva la registrazione catturata come file Standard MIDI (`.mid`).
- **Synth Preset (`Warm EP` / `Felt Pad` / `Crystal Pluck` / `MIDI Only`), `Tone` (Cutoff) e `Vol`:** modellano il suono di anteprima interno o silenziano l'audio per lavorare solo in MIDI.
- **Panic:** invia immediatamente `All Notes Off` (CC 123) e spegne tutte le note bloccate e le voci del synth.

---

## 4. Scheda Browse & Detect

### Selezione Scala e Accordi Diatonici
- **Root (`C..B`)** e **Scala** (16 scale complete con indicazione del *Mood*): generano automaticamente i pad degli accordi diatonici della scala scelta con il relativo grado in numeri romani (`I`, `ii`, `iii`, `IV`, `V`, `vi`, `vii°`).
- **Color (`Triads`, `Sevenths`, `Ninths`, `Sus / Add9`, `Sixths`, `Open / Power`):** arricchisce istantaneamente tutti gli accordi della scala con estensioni e colori armonici.
- **Oct (`2..6`):** imposta l'ottava di riferimento degli accordi.
- **Bind Scale:** attiva il *Chord Binding* direttamente sui gradi della scala corrente.
- **Interazione sui pad:**
  - **Click sinistro (tieni premuto):** ascolta l'accordo e selezionalo come riferimento per *Suggest / Create*.
  - **Pulsante `+` in alto a destra del pad:** aggiunge l'accordo in coda alla *Main Progression*.

### Detect MIDI (Riconoscimento Accordi e Scale)
1. Premi **`Detect MIDI`** (diventa *Listening MIDI...*) e suona accordi sulla tua tastiera MIDI o avvia una clip MIDI dalla DAW; in alternativa premi **`Import .mid`** per analizzare un file MIDI esistente.
2. Gli accordi riconosciuti compaiono nei pad in basso insieme alle **3 scale più compatibili** (con punteggio di corrispondenza).
3. Usa **`Apply Top Scale`** per impostare subito la scala migliore rilevata, oppure **`Add All to Prog`** per trasferire tutti gli accordi rilevati nella *Main Progression*.
4. **`Clear`** azzera la lista degli accordi rilevati.

---

## 5. Scheda Create & Suggest

### Circle of Fifths (Circolo delle Quinte)
- **Anello esterno (ciano):** tonalità Maggiori (`C`, `G`, `D`, `A`, `E`, `B`, `F#`, `Db`, `Ab`, `Eb`, `Bb`, `F`).
- **Anello interno (viola):** relative Minori (`Am`, `Em`, `Bm`, ...).
- Un click su qualsiasi settore cambia la scala attiva e riproduce l'accordo di tonica in anteprima.

### Suggest Engine
Mostra fino a 12 suggerimenti armonici calcolati a partire dall'**accordo selezionato** (click su qualsiasi pad nella scala o nella *Main Progression*):
- **Verde (*Diatonic*):** gradi stabili della scala attiva ordinati per forza funzionale.
- **Viola (*Borrowed*):** accordi presi in prestito tramite *Modal Interchange* dalla scala parallela.
- **Rosa (*Adventurous*):** dominanti secondarie (`V7/x`), sostituzioni di tritono (`bII7`), trasformazioni Neo-Riemannian e medianti cromatiche.
- Il menu in alto consente di filtrare per `All`, `Diatonic Only`, `Borrowed` o `Adventurous`.

### Neo-Riemannian & Chromatic Mediants
Genera 8 trasformazioni armoniche avanzate dall'accordo selezionato:
- **Neo-Riemannian:** `P` (Parallel), `L` (Leading-Tone), `R` (Relative), `Slide`, `HexPole` (Hexatonic Pole).
- **Medianti Cromatiche:** `-M3`, `+m3`, `+M3`.
Premi il pad per ascoltare o `+` per inserirlo nella *Main Progression*.

---

## 6. Scheda Arrange & Motion

### Controlli Performance & Motion
- **Voicing:** sceglie il profilo di *Voice Leading* automatico applicato agli accordi (`Off`, `Dynamic`, `Dynamic C2-B3`, `Dynamic C3-B4`, `Open`, `Drop 2`, `Drop 3`, `Guitar`).
- **Motion:** trasforma gli accordi della progressione in pattern ritmici/melodici live:
  - `Off (Block Chord)`, `Arp Up`, `Arp Down`, `Arp Up-Down`, `Strum Up`, `Strum Down`, `Rhythmic Pulse`, `Bass + Chord`.
- **Rate:** divisione ritmica del Motion (`1/4`, `1/8`, `1/16`, `1/8 Triplet`), agganciata al BPM della DAW.
- **Humanize (`0–100%`):** aggiunge micro-variazioni controllate di timing e velocity per un feel più naturale.
- **Keys Lock (6 modalità):** rimappa le note suonate fuori dall'area di Bind per restare sempre in tonalità:
  - *Scale Notes Mapped* / *Scale Notes Only*: aggancia ogni nota fuori scala alla nota più vicina della scala attiva.
  - *Scale White Keys*: mappa i gradi della scala sui soli tasti bianchi (tasti neri disattivati).
  - *Chord Notes*: mappa sui tasti bianchi solo le note dell'ultimo accordo triggerato.
  - *Chord Extensions*: mappa le note dell'accordo più le estensioni (`9ª`, `11ª`, `13ª`).
  - *Chord Scales*: adatta dinamicamente la scala sui tasti bianchi in base all'ultimo accordo suonato.
- **Bind Target / Bind Layout / Bind Start:**
  - *Bind Target*: `Off`, `Main Progression` oppure `Current Scale`.
  - *Bind Layout*: `White Keys` (solo tasti bianchi), `All Keys` (cromatico), `Scale Keys Only`.
  - *Bind Start*: nota iniziale dell'area di trigger (`C1`, `C2`, `C3`, `C4`; default `C2`).
- **Keyswitches (`C1–G1`):** se attivo, premere una nota da `C1` a `G1` (evidenziate in verde sulla tastiera) cambia istantaneamente il profilo di *Voicing* durante la performance.
- **Transpose (`-12 .. +12 st`):** trasposizione globale in semitoni dell'uscita accordi.

### Modifica Slot Progressione e Salvataggio
Seleziona uno slot nella barra inferiore **Main Progression** per modificarlo:
- **Durata:** `1/2 Bar (2 beats)`, `1 Bar (4 beats)`, `2 Bars (8 beats)`.
- **Inv - / Inv +:** applica rivolti verso il basso o verso l'alto (`-2 .. +2`).
- **< Move / Move >:** sposta lo slot nella sequenza.
- **Duplicate / Delete / Clear Prog:** duplica, rimuove lo slot o svuota l'intera progressione.
- **Export .mid:** esporta l'intera *Main Progression* (con voicing e motion applicati) come Standard MIDI File.
- **Save JSON / Load JSON:** salva o ricarica lo stato completo del progetto in formato JSON aperto e leggibile.

---

## 7. Barra Main Progression e Tastiera Interattiva

### Main Progression (sempre visibile)
- Mostra tutti gli accordi della progressione corrente (fino a 16 slot).
- Il bordo **ambra** indica lo slot selezionato per editing/Suggest; lo sfondo **ciano** indica lo slot attualmente in riproduzione.
- **`Bind Prog`** attiva rapidamente il *Chord Binding* sulla progressione.
- **`Drag Prog .mid`** permette di trascinare direttamente l'intera progressione (comprensiva di voicing e motion) come clip MIDI nella tua DAW.

### Tastiera Vettoriale (C1–C6)
Codifica cromatica in tempo reale:
- **Pallino ciano:** nota appartenente alla scala attiva.
- **Tasto illuminato ciano:** nota attualmente in riproduzione.
- **Tasto/pallino ambra:** tasto assegnato a *Chord Binding*.
- **Tasto/quadratino verde:** *Keyswitch* di selezione Voicing (`C1–G1`).
- Puoi anche cliccare direttamente sui tasti con il mouse per testare note singole.

---

## 8. Capture MIDI, Drag & Drop ed Export/Import

- **Drag & Drop diretto:** usa **`Drag Prog .mid`** (per la sequenza della *Main Progression*) o **`Drag Cap .mid`** (dopo aver registrato con *Capture MIDI*) trascinando il pulsante sulla timeline della DAW.
- **Salvataggio stato progetto DAW:** tutti i parametri (scala, progressione, durate, rivolti, voicing, motion, bind, Keys Lock, synth) sono salvati automaticamente all'interno del progetto della tua DAW tramite persistenza VST3 JSON.

---

## 9. Risoluzione dei problemi (Troubleshooting)

- **Non sento audio:** controlla che il menu synth nell'header non sia su `MIDI Only (Mute)` e che il cursore `Vol` sia alzato. Se stai pilotando uno strumento esterno nella DAW, verifica che la traccia di destinazione riceva MIDI da `mux76 MIDI Assistant`.
- **La progressione non parte quando premo Play nella DAW:** verifica che **`DAW Sync`** sia attivo nell'header e che la *Main Progression* contenga almeno uno slot.
- **Note bloccate / sostenute:** premi il pulsante rosso **`Panic`** nell'header.
- **Il plugin non compare nella DAW:** verifica che `mux76 MIDI Assistant.vst3` sia copiato in `/Library/Audio/Plug-Ins/VST3/` o `~/Library/Audio/Plug-Ins/VST3/`, che la DAW supporti VST3 (nota: Logic Pro supporta nativamente solo Audio Units e richiede un wrapper VST3 oppure una DAW compatibile VST3) e riesegui la scansione dei plugin.
