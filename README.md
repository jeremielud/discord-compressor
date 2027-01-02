# Discord Compressor

[Français](README.fr.md)

Drop a video, get an MP4 that fits under Discord's upload limit and looks as good as it can at that size. For Windows, Linux and FreeBSD, written in C++ and Qt 6, powered by ffmpeg. The interface is in English or French, following your system.

![A list of videos being compressed](docs/screenshot.png)

## Features

- **Fits every time**: the size is checked after encoding, and the video is encoded again if it is over the limit
- **Limits built in**: 20 MB (free account), 50 MB, 100 MB, 500 MB, or any size you type
- **Resolution that suits the bitrate**: long videos are scaled down, and reduced to 30 fps if needed, instead of turning into blocks
- **Plays in the chat**: H.264 and AAC, including from 10-bit and HDR sources
- **Several videos at once**: drop them all, they are compressed one after the other
- **Straight into Discord**: drag the finished video into the chat, or copy the file and paste it
- **Private**: everything happens on your computer, and metadata such as the GPS position is removed

Your original is never modified. The result is saved next to it as `name_discord.mp4`.

## Install

### Windows 10 and 11

Download the file ending in `windows-setup.exe` from the [latest release](../../releases/latest) and run it. ffmpeg is included, and no administrator rights are needed. To use it without installing, take the `windows-portable.zip` file instead, extract it and start `discord-compressor.exe`.

The program is not signed, so Windows may show "Windows protected your PC": click **More info**, then **Run anyway**. It needs 64-bit Windows 10 version 1809 or later.

### Debian 13

Download the `.deb` file from the [latest release](../../releases/latest), then run this in the folder where you saved it:

    sudo apt install ./discord-compressor_*_amd64.deb

### Other Linux systems

Install ffmpeg, download the `.AppImage` file from the [latest release](../../releases/latest), make it executable and start it:

    chmod +x Discord_Compressor-x86_64.AppImage
    ./Discord_Compressor-x86_64.AppImage

It needs a 64-bit PC and glibc 2.36 or later (2022). On Void musl and Alpine, build from source.

### FreeBSD, or any system from source

| System | Dependencies |
|---|---|
| Debian 13, Ubuntu 24.04 | `sudo apt install cmake g++ qt6-base-dev qt6-svg-plugins ffmpeg` |
| Fedora | `sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtsvg ffmpeg --allowerasing`, with [RPM Fusion](https://rpmfusion.org/Configuration) enabled |
| Arch | `sudo pacman -S --needed cmake gcc make qt6-base qt6-svg ffmpeg` |
| Void | `sudo xbps-install cmake gcc make qt6-base-devel qt6-svg ffmpeg` |
| Alpine | `sudo apk add cmake g++ make qt6-qtbase-dev qt6-qtsvg ffmpeg` |
| FreeBSD | `pkg install cmake qt6-base qt6-svg ffmpeg` |

Then, in the source folder, run `./install.sh` to install in `~/.local`, or `./install.sh /usr/local` as an administrator.

ffmpeg 5.1 or later is needed, with the x264 encoder. The one that comes with Fedora does not, hence RPM Fusion; on openSUSE, take it from Packman.

On Windows, `windows\build.ps1` downloads Qt and ffmpeg, builds, tests, and makes the installer. It needs Visual Studio 2022, CMake, Ninja, Python, Inno Setup 6, 7-Zip and Git.

To run the tests: `cmake -B build && cmake --build build && ctest --test-dir build`. They run on Windows and on every system in this table each time the code changes.

## Usage

Start it from the menu, or give it videos directly:

    discord-compressor clip.mkv another.mov

## How it works

1. ffprobe reads the duration, size, frame rate and streams.
2. The size limit, minus the sound and the MP4 index, gives the video bitrate.
3. If that bitrate is too low for the picture size, the picture is scaled down to the largest size that stays clean.
4. x264 encodes in two passes with the `slow` preset: the first finds the difficult scenes, the second gives them more bits.
5. If the file is still too big, the second pass is done again with a lower bitrate.

Megabytes are counted as 1,000,000 bytes, so the result fits whichever way Discord counts.

## Good to know

- Only the first audio track is kept. In OBS, record your full mix on track 1.
- Subtitles are not kept.
- Converting HDR needs a recent ffmpeg, or one built with zscale. Without it (Void, for now), HDR videos may look washed out.
- At 20 MB, a video of more than about 30 minutes is refused, because nothing watchable would be left.

## License

[BSD 2-Clause](LICENSE). This project is not affiliated with or endorsed by Discord. The Windows packages include ffmpeg (GPL 3) and Qt (LGPL 3): see [THIRD-PARTY.txt](windows/THIRD-PARTY.txt).
