**Windows 10 and 11 (64-bit):** download the `windows-setup.exe` file and run it. ffmpeg is included. The program is not signed: if Windows shows "Windows protected your PC", click **More info**, then **Run anyway**. The `windows-portable.zip` file works without installing.

**Debian 13 (64-bit PC):** download the `.deb` file below, then run this in the folder where you saved it:

    sudo apt install ./discord-compressor_*_amd64.deb

To uninstall: `sudo apt remove discord-compressor`.

**Other Linux systems (64-bit PC):** install ffmpeg, download the `.AppImage` file, make it executable with `chmod +x`, and start it.

**FreeBSD, Alpine and others:** build from source, see the [README](https://github.com/jeremielud/discord-compressor#install).
