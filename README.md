<div align="center">

# ROM Capsule

**The Pokémon games, encapsulated: one self-contained executable per game, with your ROM inside.**

**English** · [Português (Brasil)](README.pt-BR.md)

</div>

ROM Capsule plays the Game Boy, Game Boy Color, Game Boy Advance, Nintendo DS and Nintendo 3DS Pokémon games on Windows and Linux. A small
launcher turns **your own ROM** into a standalone executable for each game: double-click it and play, with its own save files, four
independent profiles and no emulator to install or configure.

> **No ROMs are included, and none are ever downloaded.** You need a legally obtained copy of each game you want to play. This is an
> independent hobby project. It is not affiliated with or endorsed by Nintendo, Game Freak, Creatures or The Pokémon Company, and
> *Pokémon* is a trademark of its owners.

## What makes it different

### Trade Pokémon between your games, with almost no setup

Open a game twice, or open two games of the same generation, and the two windows behave like two consoles joined by a link cable. There is
no second emulator to pair, no network to configure and no port to open: the windows talk through a local socket on your own computer.

1. **Open the game, then open it again.** The adaptive shortcut gives the second window the next free profile by itself, so it starts as
   profile 2 with its own save (or pick profile 2 in the launcher).
2. **Switch the cable on.** In each window press `Esc` and turn on **Link cable**. The title bar tells you whether the window is waiting or already connected to the other game.
3. **Walk into the Cable Club** (or the trade room) in both windows and trade exactly as you would on the real consoles.

| Generation | Games that trade with each other |
| --- | --- |
| Game Boy | Red, Blue, Yellow |
| Game Boy Color | Gold, Silver, Crystal |
| Game Boy Advance | Ruby, Sapphire, Emerald, FireRed, LeafGreen |
| Nintendo DS, 4th generation | Diamond, Pearl, Platinum, HeartGold, SoulSilver |
| Nintendo DS, 5th generation | Black, White, Black 2, White 2 |
| Nintendo 3DS, 6th generation | X, Y, Omega Ruby, Alpha Sapphire |
| Nintendo 3DS, 7th generation | Sun, Moon, Ultra Sun, Ultra Moon |

Any pair inside a generation works, including the same game twice (Red ↔ Blue, Yellow ↔ Yellow, Ruby ↔ FireRed...), and the Time Capsule between
the first and second generations works too. In the launcher, **Play in a group** and
**Time Capsule** open both games with the cable already connected. Every pair up to the DS was tested by trading on screen with real ROMs, and
every pair of the Game Boy, Color and Game Boy Advance also by battling over the cable: see
[the verification](docs/conexao-entre-janelas.md) (in Portuguese).

### Play together on the DS, with up to four windows

The DS has no cable: its windows talk through an emulated local Wi-Fi chip. Turn on **Local wireless** in each window's menu, or use
**Play in a group** in the launcher, which opens 2 to 4 windows of the same generation already connected and side by side on the screen
(different games can all use profile 1; the same game twice needs different profiles). Checked on screen with real ROMs:

- **Union Room** in both generations, with 2, 3 and 4 windows: trades and battles in every pair of games, the Spin Trade and, in the
  4th generation, the chat.
- **Group activities** with up to four windows: Multi Battle (4th generation) and Battles for four (5th), the Link Pokéathlon (HeartGold
  and SoulSilver), Poffin making and Super Contests (Diamond, Pearl and Platinum), joining a Funfest Mission and the **Xtransceiver**,
  with calls and minigames (Black 2 and White 2; register friends with a Friend Code and save the game from the menu before calling).
- **5th-generation infrared** (C-Gear > IR): trades, battles, Friend Code and Feeling Check.
- **Pal Park and Poké Transfer**: a 4th-generation game can take a Game Boy Advance game as its cartridge and migrate Pokémon from that
  game's real save (backed up before the first write), and a 5th-generation game can receive Pokémon through the Poké Transfer. The
  launcher sets both up.

Most of this was checked by scripted test runs, plus a manual run-through with the launcher; a Funfest Mission was joined but not
played to the end. Not simulated: real networks, the Pokéwalker and Wi-Fi Connection. Details and what was verified:
[the DS connection](docs/conexao-entre-janelas.md#nintendo-ds) (in Portuguese).

### Play together on the 3DS too, even the online modes

Turn on **Local wireless** in each window (or use **Play in a group**, 2 to 4 windows). Games of the same generation see each other by local
wireless, infrared (6th generation), StreetPass and the games' own **internet** mode, which is answered by the program itself for the
windows open on your computer; nothing leaves it. Trades, battles, Wonder Trade, GTS, Battle Spot, battle videos and Festival Plaza missions
were played with the real games and test saves: see [the 3DS connection](docs/conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon) (in Portuguese).

### Move Pokémon from game to game in the launcher

The **Transfer** tab moves Pokémon between the boxes of two of your builds by drag and drop, with no minigame and no second window: inside a
generation, and forward from the Game Boy to the 3DS (1 ↔ 2, 1 and 2 → 7, 2 → 3, 3 → 4, 4 → 5, 5 → 6 and 7, 6 → 7). Each Pokémon is shown with its
stats, moves, IVs and EVs. Moving to a newer generation is one way, as it was on the consoles, and both saves are backed up before the first write.

### Four profiles per game, and saves that do not get corrupted

Each game has four independent profiles, each one with its own save and no second copy of the game. Opening a save that is already open in
another window is refused with a message that explains how to use another profile, and saves are written atomically (temporary file,
`fsync`, rename), so a crash or a full disk never leaves half a save behind.

### And also

- **Measured against the references, not assumed.** Each engine was compared pixel by pixel with its reference (mGBA for Game Boy, Color and
  Game Boy Advance; melonDS for the DS): in the scenes measured on all 20 games in November 2026, 0.00% of the pixels differ. The
  [report](docs/conformidade-2026-11-11.md) (in Portuguese) separates what was measured from what was not verified.
- **Turbo and slow motion that sound right.** From 0.1x to 16x (2x by default), plus a maximum-speed mode; by default the sound is
  stretched in time keeping its pitch (between 0.25x and 4x), or it can follow the speed (higher or lower) or be muted.
- **Controllers without fuss.** Up to four at once, plugged or unplugged while the game runs, with full remapping of keyboard and controller.
- **3D in high resolution.** The DS and 3DS games are drawn above the console's resolution (on by default; it can be turned off in the menu).
- **Smoother motion, if you want it.** An optional **Extra frame** (off by default) turns the 30 images per second of the Game Boy, Color, DS and 3DS
  games into 60, and G-Sync and FreeSync monitors are followed on Windows.
- **Your picture, your way.** Integer or fractional scaling, a "sharp smooth" filter that keeps pixels crisp without uneven sizes, and
  fullscreen on `F11`. On the DS: three screen arrangements (stacked, side by side, big screen), swapping the screens, and the mouse as the
  stylus wherever the touch screen is drawn.
- **A game clock you control.** The games with a clock (Gold, Silver, Crystal, Ruby, Sapphire, Emerald and all the DS games) can follow
  your computer or hold a fixed time that keeps running.
- **Free software.** GPL-3.0 or later, with the source code of each release at the matching tag.

## The games

| Console | Games | Engine | Status |
| --- | --- | --- | --- |
| Game Boy | Red, Blue, Yellow | `systems/gb` | playable |
| Game Boy Color | Gold, Silver, Crystal | `systems/gbc` | playable |
| Game Boy Advance | FireRed, LeafGreen, Ruby, Sapphire, Emerald | `systems/gba` | playable |
| Nintendo DS | Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 | `systems/nds` | playable |
| Nintendo 3DS | X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun, Ultra Moon | `systems/3ds` | playable, and the newest engine: each game was taken from the opening to the overworld, saved and continued, but no story was played to the end ([what was checked, game by game](docs/jogos.md#painel-de-status-do-3ds-23122026), in Portuguese) |

Every playable game has: keyboard and controller with remapping, an in-game menu (Esc, or R3 on the controller), turbo and slow motion, volume, four
profiles per game with a save lock, a configurable clock (in the games that have one) and a windowless mode for testing. Game Boy,
Game Boy Color and Game Boy Advance games also have a link cable between two windows (trades and battles); the DS and the 3DS have both
screens, the mouse as the stylus, and the wireless connection described above.

## Quick start: the launcher

1. Download the launcher for your system from the [Releases page](https://github.com/GianBala/ROM-Capsule/releases) (`RomCapsuleLauncher.exe` for Windows, `RomCapsuleLauncher-x86_64.AppImage` for
   Linux). It is a single file and needs nothing installed.
2. Pick a game on the left and **choose your ROM**. The launcher checks the file by its contents and refuses a ROM that belongs to
   another game.
3. Press **Create build**. A few seconds later you get **Play**, with a tab for each of the four profiles.

What the launcher does for you:

- **Works with a controller too** (Xbox, PlayStation and others): everything except typing and choosing files.
- **Validates the ROM** (verified copy, other region or revision with a warning, wrong game, damaged, compressed) before building.
- **Builds one executable per game** and keeps it organized in its own folder: the executable, an adaptive shortcut that opens the
  first free profile (open it twice to play two windows at once), and, when you choose your own folder, `saves/` and
  `settings.cfg` next to it, so the whole game can be moved as one folder. The ROM is read from inside the executable: it is never
  extracted, so there is no second copy of it on your disk.
- **Adopts a build that is already there**: pointing a game to a folder that holds its executable uses it instead of building again.
- **Opens the games already connected** (Play in a group): one more game of the same generation on the Game Boy, Color and Game Boy
  Advance, or up to three more on the DS and the 3DS, side by side, each with its profile.
- **Opens the Time Capsule**: a first-generation game and a second-generation one, joined by the cable, ready to trade.
- **Sets up the Pal Park and the Poké Transfer** for the 4th-generation DS games: it picks the Game Boy Advance cartridge (and which of
  its profiles), or opens the game that sends Pokémon to a 5th-generation one.
- **Creates shortcuts** on the desktop and in the start/applications menu, if you want them.
- **Keeps your saves safe**: changing the folder copies the saves instead of moving them, and removing a build never touches the
  saves unless you explicitly ask for it.
- **Speaks English and Brazilian Portuguese** (menu → Language; English is the default) and has light and dark themes.

Where things go with the default location: the executable and its shortcut in `%LOCALAPPDATA%\ROM-Capsule\games\<Game>\` (Linux:
`~/.local/share/rom-capsule/games/<Game>/`); the saves, the settings and the session log in the per-game data folder the engine has
always used, under `%APPDATA%` on Windows and `~/.local/share` on Linux. **Explore files** opens that folder.

## Building from source

You need `make`, a C compiler, Python 3 and SDL2. The launcher also needs a C++ compiler, CMake, Ninja and curl: its first build
downloads SDL 3 (checked by SHA-256) and compiles it statically. On Windows use the MSYS2 MINGW64 shell; on Linux, the Docker image in
`launcher/docker` builds everything with an old glibc so the result runs on current distributions.

```sh
# a single game from source, for development (the ROM stays in games/Pokemon-Red/rom/, never committed)
cp "Pokemon - Red Version.gb" games/Pokemon-Red/rom/
make GAME=Red run

# a standalone executable of one game
make GAME=Red windows        # games/Pokemon-Red/dist/PokemonRed.exe
make GAME=Red appimage       # games/Pokemon-Red/dist/PokemonRed.AppImage

# the launcher itself (it carries the engines of every game inside)
make -j6 stubs-windows       # the engines (stubs-linux on Linux)
make launcher-windows        # build/launcher/RomCapsuleLauncher.exe
make launcher-appimage       # build/launcher/RomCapsuleLauncher-x86_64.AppImage (inside the Docker image)
```

Tests (none of them needs a commercial ROM):

| Command | What it checks |
| --- | --- |
| `make test` | the unit and behaviour tests of the engines (`SYS=nds` for one) |
| `make test-roms` | third-party test ROMs (Mooneye, Blargg, acid2…), downloaded with a verified SHA-256 |
| `make launcher-test` | the launcher core: ROM identification, executable building, saves, shortcuts |
| `make launcher-ui-test` | the launcher interface, driven without a window by synthetic input |
| `make docs-check` | links, anchors and tables of the documentation |
| `common/scripts/ci.sh` | all of the above in one command, for continuous integration |

## Repository layout

```
games/Pokemon-<Game>/   only what belongs to a game: game.conf and its assets (rom/, build/, dist/ are git-ignored)
systems/<console>/      one emulation engine per console: gb, gbc, gba, nds, 3ds
common/                 everything that does not depend on the console: window, input, menu, settings, clock, link, packaging
launcher/               the launcher: C core, Dear ImGui interface, tests, packaging
docs/                   the documentation (in Portuguese for now)
```

A bug in an engine is fixed once in `systems/<console>/src` and applies to every game of that console; a bug in the menu, settings,
clock or link is fixed once in `common/src` and applies to all of them.

## Documentation

The full documentation lives in [`docs/`](docs/README.md) and is currently written in Portuguese: an
[overview](docs/visao-geral.md), the [architecture](docs/arquitetura.md), a [page per game](docs/jogos.md) and [per console](docs/sistemas/),
the [testing and verification](docs/testes-e-verificacao.md) approach, the [decisions](docs/decisoes.md) behind the project and its
[known limitations](docs/limitacoes-e-futuro.md). Translating it is a welcome first contribution.

## How to test and report bugs

Found something wrong? [Open an issue](https://github.com/GianBala/ROM-Capsule/issues/new/choose), in English or Portuguese. The form
asks for:

- **The version**: press `Esc` in the game; the line below the menu items shows it (for example `ROM Capsule 2.3`). It is the
  version of the launcher that built that game; the launcher's own is in **About**.
- **The log of the session**: a game opened by the launcher or by its shortcut writes `<game>.log` next to its save (`pokemon-red.log`, and
  `pokemon-red-perfil2.log` for profile 2). In the launcher, select the game and click **Explore files**. Copy it before opening the game
  again: each session starts a new log.
- **Screenshots or a short video**, and the save (`.sav`, in a `.zip`) when the problem depends on where you are in the game.

**Never attach a ROM or an executable built by the launcher**: they contain the game. Security problems go through
[SECURITY.md](SECURITY.md), not public issues.

### Known limitations

- Windows 10 (1803 or newer) and 11, and Linux, on x86-64. No macOS.
- Playing with others (link cable, DS and 3DS wireless and infrared) works between windows on the same computer or between devices on the same local network (**Play over the network** in the launcher): 2 devices for Game Boy, Color and Advance, up to 4 for DS and 3DS. Not over the internet. Pal Park works on one computer only.
- No online services: Wi-Fi Connection (GTS, online battles, Global Link), the Pokéwalker and real wireless networks are not simulated.
- 3DS: the ROM must be a decrypted `.3ds`/`.cci` image; no stereoscopic 3D, no voice chat. Local wireless, infrared, StreetPass and the online modes work only between windows on the same computer or devices on the same local network. It is the
  heaviest engine: it needs a processor with several fast cores (the measurements are in the [3DS page](docs/sistemas/nintendo-3ds.md#tempo-por-quadro), in Portuguese).
- The executables are not signed, so Windows SmartScreen may warn the first time (**More info** → **Run anyway**). On Linux, make the
  AppImage executable; if it does not start (some distributions lack FUSE), run it with `--appimage-extract-and-run`.

## Contributing

Fixes, new test ROMs and translations are welcome too. Read the [contribution rules](docs/manutencao.md) first (in Portuguese): ROMs,
executables and saves are never committed, and a change that touches an engine should keep `make test` and `make test-roms` green. By
contributing you agree that your work is released under the license below.

## Legal

The code and documentation of this project are released under the [GNU General Public License, version 3 or (at your option) any later
version](LICENSE). Part of the Nintendo DS 3D engine (`systems/nds/src/gpu3d.c`) derives from [melonDS](https://github.com/melonDS-emu/melonDS)
(GPL-3.0 or later) and carries its notices. The programs it produces also contain third-party software, whose notices are in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and inside the launcher (About → View the license texts). The source code of each release is the
matching tag of this repository.

The license covers this project's code only. *Pokémon*, the names of the games and the game artwork belong to their owners and are
not covered by it (section 9 of the notices).

**Your ROM stays yours, and so does the executable that holds it.** Every executable the launcher builds has your ROM inside, so it
is for your own use. Do not upload or share it: share the launcher instead, and let each person build their own from their own copy.
