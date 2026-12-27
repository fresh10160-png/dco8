#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The site (the gh-pages branch): app/tools/site.sh VERSION OUT_DIR, after ./build.sh --release VERSION and ./build.sh --web
set -eu
cd "$(dirname "$0")/../.."
V="$1"; O="$2"
[ -e "$O" ] && { echo "$O exists"; exit 1; }
"${PYTHON:-python3}" base/tools/make_site.py app "app/build/dco-8-$V.fwsc" "$V" "$O"
rm -rf "$O/emu/o2"
cp firmware/dco8-0.2.fwsc "$O/firmware/"
cp app/site/demo.mp3 "$O/"
touch "$O/.nojekyll"
"${PYTHON:-python3}" - "$O/install/index.html" <<'P'
import sys
p = sys.argv[1]; s = open(p, encoding="utf-8").read(); h = "<h1>Install DCO-8</h1>"
assert h in s
note = ('<p class="backup"><strong>This is a test version.</strong> It runs in a simulator and on an emulated FM-1. Nobody has tried it on a real one yet. '
        'Sounds and sequences kept in DCO-8 0.1 or 0.2 are not carried over. Tell us what goes wrong: <a href="https://github.com/fresh10160-png/dco8/issues">issues</a>.</p>')
open(p, "w", encoding="utf-8").write(s.replace(h, h + "\n  " + note, 1))
P
"${PYTHON:-python3}" app/tools/site_texts.py "$O"
