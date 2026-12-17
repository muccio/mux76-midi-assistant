#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="0.1.0"
VST3_SRC="$ROOT_DIR/build/apps/vst3_plugin/mux76MidiAssistant_artefacts/Release/VST3/mux76 MIDI Assistant.vst3"
DIST_DIR="$ROOT_DIR/dist"
STAGE_DIR="$DIST_DIR/mux76-MIDI-Assistant-v${VERSION}-macOS-VST3"
ZIP_OUT="$DIST_DIR/mux76-MIDI-Assistant-v${VERSION}-macOS-VST3.zip"

if [[ ! -d "$VST3_SRC" ]]; then
    echo "ERROR: Built VST3 bundle not found at: $VST3_SRC" >&2
    exit 1
fi

rm -rf "$STAGE_DIR" "$ZIP_OUT" "$ZIP_OUT.sha256"
mkdir -p "$STAGE_DIR"

cp -R "$VST3_SRC" "$STAGE_DIR/"
cp "$ROOT_DIR/docs/MANUALE_USO.md" "$STAGE_DIR/"
cp "$ROOT_DIR/LICENSE" "$STAGE_DIR/"

cat > "$STAGE_DIR/INSTALL_MACOS.txt" << 'EOF'
mux76 MIDI Assistant v0.1.0 (macOS VST3 Universal Binary)
=========================================================

Installazione:
1. Copia "mux76 MIDI Assistant.vst3" in:
   - ~/Library/Audio/Plug-Ins/VST3/   (solo utente corrente)
   oppure
   - /Library/Audio/Plug-Ins/VST3/    (tutti gli utenti)

2. Riavvia la tua DAW compatibile VST3 (Ableton Live, Reaper, Cubase,
   Bitwig Studio, Studio One, ecc.) ed esegui la scansione plugin.

3. Se macOS blocca l'apertura con Gatekeeper su build ad-hoc:
   xattr -cr "/Library/Audio/Plug-Ins/VST3/mux76 MIDI Assistant.vst3"

Consulta MANUALE_USO.md per la guida completa.
EOF

# Ad-hoc sign the VST3 bundle cleanly for local macOS verification
codesign --force --deep --sign - "$STAGE_DIR/mux76 MIDI Assistant.vst3"
codesign --verify --deep --strict "$STAGE_DIR/mux76 MIDI Assistant.vst3"

echo "=== Binary architectures ==="
file "$STAGE_DIR/mux76 MIDI Assistant.vst3/Contents/MacOS/mux76 MIDI Assistant"

(cd "$DIST_DIR" && ditto -c -k --sequesterRsrc --keepParent "$(basename "$STAGE_DIR")" "$(basename "$ZIP_OUT")")
(cd "$DIST_DIR" && shasum -a 256 "$(basename "$ZIP_OUT")" > "$(basename "$ZIP_OUT").sha256")

echo "=== Packaged Release ==="
ls -lh "$ZIP_OUT" "$ZIP_OUT.sha256"
cat "$ZIP_OUT.sha256"
