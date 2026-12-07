#!/bin/bash
# Build in /tmp (no spaces in path: vendored vitaGL's Makefile breaks on "PSVITA Develop"),
# same scheme as Zenonia2-vita. psvita-toolkit build uses this script when present.
set -e

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
SRC_DIR="/tmp/destinia-src"
BUILD_DIR="/tmp/destinia-build"

export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH" # vitaGL's Makefile calls arm-vita-eabi-gcc without a path

mkdir -p "$SRC_DIR" "$BUILD_DIR"
rsync -a --delete --exclude '.*' --exclude '._*' --exclude '/build' --exclude '/decompiled' \
  --exclude '/destinia_extract' --exclude '/ux0_data' --exclude '/logs' \
  --exclude '*.apk' --exclude '*.zip' --exclude '*.o' --exclude 'libvitaGL.a' --exclude 'libvitashark.a' \
  "$PROJECT_DIR/" "$SRC_DIR/"

cd "$BUILD_DIR"
cmake "$SRC_DIR" -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release "$@"
make -j"$(sysctl -n hw.ncpu)"

mkdir -p "$PROJECT_DIR/build"
cp destinia.vpk "$PROJECT_DIR/build/"
cp eboot.bin "$PROJECT_DIR/build/eboot.bin"
echo "Build OK: $PROJECT_DIR/build/destinia.vpk + eboot.bin"
