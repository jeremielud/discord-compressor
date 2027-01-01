#!/bin/sh
# Used by portability.yml: builds, tests, installs and starts the program.
set -eu
src=$1
cmake -S "$src" -B /tmp/build
cmake --build /tmp/build --parallel 4
sh "$src/.github/test.sh" /tmp/build
BUILD_DIR=/tmp/build-install "$src/install.sh" /tmp/installed
QT_QPA_PLATFORM=offscreen /tmp/installed/bin/discord-compressor --version
