#!/bin/bash
# Builds FFmpeg, libplacebo and libmpv for the Linux build of the app.
#
# FFmpeg gets the patches in patches/ffmpeg, the same patches as the Switch build. The FFmpeg of a
# Linux distribution does not have them, and then the captions of some channels show as broken text.
# mpv needs a newer libplacebo than most distributions have, so the script builds it too.
#
# Usage: scripts/build-linux-deps.sh
# Output: build-deps/linux-<arch> (include, lib, lib/pkgconfig)
#
# The script needs meson 1.3 or newer, ninja, nasm, git and the -dev packages of the libraries
# that mpv uses (see packaging/linux/Dockerfile). It does nothing when the output is up to date
# with this script and the patches.

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEPS="$ROOT/build-deps"
PREFIX="$DEPS/linux-$(uname -m)"
WORK="$DEPS/linux-src-$(uname -m)"

FFMPEG_VERSION=7.1
FFMPEG_SHA256=40973d44970dbc83ef302b0609f2e74982be2d85916dd2ee7472d30678a7abe6
LIBPLACEBO_TAG=v7.387.0
LIBPLACEBO_COMMIT=275f7dea27924cdd34ab2e6c20e448b6bc4fab65
MPV_TAG=v0.42.0
MPV_COMMIT=b0841e8c4d156b8403dc1876c4cbd9011eb583f3

sha256() {
    if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

# The stamp records the inputs of the build. A change of the script or a patch makes a new build.
STAMP_TEXT=$(cat "$0" "$ROOT"/patches/ffmpeg/*.patch | (command -v sha256sum >/dev/null && sha256sum || shasum -a 256) | cut -d' ' -f1)
if [ -f "$PREFIX/.stamp" ] && [ "$(cat "$PREFIX/.stamp")" = "$STAMP_TEXT" ]; then
    echo "The Linux libraries are up to date: $PREFIX"
    exit 0
fi

# Clones a tag with its submodules, and stops when the tag is not on the expected commit.
clone() {
    local url=$1 tag=$2 commit=$3 dir=$4
    rm -rf "$dir"
    git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$tag" --recurse-submodules --shallow-submodules "$url" "$dir"
    if [ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]; then
        echo "The tag $tag of $url is not on commit $commit." >&2
        exit 1
    fi
}

mkdir -p "$WORK"
rm -rf "$PREFIX"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

# FFmpeg, with the patches of this project.
TARBALL="$WORK/ffmpeg-$FFMPEG_VERSION.tar.xz"
if [ ! -f "$TARBALL" ] || [ "$(sha256 "$TARBALL")" != "$FFMPEG_SHA256" ]; then
    echo "Download FFmpeg $FFMPEG_VERSION"
    curl -fsSL "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VERSION.tar.xz" -o "$TARBALL.part"
    mv "$TARBALL.part" "$TARBALL"
fi
if [ "$(sha256 "$TARBALL")" != "$FFMPEG_SHA256" ]; then
    echo "The checksum of $TARBALL is not correct." >&2
    exit 1
fi
rm -rf "$WORK/ffmpeg-$FFMPEG_VERSION"
tar -xJf "$TARBALL" -C "$WORK"
(
    cd "$WORK/ffmpeg-$FFMPEG_VERSION"
    for file in "$ROOT"/patches/ffmpeg/*.patch; do
        echo "Apply $(basename "$file")"
        patch -Np1 -i "$file"
    done
    # The app plays streams. It does not encode or write files, and it does not need the programs.
    ./configure --prefix="$PREFIX" --enable-gpl --enable-shared --disable-static \
        --disable-programs --disable-doc --disable-debug \
        --disable-encoders --disable-muxers --disable-outdevs --disable-indevs \
        --enable-vaapi
    make -j"$JOBS"
    make install
)

# libplacebo, with OpenGL only.
clone https://code.videolan.org/videolan/libplacebo.git "$LIBPLACEBO_TAG" "$LIBPLACEBO_COMMIT" "$WORK/libplacebo"
meson setup "$WORK/libplacebo/build" "$WORK/libplacebo" --prefix="$PREFIX" --libdir=lib --buildtype=release \
    -Dvulkan=disabled -Dopengl=enabled -Dd3d11=disabled -Dglslang=disabled -Dshaderc=disabled \
    -Dlcms=disabled -Ddovi=disabled -Dlibdovi=disabled -Dunwind=disabled -Dxxhash=disabled \
    -Ddemos=false -Dtests=false -Dbench=false -Dfuzz=false
meson install -C "$WORK/libplacebo/build"

# libmpv. The app uses the render API of libmpv, so mpv needs no window, no player program and
# no scripts.
clone https://github.com/mpv-player/mpv.git "$MPV_TAG" "$MPV_COMMIT" "$WORK/mpv"
meson setup "$WORK/mpv/build" "$WORK/mpv" --prefix="$PREFIX" --libdir=lib --buildtype=release \
    -Dlibmpv=true -Dcplayer=false -Dtests=false -Dfuzzers=false -Dbuild-date=false \
    -Dlua=disabled -Djavascript=disabled -Dcplugins=disabled \
    -Dlibarchive=disabled -Dlibbluray=disabled -Ddvdnav=disabled -Dcdda=disabled -Ddvbin=disabled \
    -Drubberband=disabled -Dvapoursynth=disabled -Dvulkan=disabled -Dshaderc=disabled -Dspirv-cross=disabled \
    -Dsdl2-audio=disabled -Dsdl2-video=disabled -Dsdl2-gamepad=disabled \
    -Dmanpage-build=disabled -Dhtml-build=disabled -Dpdf-build=disabled \
    -Dpulse=enabled -Dalsa=enabled -Dvaapi=enabled
meson install -C "$WORK/mpv/build"

echo "$STAMP_TEXT" >"$PREFIX/.stamp"
echo "Linux libraries: $PREFIX"
