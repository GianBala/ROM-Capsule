<div align="center">

# ROM Capsule

**The Pokémon games, encapsulated: one self-contained executable per game, with your ROM inside.**

**English** · [Português (Brasil)](README.pt-BR.md)

</div>

ROM Capsule plays the Game Boy, Game Boy Color, Game Boy Advance and Nintendo DS Pokémon games on Windows and Linux. A small
launcher turns **your own ROM** into a standalone executable for each game: double-click it and play, with its own save files, four
independent profiles and no emulator to install or configure.

> **No ROMs are included, and none are ever downloaded.** You need a legally obtained copy of each game you want to play. This is an
> independent hobby project. It is not affiliated with or endorsed by Nintendo, Game Freak, Creatures or The Pokémon Company, and
> *Pokémon* is a trademark of its owners.

## The games

| Console | Games | Engine | Status |
| --- | --- | --- | --- |
| Game Boy | Red, Blue, Yellow | `systems/gb` | playable |
| Game Boy Color | Gold, Silver, Crystal | `systems/gbc` | playable |
| Game Boy Advance | FireRed, LeafGreen, Ruby, Sapphire, Emerald | `systems/gba` | playable |
| Nintendo DS | Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 | `systems/nds` | playable |
| Nintendo 3DS | X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun, Ultra Moon | `systems/3ds` | **in progress**: the engine boots the games but has no GPU, sound or window yet |

Every playable game has: keyboard and controller with remapping, an in-game menu (Esc), turbo and slow motion, volume, four
profiles per game with a save lock, a configurable clock (second generation onwards) and a windowless mode for testing. Game Boy,
Game Boy Color and Game Boy Advance games also have a link cable between two windows (Pokémon trading); the DS has both screens and
the mouse as the stylus.

## Quick start: the launcher

1. Download the launcher for your system from the [Releases page](https://github.com/GianBala/ROM-Capsule/releases) (`RomCapsuleLauncher.exe` for Windows, `RomCapsuleLauncher-x86_64.AppImage` for
   Linux). It is a single file and needs nothing installed.
2. Pick a game on the left and **choose your ROM**. The launcher checks the file by its contents and refuses a ROM that belongs to
   another game.
3. Press **Create build**. A few seconds later you get **Play**, with a tab for each of the four profiles.

What the launcher does for you:

- **Validates the ROM** (verified copy, other region or revision with a warning, wrong game, damaged, compressed) before building.
- **Builds one executable per game** and keeps it organized in its own folder: the executable, an adaptive shortcut that opens the
  first free profile (open it twice to play two windows at once), and, when you choose your own folder, `saves/` and
  `settings.cfg` next to it, so the whole game can be moved as one folder. The ROM is read from inside the executable: it is never
  extracted, so there is no second copy of it on your disk.
- **Creates shortcuts** on the desktop and in the start/applications menu, if you want them.
- **Keeps your saves safe**: changing the folder copies the saves instead of moving them, and removing a build never touches the
  saves unless you explicitly ask for it.
- **Speaks English and Brazilian Portuguese** (menu → Language; English is the default) and has light and dark themes.

Where things go with the default location: the executable and its shortcut in `…/ROM-Capsule/games/<Game>/`, the saves and
settings in the per-game data folder the engine has always used (`%APPDATA%` on Windows, `~/.local/share` on Linux).

## Building from source

You need `make`, a C compiler, Python 3 and SDL2. On Windows use the MSYS2 MINGW64 shell; on Linux, the Docker image in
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
| `make test` | the unit and behaviour tests of the four engines (`SYS=nds` for one) |
| `make test-roms` | third-party test ROMs (Mooneye, Blargg, acid2…), downloaded with a verified SHA-256 |
| `make launcher-test` | the launcher core: ROM identification, executable building, saves, shortcuts |
| `make launcher-ui-test` | the launcher interface, driven without a window by synthetic input |
| `make docs-check` | links, anchors and tables of the documentation |
| `common/scripts/ci.sh` | all of the above in one command, for continuous integration |

## Repository layout

```
games/Pokemon-<Game>/   only what belongs to a game: game.conf and its assets (rom/, build/, dist/ are git-ignored)
systems/<console>/      one emulation engine per console: gb, gbc, gba, nds, 3ds (in progress)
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

## Contributing

The project is being prepared to become open source. Bug reports, fixes, new test ROMs and translations are all welcome. Read the
[contribution rules](docs/manutencao.md) first: ROMs, executables and saves are never committed, and a change that touches an engine
should keep `make test` and `make test-roms` green. By contributing you agree that your work is released under the license below.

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
