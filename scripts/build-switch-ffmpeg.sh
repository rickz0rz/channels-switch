#!/bin/bash
# Builds FFmpeg for the Switch with the patches of this project.
#
# The build uses the same FFmpeg release, devkitPro patches and configure flags as the
# switch-ffmpeg 7.1-5 package of devkitPro. Then it applies the patches in patches/ffmpeg.
# The Switch build of the app links these libraries instead of the libraries of the package.
#
# Usage: scripts/build-switch-ffmpeg.sh
# Output: build-deps/ffmpeg-switch (include, lib, lib/pkgconfig)
#
# The script does nothing when the output is up to date with this script and the patches.

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEPS="$ROOT/build-deps"
PREFIX="$DEPS/ffmpeg-switch"
WORK="$DEPS/ffmpeg-src"

FFMPEG_VERSION=7.1
FFMPEG_SHA256=40973d44970dbc83ef302b0609f2e74982be2d85916dd2ee7472d30678a7abe6
# The devkitPro commit that made switch-ffmpeg 7.1-5.
DKP_COMMIT=5cf3a4da7665a04032565a3e788656cb485dd279
DKP_URL="https://raw.githubusercontent.com/devkitPro/pacman-packages/$DKP_COMMIT/switch/ffmpeg"
DKP_PATCHES=(
    "ffmpeg-7.1.patch 1792380b992e3554a4abcddf0d7b395bfd8c118ac7c6e38c8f2fb0d39753a390"
    "tls.patch 57ea7ec8ed26d13d3172d0fd589b7883d22f0c180d50b7434fcc73fb2b3ab7d7"
)

if [ -z "${DEVKITPRO:-}" ]; then
    echo "Set DEVKITPRO, for example: export DEVKITPRO=/opt/devkitpro" >&2
    exit 1
fi

sha256() {
    if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

# Downloads a file, and stops when its checksum is not correct.
fetch() {
    local url=$1 file=$2 expected=$3
    if [ ! -f "$file" ] || [ "$(sha256 "$file")" != "$expected" ]; then
        echo "Download $url"
        curl -fsSL "$url" -o "$file.part"
        mv "$file.part" "$file"
    fi
    if [ "$(sha256 "$file")" != "$expected" ]; then
        echo "The checksum of $file is not correct." >&2
        exit 1
    fi
}

# The stamp records the inputs of the build. A change of the script or a patch makes a new build.
STAMP_TEXT=$(cat "$0" "$ROOT"/patches/ffmpeg/*.patch | (command -v sha256sum >/dev/null && sha256sum || shasum -a 256) | cut -d' ' -f1)
if [ -f "$PREFIX/.stamp" ] && [ "$(cat "$PREFIX/.stamp")" = "$STAMP_TEXT" ]; then
    echo "FFmpeg for the Switch is up to date: $PREFIX"
    exit 0
fi

mkdir -p "$WORK/downloads"
fetch "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VERSION.tar.xz" "$WORK/downloads/ffmpeg-$FFMPEG_VERSION.tar.xz" "$FFMPEG_SHA256"
for entry in "${DKP_PATCHES[@]}"; do
    read -r name checksum <<<"$entry"
    fetch "$DKP_URL/$name" "$WORK/downloads/$name" "$checksum"
done

SRC="$WORK/ffmpeg-$FFMPEG_VERSION"
rm -rf "$SRC"
tar -xJf "$WORK/downloads/ffmpeg-$FFMPEG_VERSION.tar.xz" -C "$WORK"
cd "$SRC"
for entry in "${DKP_PATCHES[@]}"; do
    read -r name _ <<<"$entry"
    patch -Np1 -i "$WORK/downloads/$name"
done
for file in "$ROOT"/patches/ffmpeg/*.patch; do
    echo "Apply $(basename "$file")"
    patch -Np1 -i "$file"
done

# The configure flags of the devkitPro package, with this prefix.
source "$DEVKITPRO/switchvars.sh"
FLAGS='-D__SWITCH__ -D_GNU_SOURCE -O2 -march=armv8-a -mtune=cortex-a57 -mtp=soft -fPIC -ftls-model=local-exec'
./configure --prefix="$PREFIX" --enable-gpl --disable-shared --enable-static \
    --cross-prefix=aarch64-none-elf- --enable-cross-compile \
    --arch=aarch64 --cpu=cortex-a57 --target-os=horizon --enable-pic \
    --extra-cflags="$FLAGS" \
    --extra-cxxflags="$FLAGS" \
    --extra-ldflags="-fPIE -L$PORTLIBS_PREFIX/lib -L$DEVKITPRO/libnx/lib" \
    --disable-runtime-cpudetect --disable-programs --disable-debug --disable-doc --disable-autodetect \
    --enable-asm --enable-neon \
    --disable-avdevice --disable-encoders --disable-muxers \
    --enable-swscale --enable-swresample --enable-network \
    --disable-protocols --enable-protocol=file,http,ftp,tcp,udp,rtmp,tls,httpproxy \
    --enable-zlib --enable-bzlib --enable-libass --enable-libfreetype --enable-libfribidi --enable-libdav1d \
    --enable-libnx --enable-nvtegra

JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
make -j"$JOBS"
rm -rf "$PREFIX"
make install
echo "$STAMP_TEXT" >"$PREFIX/.stamp"
echo "FFmpeg for the Switch: $PREFIX"
