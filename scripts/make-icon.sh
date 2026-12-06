#!/usr/bin/env bash
# Makes the icon of the Switch menu: the Channels DVR logo on a blue to purple gradient, 256x256 JPEG.
#
# Usage: make-icon.sh <output.jpg> <fallback.jpg>
#
# The script downloads the logo from getchannels.com, so the repository does not keep a copy of it.
# It needs curl and ImageMagick. On Linux, it also needs rsvg-convert (package librsvg2-bin).
# When a step fails, the script copies <fallback.jpg> to <output.jpg> and shows a warning, so the
# build continues.

set -u

output=$1
fallback=$2
logo_url="https://getchannels.com/a/images/channels-logo.svg"

fail() {
    echo "make-icon.sh: warning: $1. The build uses the fallback icon." >&2
    cp "$fallback" "$output"
    exit 0
}

if command -v magick >/dev/null 2>&1; then
    im=(magick)
elif command -v convert >/dev/null 2>&1; then
    im=(convert)
else
    fail "ImageMagick is not installed"
fi
command -v curl >/dev/null 2>&1 || fail "curl is not installed"

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

curl -fsSL --max-time 30 -o "$work/logo.svg" "$logo_url" || fail "cannot download $logo_url"

# The logo is 61% of the icon width, centered horizontally and a little above the center.
# rsvg-convert renders the SVG when it is installed. ImageMagick on Linux often cannot read SVG
# without it.
if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w 156 -a -o "$work/logo.png" "$work/logo.svg" || fail "cannot render the logo"
else
    "${im[@]}" -background none -density 600 "$work/logo.svg" -resize 156x "$work/logo.png" ||
        fail "cannot render the logo"
fi

# The gradient comes from eight colors at the corners and at the middle of each edge.
"${im[@]}" -size 256x256 xc: -sparse-color Shepards \
    "5,5 #2B3F8F 128,5 #583EA1 249,5 #753BAC 5,128 #3B54A8 249,128 #723AA4 5,249 #334F9A 128,249 #3A438F 249,249 #41317C" \
    "$work/logo.png" -gravity northwest -geometry +50+67 -compose over -composite \
    -quality 92 "$output" || fail "cannot make the icon"

echo "make-icon.sh: wrote $output"
