#!/bin/sh
# Builds and installs Discord Compressor on Linux or BSD.
#   ./install.sh             in ~/.local, no administrator rights needed
#   ./install.sh /usr/local  for every user (run it with sudo or doas)
set -eu
cd "$(dirname "$0")"
prefix=${1:-$HOME/.local}
build=${BUILD_DIR:-build}

advice() {
    echo "Install what is needed with:"
    if [ "$(uname -s)" = FreeBSD ]; then echo "  pkg install cmake qt6-base qt6-svg ffmpeg"
    elif command -v apt-get; then echo "  sudo apt install cmake g++ qt6-base-dev qt6-svg-plugins ffmpeg"
    elif command -v dnf; then echo "  sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtsvg, and ffmpeg from RPM Fusion"
    elif command -v pacman; then echo "  sudo pacman -S --needed cmake gcc make qt6-base qt6-svg ffmpeg"
    elif command -v zypper; then echo "  sudo zypper install cmake gcc-c++ qt6-base-devel qt6-svg, and ffmpeg from Packman"
    elif command -v xbps-install; then echo "  sudo xbps-install cmake gcc make qt6-base-devel qt6-svg ffmpeg"
    elif command -v apk; then echo "  sudo apk add cmake g++ make qt6-qtbase-dev qt6-qtsvg ffmpeg"
    else echo "  CMake, a C++17 compiler, Qt 6.4 or later (base and svg), ffmpeg with x264"
    fi
} 2>/dev/null

if ! command -v cmake >/dev/null; then
    advice | grep -v '^/' >&2
    exit 1
fi
if ! cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$prefix"; then
    advice | grep -v '^/' >&2
    exit 1
fi
cmake --build "$build" --parallel 4
cmake --install "$build"
if command -v update-desktop-database >/dev/null; then
    update-desktop-database "$prefix/share/applications" || :
fi

echo "Installed: $prefix/bin/discord-compressor"
if ! command -v ffmpeg >/dev/null; then
    echo "Warning: ffmpeg is missing, nothing can be compressed without it." >&2
elif ! ffmpeg -hide_banner -encoders 2>/dev/null | grep -q libx264; then
    echo "Warning: this ffmpeg has no x264 encoder. Fedora: use the one from RPM Fusion; openSUSE: from Packman." >&2
fi
