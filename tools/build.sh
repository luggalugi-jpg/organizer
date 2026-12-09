#!/usr/bin/env bash
# Baut eine neue Firmware-Version und legt sie in firmware/ ab.
# Aufruf:  tools/build.sh "Was ist neu"
# Danach committen und pushen -> der Organizer installiert das Update selbst.
set -euo pipefail
cd "$(dirname "$0")/.."
NOTES="${1:-Verbesserungen}"
VF=Organizer/version.h
OLD=$(grep -E '^#define FW_BUILD' "$VF" | awk '{print $3}')
NEW=$((OLD + 1))
DATE=$(TZ=Europe/Berlin date +%Y-%m-%d)
cat > "$VF" <<V
#pragma once
// Wird von tools/build.sh automatisch hochgezählt.
#define FW_BUILD   $NEW
#define FW_VERSION "$NEW ($DATE)"
V
pio run -e es3c40p
BIN=.pio/build/es3c40p/firmware.bin
mkdir -p firmware
cp "$BIN" firmware/organizer.bin
MD5=$(md5sum firmware/organizer.bin | cut -d' ' -f1)
SIZE=$(stat -c %s firmware/organizer.bin)
python3 - "$NEW" "$NEW ($DATE)" "$MD5" "$SIZE" "$NOTES" > firmware/version.json <<'PY'
import json, sys
b, v, md5, size, notes = sys.argv[1:6]
print(json.dumps({"build": int(b), "version": v, "md5": md5, "size": int(size), "notes": notes}, ensure_ascii=False, indent=2))
PY
echo "Fertig: Build $NEW, $SIZE Bytes, MD5 $MD5"
