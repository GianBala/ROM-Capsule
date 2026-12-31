"""F6, Poké Transfer: leva UM jogo de geração 5 (Black, White, Black 2 ou White 2, com o save no Laboratório do Poké Transfer, diante do cientista) até a tela do Download Play
("Please insert a Pokémon Diamond, Pearl, Platinum, HeartGold, or SoulSilver Version Game Card in the other DS system ...") e o deixa lá, distribuindo, com a sessão aberta.
Ferramenta de TESTE, código nosso; o save é uma CÓPIA.

Uso: lab_distribui.py PASTA_DA_SESSAO EXE ROM SAVE_COPIA PONTO_DE_ENCONTRO [--black2 | --white2]   (PONTO_DE_ENCONTRO "-": o padrão do jogo)
  A sessão fica aberta no modo remoto (com --link no PONTO_DE_ENCONTRO, perfil 1): use `solo.py PASTA run N` para o jogo andar e o `dl_ensaio.py` para ligar um receptor nela.
  Variáveis: CLOCK, SOLO_ENV (ex.: POKE_AIR_LOG=arquivo,POKE_WIFI_LOG=1; só valem os registros em executáveis -DPOKE_TRACE)."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo
from PIL import Image


def main(a):
    pasta, exe, rom, sav, sock = a[:5]
    srv = subprocess.Popen([sys.executable, f"{D}/solo.py", "serve", pasta, exe, rom, sav, "--perfil", "1", "--link"] + ([] if sock == "-" else ["--link-sock", sock]), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)   # sock "-": o ponto de encontro padrão do jogo (nds5), como no launcher
    for _ in range(100):
        if os.path.exists(f"{pasta}/out.txt"): break
        time.sleep(0.2)
    def run(n): solo.wait(pasta, solo.send(pasta, f"run {n}"))
    def key(k, h=4): solo.wait(pasta, solo.send(pasta, f"key {k} {h}"))
    def foto():
        n = solo.shot(pasta)
        return Image.open(f"{pasta}/shots/{int(n):04d}.png").convert("RGB"), n
    def teal(im):  # a tela do Download Play: fundo verde-água nas duas telas
        r, g, b = im.getpixel((10, 10)); r2, g2, b2 = im.getpixel((10, 200))
        return r < 60 and g > 150 and b > 120 and r2 < 60 and g2 > 150 and b2 > 120
    run(1500); key("start"); run(150)
    key("a"); run(200); key("a"); run(200); run(600)
    key("a"); run(300)                                          # a pergunta do C-Gear (SIM); mais um A para o que vier
    for i in range(60):
        im, n = foto()
        if teal(im): print("tela do Download Play (captura %s)" % n, flush=True); break
        if i in (4, 6, 8): key("up", 6); run(60)                 # um save gravado depois de uma transferência fica de costas para o cientista
        key("a"); run(150)
    else:
        print("não chegou à tela do Download Play (última captura %s)" % n, flush=True); return 1
    # a sessão fica aberta: este processo só espera o `stop` (ou a morte do servidor)
    print("pronto", flush=True)
    srv.wait()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
