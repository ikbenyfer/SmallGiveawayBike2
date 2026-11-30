#!/bin/bash
# Haalt de kleine libraries op (zie CREDITS.md). Niets hiervan staat in git.
set -euo pipefail
mkdir -p third_party
cd third_party
STB=https://raw.githubusercontent.com/nothings/stb/master
for f in stb_image.h stb_image_write.h stb_easy_font.h; do
  for i in 1 2 3; do curl -fsSL "$STB/$f" -o "$f" && break; sleep 5; done
  test -s "$f"
done
for i in 1 2 3; do curl -fsSL https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.14/cgltf.h -o cgltf.h && break; sleep 5; done
test -s cgltf.h
for i in 1 2 3; do curl -fsSL https://raw.githubusercontent.com/mackron/dr_libs/master/dr_mp3.h -o dr_mp3.h && break; sleep 5; done
test -s dr_mp3.h
# zlib (alleen uitpakken van het ingebouwde NL-kaartpakket)
for i in 1 2 3; do
  curl -fsSL https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz | tar xz && break
  sleep 5
done
test -f zlib-1.3.1/inflate.c
if [ "${1:-}" = "mingw" ]; then
  for i in 1 2 3; do
    curl -fsSL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-devel-2.30.9-mingw.tar.gz | tar xz && break
    sleep 5
  done
  test -d SDL2-2.30.9
fi
ls -la
