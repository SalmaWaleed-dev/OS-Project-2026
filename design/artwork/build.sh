#!/bin/sh
set -eu
source_dir=$(CDPATH='' cd -- "$(dirname "$0")" && pwd)
project=$(CDPATH='' cd -- "$source_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f "$tmp"/*.pam "$tmp/reference.rgb" "$tmp/extract"; rmdir "$tmp"' EXIT
cd "$tmp"
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -pedantic "$source_dir/extract.cpp" -o extract
magick "$project/design/UI_REFERENCE.webp" -depth 8 rgb:reference.rgb
./extract
for name in rail home setup; do
    magick "$name.pam" -strip -depth 8 "PNG24:$project/resources/images/$name.png"
done
for name in nexora small; do
    magick "$name.pam" -strip -depth 8 "PNG32:$project/resources/logo/$name.png"
done
magick "$project/resources/logo/nexora.png" -background none -gravity center -extent 144x144 \
    -define icon:auto-resize="128,64,48,32,24,16" "$project/resources/icons/Nexora.ico"
