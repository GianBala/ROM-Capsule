"""Pal Park, F5.6 do plano da conexão do DS: a MIGRAÇÃO do cartucho de GBA para o Platinum (opção "MIGRATE FROM <jogo>" do menu inicial), do título até "Six Pokémon safely migrated".
Ferramenta de TESTE, código nosso. Usa o solo.py (um jogo só, modo remoto) e cópias dos saves.

Uso: palpark_migra.py PASTA_DA_SESSAO EXE_DO_DS ROM_DO_DS SAVE_DO_DS ROM_DO_GBA SAVE_DO_GBA [--colunas X,X,X,X,X,X] [--linha Y] [--abaixo N] [--toques X:Y,...]
  O save do DS tem de estar diante do atendente do Pal Park (qualquer lugar serve para a migração, que acontece no menu inicial); o relógio é CLOCK (padrão: hoje).
Os seis escolhidos são os da primeira linha da caixa que o jogo abre (a caixa ATUAL do save do GBA; toques em y=45, x = 28 68 106 148 187 230; `--linha` muda o y e `--toques X:Y,...` dá os seis toques); a tela do jogo é de toque: YES fica em (224, 74).
`--abaixo N`: quantas vezes "para baixo" do CONTINUE até "MIGRATE FROM" (Platinum e Pearl: 2; Diamond: 3; HeartGold e SoulSilver: 4). Com a variável PALPARK_ORACULO=caminho do `palpark_mel.exe` (ds-wifi/palpark_mel.cpp) o mesmo roteiro roda no melonDS.
Imprime uma linha por etapa com o texto que o jogo mostrou (por captura: `PASTA/shots/NNNN.png`) e termina com o resultado dos arquivos (saves gravados)."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo

YES = (224, 74)
COLUNAS = [28, 68, 106, 148, 187, 230]


def main(a):
    pasta, exe, rom, sav, grom, gsav = a[:6]
    extra = a[6:]
    cols, linha = COLUNAS, 45
    if "--colunas" in extra: cols = [int(x) for x in extra[extra.index("--colunas") + 1].split(",")]
    if "--linha" in extra: linha = int(extra[extra.index("--linha") + 1])
    toques = [tuple(int(v) for v in t.split(":")) for t in extra[extra.index("--toques") + 1].split(",")] if "--toques" in extra else None   # X:Y,X:Y,...: os seis a tocar, no lugar da linha
    abaixo = int(extra[extra.index("--abaixo") + 1]) if "--abaixo" in extra else 2     # quantos "para baixo" do CONTINUE até MIGRATE FROM (Platinum: 2)
    orac = os.environ.get("PALPARK_ORACULO")                  # o executor do oráculo (ds-wifi/palpark_mel.cpp): o mesmo roteiro no melonDS, para comparar (F5.8)
    if orac:
        os.makedirs(pasta, exist_ok=True)
        for f in ("cmd.txt", "out.txt", "stop"):
            try: os.remove(f"{pasta}/{f}")
            except FileNotFoundError: pass
        os.makedirs(f"{pasta}/shots", exist_ok=True)
        open(f"{pasta}/id.txt", "w").write("0"); open(f"{pasta}/out.txt", "w").close()
        env = dict(os.environ, PATH=os.environ.get("MINGW_BIN", "C:/msys64/mingw64/bin") + os.pathsep + os.environ["PATH"])   # as DLLs do MinGW (libstdc++, libzstd) que o executor do oráculo usa
        srv = subprocess.Popen([orac, rom, sav, pasta, grom, gsav, "--clock", os.environ.get("CLOCK", "2026-11-18T12:00")], stdout=subprocess.DEVNULL, stderr=open(f"{pasta}/err.txt", "w"), env=env)
    else:
        faixa = os.environ.get("PALPARK_GBA_FAIXA")                # "DESLOCAMENTO:TAMANHO": a ROM do GBA é essa faixa do arquivo (o executável que o launcher monta, com a ROM no fim), como o launcher passa ao jogo
        extra_s2 = ["--slot2-offset", faixa.split(":")[0], "--slot2-size", faixa.split(":")[1]] if faixa else []
        srv = subprocess.Popen([sys.executable, f"{D}/solo.py", "serve", pasta, exe, rom, sav, "--slot2", grom, "--slot2-save", gsav] + extra_s2, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(100):
        if os.path.exists(f"{pasta}/out.txt"): break
        time.sleep(0.2)
    def run(n): solo.wait(pasta, solo.send(pasta, f"run {n}"))
    def key(k, h=4): solo.wait(pasta, solo.send(pasta, f"key {k} {h}"))
    def tap(x, y, h=8): solo.wait(pasta, solo.send(pasta, f"tap {x} {y} {h}"))
    def etapa(nome): print("etapa:", nome, "-> captura", solo.shot(pasta), flush=True)
    run(1000); key("start"); run(130); key("start"); run(200)
    for _ in range(abaixo): key("down"); run(40)
    etapa("menu com o cursor em MIGRATE FROM ...")
    key("a"); run(250); etapa("pergunta do cartucho de GBA")
    tap(*YES); run(300); etapa("aviso: nao volta ao cartucho")
    key("a"); run(250); etapa("pergunta do cartao de DS")
    tap(*YES); run(300); key("a"); run(350); etapa("escolha dos seis")
    for x, y in toques or [(x, linha) for x in cols]: tap(x, y); run(60)
    run(200); etapa("os seis escolhidos")
    tap(*YES); run(400); etapa("ultimo aviso")
    tap(*YES); run(600); etapa("migrados")
    run(2400)                                                   # o jogo ainda grava as duas Flash (a do GBA e a do DS) depois da mensagem; copiar antes disso pega uma gravação pela metade
    solo.wait(pasta, solo.send(pasta, "save"))
    solo.cmd(pasta, ["quit"]); srv.wait(timeout=30)


if __name__ == "__main__":
    main(sys.argv[1:])
