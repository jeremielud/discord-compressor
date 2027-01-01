# Discord Compressor

[Français](README.fr.md)

Drop a video, get an MP4 that fits under Discord's upload limit and looks as good as it can at that size. For Linux, written in C++ and Qt 6, powered by ffmpeg. The interface is in English or French, following your system.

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

### Debian 13

Download the `.deb` file from the [latest release](../../releases/latest), then run this in the folder where you saved it:

    sudo apt install ./discord-compressor_*_amd64.deb

### From source

You need CMake, a C++17 compiler, Qt 6.4 or later, and ffmpeg with x264. On Debian or Ubuntu:

    sudo apt install cmake g++ qt6-base-dev qt6-svg-plugins ffmpeg

Then:

    cmake -B build
    cmake --build build
    sudo cmake --install build

To run the tests: `ctest --test-dir build`.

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
- At 20 MB, a video of more than about 30 minutes is refused, because nothing watchable would be left.

## License

[BSD 2-Clause](LICENSE). This project is not affiliated with or endorsed by Discord.
