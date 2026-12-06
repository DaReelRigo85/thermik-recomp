# Thermic64: Recompiled

**Pilotwings 64 (PAL) as a native Linux and Steam Deck game, with two-player
split-screen, online multiplayer and a switch between modern and 1996 graphics.**

The game is statically recompiled from **your own cartridge dump**, on your own
machine, with [N64Recomp](https://github.com/N64Recomp/N64Recomp).

Unofficial, non-commercial and not affiliated with Nintendo.
**No game data and no recompiled game code is included**, neither in this
repository nor in the releases.

> **Project status: early.** Linux (x86-64) and Steam Deck; Windows is in testing
> in the nightly releases. The setup has
> been run on a Steam Deck through RecompLauncher; split-screen, online play and
> the graphics options have not been tested systematically yet. Please
> [report problems](../../issues).

## Contents

- [Features](#features)
- [What you need](#what-you-need)
- [Installation](#installation)
- [Updates, stable and nightly](#updates-stable-and-nightly)
- [Controls](#controls)
- [Two-player split-screen](#two-player-split-screen)
- [Online multiplayer](#online-multiplayer)
- [Graphics and HD textures](#graphics-and-hd-textures)
- [Your files](#your-files)
- [Troubleshooting](#troubleshooting)
- [Building from source](#building-from-source)
- [Origins and credits](#origins-and-credits)
- [License and legal](#license-and-legal)

## Features

Added by this project:

- **Europe (PAL) version** of the game, including the US port's C patches
  adapted to the European ROM
- **Two-player split-screen** (top and bottom) with separate pilots, scores per
  player, a results screen and optional collisions between the players
- **Online multiplayer** for two players with a 6-character lobby code, without
  port forwarding
- **Classic / Modern graphics**, switchable while flying, and support for HD
  texture packs, including a generator that makes one from your own ROM
- **One-file setup** for RecompLauncher or standalone use: the release brings
  its own build tools, so you need no compiler and no root rights

From the port it builds on:

- Widescreen at your display's aspect ratio, with the HUD at the screen edges
- High frame rate through matrix interpolation
- No black overscan border and no long stalls between menu screens
- In-game menu for graphics, sound, controls and mods
- Keyboard and controller support

## What you need

**Your own dump of Pilotwings 64 (Europe)** (`NPWP`, revision 0, 8 MiB):

| | |
|---|---|
| SHA-1 (big-endian `.z64`) | `fa4e0a1941eea83e09ca00197569e2464d70ecb0` |
| Accepted files | `.z64`, `.n64`, `.v64`, or a ZIP holding exactly one of them |

The US and Japanese versions do not work with these releases.

**Your system:**

- x86-64 Linux with glibc 2.39 or newer (current SteamOS qualifies)
- A GPU with a working Vulkan driver
- SDL2, GTK 3, FreeType and the Vulkan loader (present on SteamOS)
- `python3`, `tar`, `xz` and `bubblewrap` (`bwrap`)
- An internet connection during setup
- Several GB of free disk space, and about 2 GB of memory per parallel compile
  job. The setup picks the number of jobs itself; `THERMIC64_JOBS` overrides it.

**Windows 10/11 (in testing, nightly releases only):** download
`thermic64-recomp-…-windows-x64.zip`, unpack it and start `Thermic64.exe`, or
install it with RecompLauncher. The release brings its build tools; the setup
asks before it downloads the Microsoft C runtime and Windows SDK. It has not been
tried with a real ROM yet. Setup log: `build.log` in
`%LOCALAPPDATA%\thermic64-recomp` or in the launcher's data folder.

macOS is not supported.

## Installation

Download the latest `thermic64-recomp-…-linux-x86_64.AppImage` from
[Releases](../../releases/latest). `SHA256SUMS.txt` holds the checksums. The
`.tar.gz` contains the same program as a folder.

The first setup builds the game from your ROM. This takes a while. During setup
the program downloads
[RecompFrontend](https://github.com/N64Recomp/RecompFrontend) from GitHub and
asks for your permission first, because it has
[no published license](#license-and-legal).

### With RecompLauncher (recommended on Steam Deck)

1. Install [RecompLauncher](https://recomplauncher.com).
2. Add the game, either by this repository's GitHub link or by adding the
   downloaded AppImage under **Bring Your Recomps**.
3. Run **Easy Setup**: pick your European ROM and allow **Download build parts**.
   The file for an own online relay is optional.
4. Press **Play**.

### Without a launcher

In desktop mode:

```sh
chmod +x thermic64-recomp-*.AppImage
./thermic64-recomp-*.AppImage
```

On the first start it asks for your ROM, builds the game and starts it. The
dialogs need `kdialog` or `zenity`. In a terminal this works without them:

```sh
./thermic64-recomp-*.AppImage --prepare --game="/path/to/rom.z64" --accept-downloads
./thermic64-recomp-*.AppImage --play
```

For Game Mode, add the AppImage to Steam as a non-Steam game. Do not force
Proton.

## Updates, stable and nightly

| Channel | Release | Built from |
|---|---|---|
| Stable | `v0.1.0`, `v0.1.1`, … | `main`, on every code change |
| Nightly | `nightly-<date>-t<time>-<commit>` (UTC), marked as pre-release | `nightly`, at most once a night |

- **RecompLauncher, added by GitHub link:** the game page's **Updates** tab
  lists the releases.
- **RecompLauncher, added as a file:** add the newer AppImage under **Bring Your
  Recomps** again. Replacing the old downloaded file has no effect, because the
  launcher works from an unpacked copy.
- **Standalone:** download and run the new AppImage.

Every change of version builds the game again. The setup keeps a copy of your
ROM, so you do not have to pick it again.

## Controls

### Single player

Controller support works out of the box, and bindings can be changed in the
**Controls** tab. Default keyboard layout:

| N64 | Key | N64 | Key |
|---|---|---|---|
| Stick | Arrow keys | Start | Enter |
| A | X | Z | Z |
| B | C | L / R | A / S |
| C buttons | I J K L | D-pad | T F G H |

L fires the rockets in free play.

### While split-screen is on

Both players use a fixed layout, and changes in the **Controls** tab do not
apply.

| N64 | Controller (both players) | Keyboard, player 1 | Keyboard, player 2 |
|---|---|---|---|
| Stick | Left stick | Arrow keys | W A S D |
| A | A | X | Space |
| B | B or X | C | Left Shift |
| Z | Left trigger | Z | E |
| R | Right trigger or right shoulder | | Q |
| L | Left shoulder | V | R |
| C buttons | Right stick | I J K L | |
| Start | Start | Enter | |
| D-pad | D-pad | | |

The keyboard layout for player 2 is a fallback; two controllers are recommended.

## Two-player split-screen

Choose **2 Players** in the title menu, or enable **2-Player Split-Screen** in
the settings under **General**. Both players pick a pilot and fly the same test
at the same time: hang glider, rocket belt, gyrocopter, cannonball, sky diving,
jumble hopper and birdman.

**2P Player Collision** in the same settings decides what happens when you
touch: `Off`, `Bounce` (default) or `Crash`.

## Free play

Choose **Free play** in the title menu, pick an island, one player, two players
or online, and a vehicle and pilot for everyone (all vehicles but the
cannonball). There are no tasks and no time limit, and nothing is saved.

Every vehicle can fire rockets with **L** (the gyrocopter also with Z). With two
players, on one machine or online, a hit counts a point and the one who was hit
starts again.

With two players there is also a **Duel** page: off, first to a number of hits,
or most hits in a time. Whoever is ahead when the goal or the time is reached
wins; a tie at the end goes on until one of them scores. After a duel the menu
offers a rematch (both players must want it when online), a new selection, or
quit. The Duel page also sets whether the players collide (off, bounce, crash).

## Online multiplayer

1. Both players use the same release.
2. One chooses **Online → Host Game** in the title menu and passes on the
   6-character code.
3. The other chooses **Online → Join Game** and enters the code with the stick
   or the keyboard.
4. The host picks the test. Each player sees their own full screen.

### The relay server

Both games connect to a small UDP relay, so no port forwarding is needed. No
public relay is provided: the built-in default is `127.0.0.1:46464`, a relay
running on the same PC (run `eu/server/thermic64_relay.py` for a test). To play
over the Internet, one of you runs a relay on a server and both point the game
to it, see below.

**Privacy:** the relay sees your IP address, and its pairing message passes the
address and port it sees to the other player. The traffic is not encrypted and
there are no accounts, so share your lobby code only with people you want to
play with.

**Your own relay** is one Python file without dependencies, or a Docker image;
see [eu/server/README.md](eu/server/README.md). Point the game to it in one of
these ways:

- the **Online Relay Server** field in the settings tab **Online**
- a text file with one line `host:port`, picked during Easy Setup, or saved as
  `relay.txt` in the data folder
- the option `--relay host:port`, or the variable `THERMIC64_ONLINE_RELAY`

A value saved in the **Online** tab takes precedence over the built-in default.

## Graphics and HD textures

Press **F5** or click the left stick to switch between **Modern** (native
resolution, widescreen, anti-aliasing, texture packs) and **Classic** (the look
of 1996). The **GFX** settings tab controls whether Classic also restores 4:3
and the original frame pacing, and can turn off the controller shortcut.

**HD texture packs** (`.rtz`) can be managed in the **Mods** tab. You can
generate a 4× upscaled pack from your own ROM. This needs a checkout of this
repository and a C++ compiler:

```sh
bash eu/tools/build_hd_textures_eu.sh "/path/to/rom.z64"
```

The result is `eu/dist/Thermic64_HD_EU.rtz`. Copy it into the `mods` folder
in your game data. It is derived from the game's textures, so do not share it.

## Your files

Settings, saves and mods are in a folder named `Thermic64Recomp` inside the
data folder:

| Installation | Data folder |
|---|---|
| RecompLauncher | `recompdata` inside the game's folder |
| Standalone release | `~/.local/share/thermic64-recomp` |
| Built from source | `~/.local/share` |

RecompLauncher knows where the game keeps its saves: the `saves` folder (the
EEPROM file) and the two settings files `general.json` and `online.json` are
listed in the launcher file, so the launcher can back them up, restore them and
sync them. `graphics.json`, `sound.json` and `controls.json` are not part of it
(they depend on the device).

With RecompLauncher or the standalone release, the data folder also holds the
built game, your ROM copy and `build.log`.

## Troubleshooting

| Problem | What to do |
|---|---|
| Setup stops | The reason is at the end of `build.log` in the data folder. Attach that file to your report. It contains folder names from your system. |
| "Not Pilotwings 64 (Europe)" | Check the SHA-1 above. Only the European version works. |
| "bubblewrap (bwrap) is missing" | Install `bubblewrap` with your package manager. |
| "The build sandbox could not start" | This can happen inside a Flatpak. Run the AppImage directly instead. |
| Compiling is killed or the machine freezes | Set `THERMIC64_JOBS=2`. |
| "This game was built by another version" | Run the setup again. |
| Online: cannot connect | Check the relay address at the bottom of the **Online** screen. |

## Building from source

For development, on Ubuntu 24.04 (natively or in WSL2):

```sh
git clone --recurse-submodules https://github.com/DaReelRigo85/thermik-recomp
cd thermik-recomp
bash tools/setup_linux.sh --install
sudo apt install build-essential
bash eu/tools/build_linux_eu.sh "/path/to/Pilotwings 64 (Europe).z64"
./eu/build-linux/Thermic64Recomp
```

A release (tarball and AppImage) is assembled with
`bash eu/launcher/make_release.sh <version>`; the script lists its requirements
at the top.

Everything specific to Europe is in [`eu/`](eu/README.md), apart from the
build workflow and the documentation. The US build from the base project is
still in the tree and unchanged.

**Branches:** `main` is stable, `nightly` is the development branch. Please open
pull requests against `nightly`. Never commit ROMs or anything generated from
them; see [CONTRIBUTING.md](CONTRIBUTING.md).

More documentation: [building](docs/BUILDING.md),
[how the port works](docs/PORTING.md) and
[game internals](docs/GAME-INTERNALS.md), all written for the US base.

## Origins and credits

Thermic64: Recompiled is an independent project that stands on two others:

| Foundation | What it contributes here | License |
|---|---|---|
| [Pilotwings 64: Recompiled](https://github.com/danielgomesvieira2000/pilotwings-64-recomp) (USA) by Daniel Gomes Vieira | The recompiled port: runtime harness, patches, widescreen, frame interpolation, menus and tools | MIT |
| [Birdman64](https://github.com/NoahVl/Birdman64) by NoahVl and contributors | The basis of the multiplayer: its split-screen, with per-player switching of the game's state | MIT |

The European version, online multiplayer and relay, the Classic / Modern switch,
the HD texture generator and the setup program were added here. Neither of the
two projects is responsible for this one; please report problems here.

Also built on:

- [N64Recomp and N64ModernRuntime](https://github.com/N64Recomp) by Mr-Wiseguy
  and contributors
- [RT64](https://github.com/rt64/rt64) by Dario and contributors
- [RecompFrontend](https://github.com/N64Recomp/RecompFrontend) by the
  N64Recomp contributors
- [Pilotwings 64 decompilation](https://github.com/gcsmith/Pilotwings64Decomp)
  by Garrett Smith (gcsmith) and contributors
- [Pilotwings64Recomp](https://github.com/gcsmith/Pilotwings64Recomp) by
  gcsmith, which the base project credits for identifying hardware accesses
- [ido-static-recomp](https://github.com/decompals/ido-static-recomp) and
  [splat](https://github.com/ethteck/splat)
- [PromptFont](https://github.com/Shinmera/promptfont) by Yukari "Shinmera"
  Hafner
- Through the base project: the runtime harness from
  [Wave Race 64: Recompiled](https://github.com/danielgomesvieira2000/wave-race-64-recomp)
  and the controls setup from
  [Rayman 2: Recompiled](https://github.com/danielgomesvieira2000/rayman-2-the-great-escape-recomp)

### AI use

This project was made with AI. The additions in this repository were written
with AI assistants (Claude and Google Antigravity / Gemini), directed by
DaReelRigo85. The base project states that it was written by Claude, directed
and tested by Daniel Gomes Vieira.

## License and legal

- **Source code:** [MIT](LICENSE).
  © 2026 DaReelRigo85 (European version and additions) and © 2026 Pilotwings 64:
  Recompiled contributors (base port). Parts taken from other projects keep
  their own copyright notices.
- **A built game** links N64ModernRuntime (GPL-3.0). A distributed executable
  would therefore be a GPL-3.0 combined work. It also contains the game's code,
  so do not share your build.
- **RecompFrontend** has no published license. It is not part of this
  repository's releases; your setup downloads it from its authors.
- **Releases** include an Ubuntu 24.04 build environment. Its packages keep their
  own licenses, many of them GPL; the list is in `rootfs-packages.txt`, the
  license texts are inside the environment under `/usr/share/doc`, and the
  sources are available from [Ubuntu](https://packages.ubuntu.com/noble/).
- All other components and their licenses are listed in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [`licenses/`](licenses).

Pilotwings 64 and Nintendo 64 are property of their owners, including Nintendo.
The names are used only to say which game this runs. This project is not
affiliated with, endorsed or sponsored by Nintendo or Paradigm Entertainment.
The software comes without any warranty.
