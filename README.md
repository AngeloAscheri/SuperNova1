# Nova

[![release](https://img.shields.io/github/v/release/gminustwo/nova?filter=v%2A&sort=semver&display_name=tag&label=release&color=orange)](https://github.com/gminustwo/nova/releases/latest)
[![downloads](https://img.shields.io/github/downloads/gminustwo/nova/total?label=downloads&color=brightgreen)](https://github.com/gminustwo/nova/releases)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-support-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/rengar)

**Nova** runs *Super Mario Galaxy* and *Super Mario Galaxy 2* (Nintendo Switch, 2025) natively on Windows and
Linux, the Steam Deck included. The games' code is statically recompiled on your computer from your own copy; their
graphics run on your graphics card's Vulkan driver.

> [!NOTE]
> **No game files are included.** You need your own copy of the game or games, version **1.2.0**, dumped from your own
> console, with its files extracted. Nothing from the games is in this repository or in the release downloads.

> [!IMPORTANT]
> **Bug reports:** use the **Bug report** form on [Issues](https://github.com/gminustwo/nova/issues/new/choose) and
> attach the log of the play session where the problem happened. Each start of Nova writes a new log in
> `user/logs/`, named by the date and time it started. [Reporting a problem](#reporting-a-problem) says more.

## Features

- Both games from one start screen; you can set up one or both
- 60 fps as on the Switch, or **90, 120, 144 fps and more**: the pictures in between are drawn from the game's own, the
  camera, Mario, enemies and particles each part of the way
- The picture in your window's shape, up to **32:9**: you see more of the galaxy to the sides, or above and below on a
  **16:10** screen such as the Steam Deck's, and the HUD keeps its proportions at the edges; or a fixed **16:10** or 16:9
- As sharp as your display, 4K and up, always: the games' own resolution drops when the Switch is busy are gone
- **HDR** on a display that has it switched on: stars, fire and glows brighter than white; a **gamma** setting for the
  picture's middle tones
- The **Star Pointer** your way: on the left stick (hold R, Mario stands still), with the mouse, or with a controller's gyro
  as on the Switch
- **No gyro needed anywhere**: rays, star balls and gliders can be steered with the left stick too
- **Yoshi's aim help** in Galaxy 2: his tongue grabs what's near the pointer, not only what's right under it, or aims
  itself with no pointer at all
- Cutscenes and movies can be **skipped**, and the game **fast-forwarded**
- Any button and key can be changed; the controller you pick up is the one that plays
- The buttons the games name are your controller's - Xbox, PlayStation (its colored symbols), Switch - or your keys and
  mouse, as you have them set, from the texts to the help page and the pictures on tilting and spinning; pick up another
  device and they change with it
- A menu in the game (F1, or Back + Start on a controller) for the frame rate, resolution, controls, sound and cheats; the
  game stands still behind it
- Your save from an emulator or a Switch backup, brought over on the start screen
- Mods: Switch mods and Dolphin texture packs as downloaded (zips too), switched on and off on the start screen
- **Achievements** (menu, Achievements page; off until you turn them on): RetroAchievements' sets for the Wii games, in
  our own words - 201 of their 260 so far: the story, the power-ups, the comets, every galaxy's stars, Luigi's file in the
  first game, and in the second the Grand Stars, Power and green stars, Comet Medals, each world, the Chimp's records and
  the worlds' speedruns by your best times; and challenges within a star's run - under a time, without jumping, with so
  many coins or Star Bits, without a hit or a life lost, with or without a power-up. Earned as they happen in play, with a
  popup, and kept in `achievements-smg1.txt` and `achievements-smg2.txt` in the `user` folder; what a file already holds
  when it's loaded doesn't count, cheats don't stop them. A run's time counts from the moment the star's galaxy starts.
  Some (more to come) run exactly as the sets write them, so they need the sets: they're earned once you've logged in to
  RetroAchievements at least once
- **RetroAchievements** (Achievements page): log in with your retroachievements.org account (or from your phone, with a
  QR code) and what you earn goes to your account, to those Wii sets, in Casual mode (RetroAchievements lets ports use
  their sets that way). Ones earned before logging in, or offline, go when the server can be reached. While you're logged
  in, the page and the popups show the sets' own names and descriptions. Only a login token is kept, in
  `retroachievements.txt` in the `user` folder, not your password
- A Wii Remote and Nunchuk, with a sensor bar, plays as on the Wii
- Portable: saves, settings and logs are in the `user` folder next to the program

## Requirements

- Windows 10 or 11 (64-bit), or a 64-bit Linux; a processor with SSE4.2, better with AVX2
- A graphics card with a Vulkan 1.1 driver or newer
- 8 GB of memory; about 4 GB of disk space for each game
- Your copy of *Super Mario Galaxy* and / or *Super Mario Galaxy 2* for Nintendo Switch, with its update **1.2.0**, as
  extracted files: an `exefs` folder and a `romfs` folder

## Getting started

1. Download `Nova-<version>-windows.zip` from [Releases](https://github.com/gminustwo/nova/releases/latest)
   and unzip it into a folder of its own. On Linux and the Steam Deck: `Nova-<version>-linux-x86_64.AppImage`, made
   executable.
2. Start it, pick a game and choose **Set up**. Choose the folder that has the game's `exefs` and `romfs` folders in it
   (or one with both games' folders).
3. Nova copies the files and prepares the game's code for your computer. This is done once and takes a few minutes.
4. **Play.**

To start a game without the start screen (Steam, Playnite): `novarecomp.exe --play=smg1` starts Super Mario Galaxy,
`--play=smg2` Super Mario Galaxy 2, and `--play` the one you played last.

When a newer version is out, the start screen offers it and installs it in place. Your games, saves and settings stay.

## The Star Pointer without a gyro

Hold **R** and move the **left stick**: the pointer moves and Mario stands still. Let go of R and Mario walks again, the
pointer staying where it was. A short press of **R** puts it back in the middle, as on the Switch. **ZR** shoots Star Bits.
The F1 menu's Controls page has its speed, and turns it off.

Where the game is steered by tilting the controller - rays, star balls, Galaxy 2's gliders - the left stick steers instead
when the controller has no gyro. The Controls page can have it so always, or never.

Riding Yoshi in Galaxy 2, what his tongue can grab (fruit, peppers, enemies, the flowers he swings from) counts as pointed
at when the pointer is near it, the nearest one first, and the game's lock-on ring shows which. The Controls page's
**Yoshi's aim** sets how near: **Light** (the default), **Strong** (a third of the screen around the pointer: the pointer
resting in the middle is often enough) or **Off**, as on the Switch. His tongue reaches no farther than before.

The Game page's **Yoshi's tongue aims itself** (off unless you turn it on) does without the pointer: the tongue goes for
the nearest thing it can grab on the screen, and the pointer is hidden while you ride him. Once the tongue lets go of
something, that thing waits a moment, so the flower he just swung from doesn't catch him again.

## Skipping and fast-forward

- **Start** (or Esc) in a cutscene skips it. In a movie **A** does too.
- Hold **Back and the right trigger**, or **F4**, to run the game faster: 2, 3 or 4 times, as set on the menu's Game page.

## Saves and mods

On the start screen, **Settings > Files**:

- **Saves**: those that Ryujinx, yuzu and its successors have for the games are listed; OK twice on one brings it over. Or
  choose the folder of a backup. The save you had is kept, and can be put back from the same list. Nova's own saves
  are in `user/save/smg1` and `user/save/smg2`.
- **Mods**: put a mod into `mods/smg1` (Super Mario Galaxy) or `mods/smg2` (Super Mario Galaxy 2) as you downloaded it - a
  `.zip` is unpacked into a folder of its own the next time the list is read (unpack `.7z` and `.rar` files yourself). A
  Switch mod's folder can hold its `romfs` folder in any of the usual ways: `romfs`, `<title id>/romfs`,
  `atmosphere/contents/<title id>/romfs`, or one folder further down, so mods made for Eden, Ryujinx, yuzu or a Switch
  (GameBanana's Switch ones) work as they come. Where two mods change the same file, the upper one in the list is used.
  Code patches (`exefs`) don't work: the games' code is compiled ahead of time.
- **Texture packs made for Dolphin** work too, as most of GameBanana's for these games are (for the Wii games):
  `tex1_*.png` or `.dds` files anywhere in the mod's folder (`Load/Textures/RMG` and the like). The Switch releases kept
  the Wii's textures, so each one the game draws is matched by Dolphin's own name for it. Not matched: textures the
  Switch releases already replaced with their own sharper ones (many menu and HUD pictures, and the button icons, which
  Nova draws for your controller anyway), Wii-compressed (CMPR) and palette textures. A pack's picture is loaded
  the first time it's needed; **Load texture packs at start** (on the same page) loads them all as the game starts
  instead. Mods made of the Wii games' own files (`.arc` levels and characters for Riivolution or Dolphin) don't work:
  the Switch releases' files are of another kind.
- **Texture packs in the Switch releases' own form**: PNG files in `<mod>/romfs/data/ondemand_texture_replace/MarioGalaxy/`,
  each named for the texture it replaces (`<hash>.png`, as the games' own sharper textures in that folder are). They can
  be any size.

## Keyboard and mouse

The mouse is the Star Pointer: its left button grabs and confirms, its right one shoots Star Bits. **WASD** moves, **Space**
jumps, **Left Shift** spins, **Left Ctrl** crouches, the arrow keys turn the camera, **Q** puts it behind Mario, **Esc**
pauses, **F1** is Nova's own menu. The menu's Buttons page changes them.

## Building from source

[docs/BUILD-windows.md](docs/BUILD-windows.md), [docs/linux.md](docs/linux.md).

## Reporting a problem

Open an issue on the [Issues](https://github.com/gminustwo/nova/issues/new/choose) page and pick **Bug report**: the
form asks for what helps. Please check the open issues first, and report one problem per issue. What to have at hand:

- **The version**: in the lower right corner of the start screen, e.g. "v0.0.1", and on the log's first line.
- **What happened and where**: which game, the galaxy and star, the moment, whether it happens every time, and how to get
  there.
- **The log (required)**: a bug report needs the log of the play session where the problem happened. Each start of
  Nova writes a new log, named by the date and time it started (`nova_2026-12-14_18-36-22.log`), and keeps the
  newest 10. If you started Nova again after the problem, the newest log is from that later start: pick the one from
  the session where it happened, by its date and time. The logs are in:
  - **Windows**: `user\logs` next to `novarecomp.exe`
  - **Linux and Steam Deck**: `user/logs` next to the AppImage (or `~/.local/share/nova/user/logs` when the
    AppImage's folder can't be written)
  - **Built from source**: `user/logs` next to the program (`build/user/logs`)

  It notes your build, your PC and graphics card, your settings, the frame rate, and how the session ended. Nothing leaves
  your PC unless you attach it; your home folder is written as `~` (`%USERPROFILE%` on Windows).
- **Your setup**: the controller, whether you start Nova through Steam, your display, aspect ratio and frame rate,
  texture packs or mods, your processor and graphics card.
- **A screenshot or a short video** for anything you can see.

Ideas and feature requests go on
[Discussions > Feature Requests](https://github.com/gminustwo/nova/discussions/categories/feature-requests) instead,
where others can upvote them.

## Credits

- Nova is built on TTYDRecomp and [PrimeRecomp](https://github.com/gminustwo/primerecomp) (MIT), themselves from
  [LAS Recomp](https://github.com/peiikai/LASRecomp) (MIT).
- The decompilations of the Wii games, [Petari](https://github.com/SMGCommunity/Petari) and
  [Garigari](https://github.com/SMGCommunity/Garigari) (CC0), showed how Galaxy works inside.
- The achievements follow RetroAchievements' sets for the Wii games: [Super Mario Galaxy](https://retroachievements.org/game/189)
  (by TheMysticalOne and suspect15) and [Super Mario Galaxy 2](https://retroachievements.org/game/190) (by KiwiTaco).

## Legal

Nova is a fan project. It is not affiliated with, endorsed by or sponsored by Nintendo. *Super Mario Galaxy* and
*Mario* are trademarks of Nintendo. No game files, game code, assets or fonts are included - not in this repository and not
in release builds. You must provide your own legally obtained copy of the games.

## License

Nova's code is open source under the [MIT License](LICENSE). The license covers Nova's code only - it grants
nothing for Nintendo's games, which you must supply yourself.

Third-party components keep their own licenses: Dear ImGui (MIT), rcheevos (MIT), the QR Code generator (MIT), miniz (MIT),
the Baloo 2 font (SIL OFL 1.1),
SDL 3 (zlib), FFmpeg (LGPL 2.1+, linked dynamically), shaderc (Apache 2.0), the Zig compiler (MIT; its LLVM / Clang / LLD:
Apache 2.0 with LLVM exceptions) and the game code generator helper's libraries listed below (Unicorn is under the GPL: the
helper is a separate program the setup runs, and its sources are this repository plus Unicorn's published sources).

| Component | Version | License | Source |
|---|---|---|---|
| FFmpeg (LGPL configuration: only the codecs the games' movies use) | 9.0.2 | LGPL 2.1+ | https://ffmpeg.org/releases/ |
| SDL 3 | Windows: MSYS2's package; Linux: 3.4.16 | zlib | https://github.com/libsdl-org/SDL/releases |
| shaderc (GLSL to SPIR-V) | Windows: MSYS2's package; Linux: 2026.3 | Apache 2.0 | https://github.com/google/shaderc |
| libiconv (used by SDL 3, Windows) | MSYS2's package | LGPL 2.1+ | https://ftp.gnu.org/pub/gnu/libiconv/ |
| GCC runtime: libgcc, libstdc++ (Windows) | MSYS2's package | GPL 3.0 with the GCC Runtime Library Exception | https://gcc.gnu.org/ |
| winpthreads (mingw-w64, Windows) | MSYS2's package | MIT / BSD | https://www.mingw-w64.org/ |
| Zig (builds the game code during setup; includes LLVM, Clang, LLD) | `tools/fetch_zig.sh` | MIT; LLVM: Apache 2.0 with LLVM exceptions | https://ziglang.org/download/ |
| PyInstaller (packs the game code generator) | 6.22.3 | GPL 2.0+ with bootloader exception | https://github.com/pyinstaller/pyinstaller/releases/tag/v6.22.3 |
| CPython (game code generator) | 3.12 | PSF | https://github.com/python/cpython |
| Capstone (game code generator) | 5.0.9 | BSD 3-clause | https://pypi.org/project/capstone/5.0.9/ |
| Unicorn (game code generator) | 2.1.4 | GPL 2.0 (Python bindings: BSD) | https://pypi.org/project/unicorn/2.1.4/ |
| python-lz4 (game code generator; includes LZ4) | 4.4.5 | BSD 3-clause; LZ4: BSD 2-clause | https://pypi.org/project/lz4/4.4.5/ |
| Baloo 2 font (SemiBold) | 1.640 | SIL OFL 1.1 | https://github.com/EkType/Baloo2 |
| rcheevos (its server API, built in: RetroAchievements) | 12.5.0 (commit 5a109c7) | MIT | https://github.com/RetroAchievements/rcheevos |
| QR Code generator, C version (built in: logging in from a phone) | commit 9a217d4 | MIT | https://github.com/nayuki/QR-Code-generator |
| miniz (its inflater, built in: mods' zips and PNGs) | 3.1.2 | MIT | https://github.com/richgel999/miniz |

The build scripts that fetch and build these (with checksums) are in this repository. The Windows build takes SDL 3, shaderc,
libiconv and the compiler runtime from MSYS2's UCRT64 packages (https://packages.msys2.org, which links each package's
source). The Linux AppImage's C / C++ runtime, the Vulkan loader and the graphics drivers are the system's.
