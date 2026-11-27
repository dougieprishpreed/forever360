#!/usr/bin/env bash
# Syntax-checks every ps3recomp runtime/library source with the xsdk compiler (big-endian, 32-bit, newlib +
# pthreads) and tallies the errors, to size the console port of the runtime.
#   wsl.exe -d CTR360-XSDK --exec bash /mnt/f/.../forever360/tools/xsdk/survey_runtime.sh
# Output: /opt/forever360-xsdk/survey/{per_file.txt,errors.txt}; a summary on stdout.
set -uo pipefail
ROOT=/mnt/f/downloads/temp/python/hermes/forever360
SRC=/opt/forever360-xsdk/survey/src
OUT=/opt/forever360-xsdk/survey
TC=/opt/ctr360-xsdk/toolchain/bin/powerpc-xsdk-elf-
XSDK=/opt/forever360-xsdk/deps/xsdk
mkdir -p "$OUT"
rm -rf "$SRC"; mkdir -p "$SRC"
cp -r "$ROOT/deps/ps3recomp/include" "$ROOT/deps/ps3recomp/runtime" "$ROOT/deps/ps3recomp/libs" "$ROOT/deps/ps3recomp/third_party" "$SRC/"
cd "$SRC"
INC="-Iinclude -I$XSDK/include"
for d in system filesystem input audio video network spurs sync codec font misc; do INC="$INC -Ilibs/$d"; done
INC="$INC -Iruntime/spu -Iruntime/ppu -Iruntime/memory -Iruntime/syscalls -Iruntime/platform"
FLAGS="-fsyntax-only -mcpu=cell -fno-pic -O0 -w -D_GNU_SOURCE -DPS3RECOMP_XSDK=1"
: > "$OUT/per_file.txt"; : > "$OUT/errors.txt"
mapfile -t files < <(find libs runtime -name '*.c' -o -name '*.cpp' | grep -v -E '/tests/|metal|d3d12|vulkan|_msl|spirv|/runtime/host/' | sort)
for f in "${files[@]}"; do
	case "$f" in *.cpp) cc="${TC}g++ -std=gnu++20";; *) cc="${TC}gcc -std=gnu17";; esac
	err=$($cc $FLAGS $INC "$f" 2>&1 | grep -E ': (fatal )?error:' )
	n=$(printf '%s' "$err" | grep -c 'error:' || true)
	echo "$n $f" >> "$OUT/per_file.txt"
	[ -n "$err" ] && printf '%s\n' "$err" >> "$OUT/errors.txt"
done
echo "files: ${#files[@]}, clean: $(awk '$1==0' "$OUT/per_file.txt" | wc -l)"
echo "--- most errors"; sort -rn "$OUT/per_file.txt" | head -15
echo "--- top error kinds"
sed -E 's/^[^:]+:[0-9]+:[0-9]+: //; s/'"'"'[^'"'"']*'"'"'/X/g' "$OUT/errors.txt" | sort | uniq -c | sort -rn | head -25
