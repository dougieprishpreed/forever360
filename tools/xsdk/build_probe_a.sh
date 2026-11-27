#!/usr/bin/env bash
# Builds console probe A in WSL (CTR360-XSDK distro), into /opt/forever360-xsdk/probe_a/build/probe_a.xex.
#   wsl.exe -d CTR360-XSDK --exec bash /mnt/f/downloads/temp/python/hermes/forever360/tools/xsdk/build_probe_a.sh
# The shared toolchain in /opt/ctr360-xsdk stays read only; xsdk is forever360's own checkout.
set -euo pipefail
ROOT=/mnt/f/downloads/temp/python/hermes/forever360
XSDK=/opt/forever360-xsdk/deps/xsdk
TOOLCHAIN_PREFIX=/opt/ctr360-xsdk/toolchain
OUT=/opt/forever360-xsdk/probe_a
FUNC=002537B0
mkdir -p "$OUT"
# forever360's xsdk patches (tools/xsdk/patches), applied once to our own checkout, then libxsdk.a rebuilt.
for patch in "$ROOT"/tools/xsdk/patches/*.patch; do
	if git -C "$XSDK" apply --reverse --check "$patch" 2>/dev/null; then
		continue
	fi
	git -C "$XSDK" apply "$patch"
	echo "applied $(basename "$patch")"
done
make -C "$XSDK" -s build/libxsdk.a TOOLCHAIN="$TOOLCHAIN_PREFIX/bin/powerpc-xsdk-elf-"
# Sources are copied so the build runs on Linux's own file system.
rm -rf "$OUT/src"
mkdir -p "$OUT/src"
cp "$ROOT"/probes/probe_a/* "$OUT/src/"
cp "$ROOT/work/probe_a/lifted_$FUNC.cpp" "$OUT/src/"
# The lifted code's exact VMX semantics header (MIT, byte-order independent).
cp "$ROOT/deps/ps3recomp/runtime/ppu/ppu_vmx.h" "$OUT/src/"
cmake -S "$OUT/src" -B "$OUT/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" \
	-DXSDK_TOOLCHAIN="$TOOLCHAIN_PREFIX" -DCMAKE_BUILD_TYPE=RelWithDebInfo \
	-DLIFTED_SOURCE="$OUT/src/lifted_$FUNC.cpp" -DFUNC_NAME="func_$FUNC" >/dev/null
cmake --build "$OUT/build"
ls -la "$OUT/build/probe_a.xex"
