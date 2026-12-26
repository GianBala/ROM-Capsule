# Third-party notices

ROM Capsule's own code is released under the [GNU General Public License, version 3 or (at your option) any later version](LICENSE), Copyright (C) 2026 GianBala.
Part of it, `systems/nds/src/gpu3d.c`, derives from melonDS (see [section 11](#11-code-derived-from-melonds)). The programs it produces contain the third-party software
listed below, and their licenses ask for the notices to travel with the program. This file is that notice: it is kept in the source tree and published with every release.

| Component | License | Where it is used |
| --- | --- | --- |
| [Dear ImGui](#1-dear-imgui) 1.92.9b | MIT | the launcher interface (`launcher/third_party/imgui`) |
| [ProggyClean and ProggyForever](#2-proggyclean-and-proggyforever) | MIT | fallback fonts built into Dear ImGui (`launcher/ui/fonts.cpp`) |
| [stb libraries](#3-stb-libraries) | MIT or public domain | font rasterizing, PNG reading and (tests only) PNG writing in the launcher |
| [Zstandard](#4-zstandard) 1.5.7 (decoder only) | BSD-3-Clause | the launcher unpacks the game engines it carries (`launcher/core/stubs.c`) |
| [SDL3](#5-sdl2-and-sdl3) 3.2.30 | zlib | window and input of the launcher |
| [SDL2](#5-sdl2-and-sdl3) 2.30.11 | zlib | window, sound and input of every game engine (`common/src`), which the launcher also carries |
| [DejaVu Sans Mono Bold](#6-dejavu-sans-mono-bold-bitstream-vera) | Bitstream Vera | the 8x16 bitmap font of the in-game menu (`common/src/font.h`) |
| [AppImage runtime](#7-appimage-runtime) | MIT, with LGPL-2.1, BSD and zlib parts | every `.AppImage` |
| [Compiler runtimes](#8-compiler-runtimes) | GPL-3.0 with the GCC Runtime Library Exception; LGPL | every executable |
| [melonDS](#11-code-derived-from-melonds) (parts of the DS 3D engine) | GPL-3.0 or later | `systems/nds/src/gpu3d.c` |

Each game executable the launcher builds also contains the user's own ROM. It is for personal use and must not be shared; see the
[README](README.md#legal).

## 1. Dear ImGui

Used for the launcher interface, together with its SDL3 and SDL renderer backends, copied unchanged into `launcher/third_party/imgui`.
Source: <https://github.com/ocornut/imgui>

```
The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 2. ProggyClean and ProggyForever

Two small fonts that Dear ImGui carries inside `imgui_draw.cpp`. The launcher draws its text with the fonts of the user's system and
falls back to ProggyForever only when none is found. Both are MIT licensed.
Sources: <https://github.com/bluescan/proggyfonts> and <https://github.com/ocornut/proggyforever>

ProggyClean:

```
MIT License

Copyright (c) 2004, 2005 Tristan Grimmer

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

ProggyForever:

```
MIT License

Copyright (c) 2026 Disco Hello
Copyright (c) 2019, 2023 Tristan Grimmer

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 3. stb libraries

`stb_truetype`, `stb_rect_pack` and `stb_textedit` (inside Dear ImGui, as `imstb_*.h`), `stb_image` 2.30 and `stb_image_write` 1.16
(`launcher/third_party/stb`). By Sean Barrett and contributors; each file offers a choice between the MIT license and the public
domain, and this project uses them under the MIT license, reproduced here.
Source: <https://github.com/nothings/stb>

```
MIT License

Copyright (c) 2017 Sean Barrett

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 4. Zstandard

Only the decompressor is built into the launcher (`launcher/third_party/zstd`, version 1.5.7); compressing is done at build time by
an external tool that is not distributed. Zstandard is offered under the BSD license below or under the GPLv2, and this project uses
it under the BSD license.
Source: <https://github.com/facebook/zstd>

```
BSD License

For Zstandard software

Copyright (c) Meta Platforms, Inc. and affiliates. All rights reserved.

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

 * Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

 * Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

 * Neither the name Facebook, nor Meta, nor the names of its contributors may
   be used to endorse or promote products derived from this software without
   specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## 5. SDL2 and SDL3

SDL3 3.2.30 is linked statically into the launcher. SDL2 2.30.11 is linked statically into each game engine; the engines are carried
inside the launcher, so both go in the launcher program. Both use the zlib license, with the same text.
Source: <https://github.com/libsdl-org/SDL>

SDL3:

```
Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
  
This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:
  
1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required. 
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

SDL2:

```
Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
  
This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:
  
1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required. 
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

SDL reads some controllers (PlayStation and Nintendo) through a copy of HIDAPI that it carries. HIDAPI offers a choice of licenses; this one is used:

```
 HIDAPI - Multi-Platform library for
 communication with HID devices.

 Copyright 2009, Alan Ott, Signal 11 Software.
 All Rights Reserved.
 
 This software may be used by anyone for any reason so
 long as the copyright notice in the source files
 remains intact.
```

## 6. DejaVu Sans Mono Bold (Bitstream Vera)

`common/scripts/gen-font.py` rasterizes DejaVu Sans Mono Bold into the 8x16 bitmap table of `common/src/font.h`, which draws the text of
the in-game menu. The font is not shipped as a file. The DejaVu fonts derive from Bitstream Vera, and the license below asks for its
notice to accompany copies of the font. The changes made by the DejaVu project are in the public domain.
Source: <https://dejavu-fonts.github.io/>

```
Copyright (c) 2003 by Bitstream, Inc. All Rights Reserved.
Bitstream Vera is a trademark of Bitstream, Inc.
DejaVu changes are in public domain.

Permission is hereby granted, free of charge, to any person obtaining a copy
of the fonts accompanying this license ("Fonts") and associated
documentation files (the "Font Software"), to reproduce and distribute the
Font Software, including without limitation the rights to use, copy, merge,
publish, distribute, and/or sell copies of the Font Software, and to permit
persons to whom the Font Software is furnished to do so, subject to the
following conditions:

The above copyright and trademark notices and this permission notice shall
be included in all copies of one or more of the Font Software typefaces.

The Font Software may be modified, altered, or added to, and in particular
the designs of glyphs or characters in the Fonts may be modified and
additional glyphs or characters may be added to the Fonts, only if the fonts
are renamed to names not containing either the words "Bitstream" or the word
"Vera".

This License becomes null and void to the extent applicable to Fonts or Font
Software that has been modified and is distributed under the "Bitstream
Vera" names.

The Font Software may be sold as part of a larger software package but no
copy of one or more of the Font Software typefaces may be sold by itself.

THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF COPYRIGHT, PATENT,
TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL BITSTREAM OR THE GNOME
FOUNDATION BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, INCLUDING
ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL DAMAGES,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM OTHER DEALINGS IN THE
FONT SOFTWARE.

Except as contained in this notice, the names of Gnome, the Gnome
Foundation, and Bitstream Inc., shall not be used in advertising or
otherwise to promote the sale, use or other dealings in this Font Software
without prior written authorization from the Gnome Foundation or Bitstream
Inc., respectively. For further information, contact: fonts at gnome dot
org.
```

## 7. AppImage runtime

The `.AppImage` files (the launcher's and each game's) are assembled with `appimagetool` 1.9.1 (SHA-256
`ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0`), which prepends the AppImage `type2-runtime` to the file. That
runtime is MIT licensed and statically contains these components:

| Component | License | Source |
| --- | --- | --- |
| type2-runtime | MIT | <https://github.com/AppImage/type2-runtime> |
| musl libc | MIT | <https://git.musl-libc.org/cgit/musl> |
| squashfuse | BSD-2-Clause | <https://github.com/vasi/squashfuse> |
| libzstd | BSD-3-Clause | <https://github.com/facebook/zstd> |
| zlib | zlib | <https://github.com/madler/zlib> |
| **libfuse** | **LGPL-2.1** | <https://github.com/libfuse/libfuse> |

libfuse is under the GNU Lesser General Public License, version 2.1 (<https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html>).
The source code of the runtime and of its libraries is available at the addresses above, at the versions published with
`appimagetool` 1.9.1. Anyone can replace the runtime of an AppImage by building it again with `appimagetool --runtime-file`.

## 8. Compiler runtimes

The Windows executables are built with MinGW-w64 and the GCC runtime libraries (`libgcc`, `libstdc++`) linked statically. They are
licensed under the GPL version 3 **with the GCC Runtime Library Exception**, which allows linking them into a program under another
license without extending the GPL to it. The Linux executables link the GNU C library dynamically (LGPL), so nothing is redistributed.

## 9. What the GPL does not cover

The GPL applies to the code and documentation written for this project. It does not apply to, and gives no right over:

- the names *Pokémon* and the titles of the games, the logos, characters and every other trademark, which belong to Nintendo, Game
  Freak, Creatures and The Pokémon Company;
- the game artwork in the repository (the icons under `games/*/assets` and what is derived from them), which belongs to its owners
  and is used only to tell the games apart;
- the games themselves: no ROM is included or downloaded, and none may be redistributed.

This is an independent project. It is not affiliated with, authorized or endorsed by any of those companies.

## 10. Used only to develop and test (not distributed)

These are downloaded or run on the developer's machine and never go into a release:

- test ROMs, fetched with a pinned SHA-256 into `build/` and never redistributed, each under its author's license:
  [jsmolka/gba-tests](https://github.com/jsmolka/gba-tests) (MIT) and
  [c-sp/game-boy-test-roms](https://github.com/c-sp/game-boy-test-roms) v7.0 (Blargg, acid2, Mooneye, SameSuite and others);
- build tools: GNU Make, GCC, MinGW-w64/MSYS2, CMake, Docker with an Ubuntu image, Python with Pillow, and the `zstd` program;
- mGBA (MPL-2.0), melonDS (GPL-3.0 or later), Azahar and Citra (GPL-2.0 or later), DeSmuME and Gambatte, used as references to compare behavior. Apart from what
  [section 11](#11-code-derived-from-melonds) records, no code or table from them was found copied: their behavior was measured by running them, and their source was also read to
  understand it (the project's own record of this, and of the recommendation to get a legal opinion on independence before publishing, is in `docs/guia-revisao-de-conformidade.md`). The comparison programs under
  `docs/analise-referencias-2026-10-18/` are this project's own code and are not built or distributed.

## 11. Code derived from melonDS

`systems/nds/src/gpu3d.c` (the Nintendo DS 3D geometry engine and software rasterizer) was written reading the source of
[melonDS](https://github.com/melonDS-emu/melonDS) (`GPU3D.cpp`, `GPU3D_Soft.h` and `GPU3D_Soft.cpp`, commit `906e9ebb27da8c6a715cd7abab4abfe8a8d29427`) and contains
passages translated from it from C++ to C, among them the edge setup (`slope_setup`, from `Slope::Setup`), the vertex reuse of quad strips and parts of the per-line
rasterization. A similarity measurement (token windows with comments removed and identifiers normalized) found 3.9% of that file in long runs shared with melonDS, in
ten ranges of lines. The other engines showed no such runs: Game Boy and Game Boy Color 0%, Game Boy Advance 0.3% and, in the rest of the DS and in the 3DS engine, only
structural coincidences (a `switch` dispatch, `enum` and `typedef` lines).

melonDS is Copyright 2016-2026 the melonDS team and is licensed under the GNU General Public License, version 3 or (at your option) any later version. The file keeps that notice in
its header, and it is why ROM Capsule as a whole is released under that license.

For transparency: the automatic palette of Pokémon Blue in `games/Pokemon-Blue/game.conf` (`7FFF,7E8C,7C00,0000`) equals `PAL28` in mGBA's `src/gb/overrides.c` (MPL-2.0). It is data
of the Game Boy Color boot ROM, not creative code. No other code or table from mGBA was found copied.
