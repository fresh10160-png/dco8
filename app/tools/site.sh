#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The site (the gh-pages branch): app/tools/site.sh VERSION OUT_DIR, after ./build.sh --release VERSION and ./build.sh --web
set -eu
cd "$(dirname "$0")/../.."
V="$1"; O="$2"
[ -e "$O" ] && { echo "$O exists"; exit 1; }
"${PYTHON:-python3}" base/tools/make_site.py app "app/build/dco-8-$V.fwsc" "$V" "$O"
rm -rf "$O/emu/o2" "$O/emu/web"
cp firmware/dco8-0.2.fwsc "$O/firmware/"
cp app/site/demo.mp3 "$O/"
touch "$O/.nojekyll"
"${PYTHON:-python3}" app/tools/site_texts.py "$V" "$O"
