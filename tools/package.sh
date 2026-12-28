#!/bin/bash
set -e
cd "$(dirname "$0")/.."
V="${1:?version, e.g. v1.0.0}"
OUT="${2:-builds/released}"
[ -f EBOOT.PBP ] || { echo "build EBOOT.PBP first (make)"; exit 1; }
D="$(mktemp -d)/SPS-$V"
G="$D/PSP/GAME/SPS"
mkdir -p "$G"
cp EBOOT.PBP "$G/"
cp -r data/SPS/. "$G/"
for d in samples projects exports midi templates wavetables; do mkdir -p "$G/$d"; done
printf 'Put your WAV samples here.\r\n' > "$G/samples/put your sounds here.txt"
printf 'Put .mid files here, then use SELECT > Import MIDI.\r\n' > "$G/midi/put midi files here.txt"
sed 's/$/\r/' "docs/HOW TO INSTALL.txt" > "$D/HOW TO INSTALL.txt"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
rm -f "$OUT/SPS-$V.zip"
(cd "$(dirname "$D")" && TZ=UTC zip -qrX "$OUT/SPS-$V.zip" "SPS-$V")
rm -rf "$(dirname "$D")"
ls -la "$OUT"
# Small update zip: just the app, so updating can never overwrite anything a user made or changed.
U="$(mktemp -d)/SPS-$V-update"
mkdir -p "$U/PSP/GAME/SPS"
cp EBOOT.PBP "$U/PSP/GAME/SPS/"
printf 'Update only: copy the PSP folder to your Memory Stick and replace EBOOT.PBP.\r\nYour songs, samples, kits and settings are not touched.\r\n' > "$U/HOW TO UPDATE.txt"
rm -f "$OUT/SPS-$V-update.zip"
(cd "$(dirname "$U")" && TZ=UTC zip -qrX "$OUT/SPS-$V-update.zip" "SPS-$V-update")
rm -rf "$(dirname "$U")"
