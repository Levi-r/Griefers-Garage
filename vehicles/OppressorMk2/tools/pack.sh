#!/bin/bash
# Packs the built plugin into dist/, laid out the way the mods folder needs it. Run build.bat first.
set -e
cd "$(dirname "$0")/.."
root=../..; out=dist/OppressorMk2
rm -rf dist; mkdir -p "$out/sounds" "$out/model"
cp OppressorMk2.asi INSTALL.txt dist/
cp OppressorMk2.ini "$out/"; cp sounds/*.wav "$out/sounds/"
cp model/*.patch model/build-model.* "$out/model/"
cp $root/LICENSE "$out/LICENSE.txt"; cp $root/THIRD_PARTY_NOTICES.md $root/CREDITS.md "$out/"
find dist -type f | sort
