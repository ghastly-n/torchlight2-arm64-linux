# Torchlight II, native on ARM Linux

Runs the **ARM code that is already inside the Mac version** of Torchlight II directly on 64-bit ARM Linux. There is no
emulator and nothing is translated: a small loader puts the Mac program in memory and connects it to Linux versions
of the system functions it expects. Made for an M1 MacBook running Ubuntu; other ARM computers may work.

> **This is an unofficial fan project.** It is not affiliated with, endorsed by or supported by XD, Runic Games, Valve or
> Apple. Torchlight and its characters, art, music and trademarks belong to their owners.
>
> **There is no game in this repository.** You need to own Torchlight II on Steam, and Steam has to be running and signed
> in: the game checks this itself, and this project leaves that check alone. Please don't post game files here.

## Does it work?

Tested on an M1 MacBook with Ubuntu 26.04 (Aurora Silicon kernel, 16 KiB pages), at 2560x1600.

| Part | State |
|---|---|
| Single-player: menus, levels, fighting, sound, saving, shared stash | Works; about 80 frames per second with the highest settings when drawing straight to a Wayland desktop, about 65-70 through Xwayland |
| Steam sign-in | Works, through Steam's own ARM Linux file |
| Story videos | Work, with the game's own player; the picture stayed within 0.06 s of its clock over a whole video. Below about 40 frames per second some pictures are left out to keep up with the sound |
| Online play | Signing in and hosting a game work; playing together with others is not tried yet |
| Controllers, skill preview clips of the controller menus | Not supported |
| Mods | Not tried |

## What you need

- **Torchlight II on Steam**, and about 4 GB of free disk space.
- **Steam for ARM Linux**, which brings `linuxarm64/steamclient.so`. On Aurora Silicon: `sudo apt install steam`.
- A graphics driver with OpenGL in "compatibility" mode (`glxinfo -B` shows "compatibility profile").
- SDL 2, zlib, expat and curl, a C compiler, and Zig. On Ubuntu:

```
sudo apt install build-essential libsdl2-2.0-0 zlib1g libexpat1 libcurl4 python3-pip unzip curl
pip install --user --break-system-packages ziglang==0.17.1
```

## Setting it up

```
./build.sh          # builds the loader and an Apple-compatible C++ library (under a minute)
./get_game.sh       # downloads the right version of the game from your Steam account (1.9 GB, one QR code)
./play.sh           # starts Steam if needed, then the game
./install_menu.sh   # optional: adds it to the applications menu, with the game's icon
```

`get_game.sh` always fetches the same build, 1.27.0.1 of the public beta, because later updates may need changes here.

## Good to know

- **Saves** are in `game/my games`, separate from the game installed by Steam, and are not sent to Steam Cloud. Deleting
  the `game` folder deletes them. Copy characters in from Steam's folder if you like, but keep the originals: this is a newer
  version of the game, and older ones may not open a character saved here.
- Settings are in `~/.local/share/Runic Games/Torchlight 2`. The game would choose Apple's Metal; the loader changes
  `OPENGL` in `local_settings.txt` to 1, which is the game's own OpenGL option.
- The log is `log.txt`. `TL2_PROF=1 ./play.sh` also writes down what the game was doing in frames longer than 40 ms.

## How it works

| File | Job |
|---|---|
| `src/macho.c` | Loads Mach-O programs and libraries, links them, runs their start-up code |
| `src/shims.c`, `net.c`, `kq.c`, `paths.c` | System functions: files (upper/lower case ignored, as on a Mac), threads, text, sockets, kqueue |
| `src/apple.c` | The few pieces of CoreFoundation and Objective-C the game uses |
| `src/media.c`, `audio.c` | SDL, OpenGL and Apple's sound output |
| `src/steam.c` | The part of Valve's library the game links to, connected to the ARM Linux Steam |
| `src/asm.S` | Differences in how Apple and Linux pass arguments |
| `src/hooks.c`, `glpool.c` | Makes the game smoother: see below |
| `src/fixes.c` | Two crashes in the game itself: see below |
| `src/sounds.c` | Keeps decoded sounds, so going back to a place loads faster |
| `src/prof.c` | The profiler |
| `cxx/` | Settings for building LLVM's C++ library the way Apple does |
| `tests/` | Small Mac programs that check the pieces without the game |

**Mist.** The game's shaders for people, monsters, lanterns and swaying trees give the distance for the mist as a negative number.
Mesa then draws no mist on them, so they stood out dark and sharp in misty places. The text of those shaders is corrected as it is loaded (`src/media.c`,
`tests/fog.cpp`).

**Smoothing.** While a side panel slides, the game rebuilt its full-size drawing surfaces again and again; now it does so once, when
the panel stops, and surfaces of a size used before are kept and reused. Opening the inventory no longer rebuilds the hero's
looks when nothing changed, pictures are decoded once, and data files are unpacked with libdeflate if it is installed
(`sudo apt install libdeflate0`). `TL2_NOHOOKS=1 ./play.sh` runs the game without any of this.

**Crashes.** Two crashes come from the game's own code and data, and are avoided here. Leaving an area with a spore launcher in it deleted
the same monster twice. The Shrine of Reflection names a collision file that does not exist, and a character bumping into it could
stop the game. `TL2_NOFIXES=1 ./play.sh` runs without these two fixes.

**Sounds.** The game decodes its sounds again at every visit. They are now kept, up to 400 MB (about 230 MB in tests), which makes
the longest pause on a second visit up to half a second shorter. `TL2_SOUNDMB=100` sets another limit, `TL2_NOSOUNDS=1` turns it off.

**Wayland.** On a Wayland desktop the game draws straight to it, at the screen's real size. If anything looks wrong,
`SDL_VIDEODRIVER=x11 ./play.sh` goes back to the older way.

One function of the game is switched off: the one that plays story videos with Apple's player. The game then uses its other,
built-in player.

`tools/check_public.sh` checks that nothing from the game is about to be published.
