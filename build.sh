#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build DCO-8 with fm1-base (base/, a git submodule).
#   ./build.sh [--release X.Y.Z] [--host | --web | --rfm1]
#   JIELI_TOOLCHAIN  JieLi Linux toolchain (default: ~/.jieli/toolchain)
#   AC79_SDK         JieLi AC79 SDK checkout (default: what base/tools/setup_toolchain.sh fetched)
#   PYTHON           a Python with Pillow (and libraqm, for the fonts)
set -e
cd "$(dirname "$0")"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
[ -f base/tools/build.py ] || { echo "build.sh: no fm1-base in base/ (git submodule update --init --recursive)"; exit 1; }
exec "${PYTHON:-python3}" base/tools/build.py app "$@"
