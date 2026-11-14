#!/bin/sh
# Monta Pokemon-<Jogo>/dist/<Jogo>.exe: um .exe só, com a SDL2 ligada dentro e a ROM embutida no fim do arquivo (o equivalente do AppImage).
# Na primeira execução o .exe extrai a ROM para %LOCALAPPDATA%\<DIR>\ e cria o atalho "<Nome>.lnk" ao lado dele, na dist\ (abre no primeiro save livre, --perfil auto); os saves ficam em %APPDATA%\<DIR>\.
# Uso pessoal: o .exe contém a ROM, então não o distribua.
# Funciona no Linux (cross-compila com o pacote mingw-w64) e no Windows (MSYS2, shell MINGW64: mingw-w64-x86_64-gcc, binutils, make, python-pillow).
# Uso: common/scripts/windows.sh <Jogo> [ROM]   (ou make GAME=<Jogo> windows; ROMFILE=/caminho para outra ROM)
set -eu
cd "$(dirname "$0")/../.."
GAME="${1:?uso: common/scripts/windows.sh <Jogo> [ROM]}"
D="games/Pokemon-$GAME"
[ -f "$D/game.conf" ] || { echo "jogo desconhecido: $GAME (falta $D/game.conf)" >&2; exit 1; }
. "$D/game.conf"
OUT="$D/dist/${APPIMAGE%.AppImage}.exe"
ROM="${2:-${ROMFILE:-$D/rom/$ROM}}"
[ -f "$ROM" ] || { echo "ROM não encontrado: $ROM" >&2; exit 1; }
command -v "${WIN_CC:-x86_64-w64-mingw32-gcc}" >/dev/null 2>&1 || { echo "compilador MinGW-w64 não encontrado (Ubuntu: sudo apt install gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64; MSYS2: pacman -S mingw-w64-x86_64-gcc)" >&2; exit 1; }

# a SDL2 de desenvolvimento para MinGW (cabeçalhos e libSDL2.a), baixada uma vez e conferida
SDL_VER=2.30.11
SDL_SHA=0590db0a47b564aab92499ed03eaa75db9aee17c371080caa3b05df9d49d9ff9
SDL_DIR=build/tools/sdl2-mingw
if [ ! -x "$SDL_DIR/SDL2-$SDL_VER/x86_64-w64-mingw32/bin/sdl2-config" ]; then
  mkdir -p "$SDL_DIR"
  curl -fsSL -o "$SDL_DIR/sdl2.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VER/SDL2-devel-$SDL_VER-mingw.tar.gz"
  echo "$SDL_SHA  $SDL_DIR/sdl2.tar.gz" | sha256sum -c - || { rm -f "$SDL_DIR/sdl2.tar.gz"; exit 1; }
  tar -xzf "$SDL_DIR/sdl2.tar.gz" -C "$SDL_DIR"
fi

# o Python que empacota (no Windows, python3 pode ser só o atalho da Microsoft Store)
if [ -z "${PYTHON:-}" ]; then
  for p in python3 python py; do
    if "$p" -c 'import hashlib' >/dev/null 2>&1; then PYTHON=$p; break; fi
  done
fi
[ -n "${PYTHON:-}" ] || { echo "python3 não encontrado" >&2; exit 1; }

rm -f "$D/build/win/$BIN.exe" # sempre refaz: o subsistema (janela ou console) não entra nas dependências do make
make --no-print-directory GAME="$GAME" WIN_SDL="$SDL_DIR/SDL2-$SDL_VER/x86_64-w64-mingw32" build-win

# [.exe][ROM][trailer de 40 bytes: "PKNPACK1", tamanho da ROM (u64), extensão (8), id = início do SHA-256 da ROM (16)]; o winpack.c lê isto
mkdir -p "$D/dist"
"$PYTHON" - "$D/build/win/$BIN.exe" "$ROM" "$OUT" <<'PY'
import hashlib, os, shutil, struct, sys
exe, rom, out = sys.argv[1:4]
ext = os.path.splitext(rom)[1].lstrip(".").lower().encode()
assert 0 < len(ext) < 8, "extensão de ROM inesperada"
rom_size = os.path.getsize(rom)
h = hashlib.sha256()
if ext == b"3ds":  # imagem de cartucho (2 a 4 GiB): o preenchimento depois da última partição não entra no .exe, e a identificação não lê os gigabytes
    with open(rom, "rb") as f:
        hdr = f.read(0x4000)
    assert hdr[0x100:0x104] == b"NCSD", "imagem de 3DS inesperada (falta o NCSD)"
    fim = max(sum(struct.unpack_from("<II", hdr, 0x120 + 8 * i)) * 0x200 for i in range(8))
    assert 0 < fim <= rom_size, "tabela de partições do NCSD inesperada"
    rom_size = fim
    h.update(hdr)
    h.update(struct.pack("<Q", rom_size))
else:
    with open(rom, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
tmp = out + ".tmp"
with open(tmp, "wb") as o:
    with open(exe, "rb") as f:
        shutil.copyfileobj(f, o, 1 << 20)
    with open(rom, "rb") as f:
        left = rom_size
        while left:
            chunk = f.read(min(left, 1 << 20))
            assert chunk, "a ROM acabou antes do esperado"
            o.write(chunk)
            left -= len(chunk)
    o.write(struct.pack("<8sQ8s16s", b"PKNPACK1", rom_size, ext, h.hexdigest()[:15].encode()))
os.replace(tmp, out)
PY
echo "$OUT ($(du -h "$OUT" | cut -f1))"

# no Windows, já cria o atalho ao lado do .exe (no Linux o .exe faz isto na primeira execução)
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) "$OUT" --integrate ;; esac
