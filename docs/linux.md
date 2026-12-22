# SuperNova1 on Linux (x86-64)

The x86-64 AppImage is built in an Ubuntu 22.04 container (from Windows, in WSL2). Linux and the Steam Deck haven't had the
testing Windows has: reports are welcome.

## Steam Deck
Set it up once in Desktop Mode, then play from Game Mode:

1. In Desktop Mode, copy `SuperNova1-<version>-linux-x86_64.AppImage` into a folder of its own in your home folder (e.g.
   `~/Games/SuperNova1/`) and make it executable: in Dolphin, right-click it -> Properties -> Permissions -> "Is
   executable" (or `chmod +x` in Konsole).
2. Copy your own Super Mario Galaxy files (the folder with `exefs` and `romfs` in it) onto the Deck or its SD card.
3. Start the AppImage and choose **Set up**. It copies the game files into `extracted/` next to the AppImage and
   builds the game's code for the Deck, which takes several minutes. The files you copied can be deleted afterwards.
4. Add it to Steam: Steam (desktop) -> Games -> Add a Non-Steam Game to My Library -> Browse, set the file type to "All
   Files", pick the AppImage. It then shows up in Game Mode.
5. In Game Mode the Deck's controls arrive as Steam's Xbox controller. Back + Start (the two small buttons above the sticks)
   opens SuperNova1's menu. The Deck's own gyro moves the Star Pointer and steers, as a Joy-Con's does.

Everything SuperNova1 writes stays in the AppImage's folder: to keep the game files on the SD card, put the AppImage in a
folder there before the setup. The folder picker is a desktop dialog, which is why the setup is done in Desktop Mode.

## Running the AppImage
    chmod +x SuperNova1-<version>-linux-x86_64.AppImage
    ./SuperNova1-<version>-linux-x86_64.AppImage

It needs a distribution with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36, Arch ...), a Vulkan 1.1 driver or newer
and a processor with SSE4.2; with AVX2 the game code is built to run faster.

Everything the app writes lives in the folder the AppImage is in: the game files (`extracted/`), caches, mods, and in `user/`
saves, settings and a log for each session. Where that folder can't be written (an AppImage in `/opt`) it's
`~/.local/share/supernova1` (`$XDG_DATA_HOME/supernova1`) instead; the log's `[paths] data:` line says which. `LARECOMP_DATA_ROOT=<dir>`
uses another folder.

For SDL's own controller drivers (rumble, lights and gyro on PlayStation and Switch controllers) `/dev/hidraw*` has to be
accessible, which most distributions do with Steam's udev rules (`steam-devices`, or Steam installed); without them a
controller still works through the kernel's driver.

If the AppImage won't start with a FUSE error, install your distribution's `fuse3` package, or run it with
`--appimage-extract-and-run`.

## Building from source
Ubuntu / Debian packages (other distributions: the same libraries under their names; SDL3 3.2 or newer):

    sudo apt install clang lld make pkg-config python3-venv libsdl3-dev libavformat-dev libavcodec-dev libavutil-dev \
        libvulkan-dev libshaderc-dev vulkan-tools

Fedora (on Bazzite and other image-based ones, inside a distrobox or toolbox container):

    sudo dnf install clang lld make pkgconf-pkg-config python3 SDL3-devel libavformat-free-devel libavcodec-free-devel \
        libavutil-free-devel vulkan-loader-devel vulkan-headers libshaderc-devel vulkan-tools

Then from the repo root, with the game's extracted `exefs` and `romfs` in `extracted/smg1`:

    python3 -m venv tools/venv && tools/venv/bin/pip install lz4 capstone unicorn
    make gen        # once, and after changes to tools/: the game's code to C
    make -j         # -> build/nova1recomp and the game's code, build/smg1/novagame.so

Run `./build/nova1recomp` from the repo root: with `extracted/` there it uses that folder for everything.

## The AppImage
Needs podman:

    make appimage   # -> build/dist/SuperNova1-<version>-linux-x86_64.AppImage

Everything is built in the container (`tools/linux/Containerfile`): SDL3, an LGPL FFmpeg with only the movies' codecs, and
shaderc from pinned sources (`tools/linux/build_deps.sh`), the game code generator (`tools/linux/gen_helper.sh`, PyInstaller),
then the program (`tools/linux/package.sh`). No game code goes in: the setup makes it on the player's machine. From Windows
it works inside WSL2 (Ubuntu with `podman` installed), from a copy of the checkout on the WSL file system, not under `/mnt`.
