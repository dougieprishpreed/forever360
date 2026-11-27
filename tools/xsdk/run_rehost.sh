#!/usr/bin/env bash
# Runs the re-hosted game on the ppc64 test host under qemu-ppc64 (no window, no audio: nothing takes focus).
#   wsl.exe -d CTR360-XSDK --exec bash /mnt/f/.../forever360/tools/xsdk/run_rehost.sh <name> [seconds] [VAR=value ...]
# Log: forever360/work/run/<name>/rehost.log (stdout and stderr).
set -uo pipefail
NAME=${1:?name}; SECS=${2:-60}; shift 2 || true
ROOT=/mnt/f/downloads/temp/python/hermes/forever360
OUT="$ROOT/work/run/$NAME"
mkdir -p "$OUT"
cd "$OUT"
env "$@" timeout $((SECS + 20)) qemu-ppc64 -cpu power9 /opt/forever360-xsdk/build-linux64/f360 \
	"$ROOT/work/elf/EBOOT.elf" "$ROOT/work/rehost/rehost.bin" "$ROOT/Katamari Forever [BLUS30336]" "$SECS" \
	> "$OUT/rehost.log" 2>&1
echo "exit $? ($NAME)"
