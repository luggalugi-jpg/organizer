#!/usr/bin/env bash
# Richtet PlatformIO in einer Umgebung ein, in der die PlatformIO-Registry gesperrt ist
# (z. B. Claudes Cloud-Arbeitsbereich). Alle Pakete kommen von GitHub.
# Auf einem normalen PC reicht: pip install platformio
set -euo pipefail
pip install -q --break-system-packages platformio scons 2>/dev/null || pip install -q platformio scons
PK=~/.platformio/packages
mkpkg() { # dir name version owner
  printf '{"name":"%s","version":"%s"}\n' "$2" "$3" > "$1/package.json"
  printf '{"type":"tool","name":"%s","version":"%s","spec":{"owner":"%s","id":null,"name":"%s","requirements":null,"uri":null}}\n' "$2" "$3" "$4" "$2" > "$1/.piopm"
}
mkdir -p "$PK" /tmp/pio_dl
REL=https://github.com/espressif/crosstool-NG/releases/download/esp-14.2.0_20241119
for t in xtensa-esp-elf:toolchain-xtensa-esp-elf riscv32-esp-elf:toolchain-riscv32-esp; do
  src=${t%%:*}; dst=${t##*:}
  if [ ! -x "$PK/$dst/bin/${src}-gcc" ] && [ ! -d "$PK/$dst/bin" ]; then
    curl -sSL -o /tmp/pio_dl/$src.tar.xz "$REL/$src-14.2.0_20241119-x86_64-linux-gnu.tar.xz"
    mkdir -p "$PK/$dst" && tar xJf /tmp/pio_dl/$src.tar.xz -C "$PK/$dst" --strip-components=1
  fi
  mkpkg "$PK/$dst" "$dst" "14.2.0+20241119" platformio
done
# SCons als lokales Kernpaket
SC=$(python3 -c "import SCons,os;print(os.path.dirname(SCons.__file__))")
mkdir -p "$PK/tool-scons/scons-local" && rm -rf "$PK/tool-scons/scons-local/SCons" && cp -r "$SC" "$PK/tool-scons/scons-local/"
cat > "$PK/tool-scons/scons.py" <<'PY'
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "scons-local"))
import SCons.Script
SCons.Script.main()
PY
mkpkg "$PK/tool-scons" tool-scons 4.41101.0 platformio
# Platzhalter (wird für den Build nicht gebraucht)
mkdir -p "$PK/tool-mklittlefs" && mkpkg "$PK/tool-mklittlefs" tool-mklittlefs 3.2.0 tasmota
# Plattform laden und GDB optional machen
cd "$(dirname "$0")/.."
pio pkg install -e es3c40p -p "$(grep '^platform' platformio.ini | cut -d= -f2- | xargs)" >/dev/null 2>&1 || true
for f in ~/.platformio/platforms/espressif32*/platform.py; do
  sed -i 's/self.packages\[gdb_package\]\["optional"\] = False/self.packages[gdb_package]["optional"] = True/' "$f"
done
echo "PlatformIO bereit. Bauen mit: tools/build.sh \"Notiz\""
