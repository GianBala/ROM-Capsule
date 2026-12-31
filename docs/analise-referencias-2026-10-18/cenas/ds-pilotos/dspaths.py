"""Caminhos do ambiente dos pilotos do DS (conexão entre janelas), todos por variável de ambiente.
DS_REPO    raiz do repositório (padrão: 4 níveis acima desta pasta)
DS_WORK    pasta de trabalho: sessões ao vivo em live/ e resultados em res/ (padrão: build/tmp/ds-pilotos)
DS_ROMS    pasta das ROMs do DS, com "Pokemon - <Jogo> Version.nds" (padrão: a do desenvolvedor)
DS_SAVES   pasta dos saves do launcher, com "<Pasta do jogo>/saves/pokemon-<jogo>.sav" (padrão: a do desenvolvedor)
DS_SDL2    pasta bin da SDL2 do MinGW-w64, que entra no PATH dos jogos (padrão: build/tools/sdl2-mingw/..., baixada pelo windows.sh)
DS_EXE_DIR executáveis de ensaio <bin>_dbg.exe no lugar dos de produção (a variável DBG_EXE_DIR do live.py continua valendo)
Os saves usados pelos pilotos são sempre CÓPIAS: o original nunca é aberto pelo emulador."""
import os
D = os.path.dirname(os.path.abspath(__file__))
REPO = (os.environ.get("DS_REPO") or os.path.abspath(os.path.join(D, "..", "..", "..", ".."))).replace("\\", "/")
WORK = (os.environ.get("DS_WORK") or os.path.join(REPO, "build", "tmp", "ds-pilotos")).replace("\\", "/")
ROMS = (os.environ.get("DS_ROMS") or "E:/Jogos_Emulador/Nintendo DS").replace("\\", "/")
SAVES = (os.environ.get("DS_SAVES") or "E:/Documentos/PokemonCapsule").replace("\\", "/")
SDL2_BIN = (os.environ.get("DS_SDL2") or REPO + "/build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32/bin").replace("\\", "/")
NOME = {"Black2": "Black Version 2", "White2": "White Version 2"}
os.makedirs(WORK + "/live", exist_ok=True); os.makedirs(WORK + "/res", exist_ok=True)

def rom(g):
    return f"{ROMS}/Pokemon - {NOME.get(g, g + ' Version')}.nds"

def orig_sav(g):
    return f"{SAVES}/Pokémon {g.replace('2', ' 2')}/saves/pokemon-{g.lower()}.sav"


def lan(args, env, sock, quem):
    """LAN=1: o jogo pela rede local (ds_net.h) em vez de entre janelas, cada um em um "computador" (quem), por TCP em 127.0.0.1.
    POKE_LAN_LAT_US e POKE_LAN_JIT_US põem atraso e oscilação, POKE_LAN_VEL a velocidade (1 = a do jogo)."""
    import hashlib
    if not os.environ.get("LAN"): return args, env
    return args + ["--lan"], dict(env, POKE_LAN_MACHINE=str(quem), POKE_AIR_PORTS=str(20000 + int(hashlib.md5(sock.encode()).hexdigest()[:6], 16) % 3400 * 8))
