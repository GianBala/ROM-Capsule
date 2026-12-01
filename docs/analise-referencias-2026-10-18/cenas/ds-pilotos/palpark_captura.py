"""Pal Park, F5.6 do plano da conexão do DS: o minijogo (Catching Show) do Platinum, depois da migração, até gravar o jogo.
Ferramenta de TESTE, código nosso. Usa o solo.py (um jogo só, modo remoto) e cópias dos saves.

Uso: palpark_captura.py PASTA_DA_SESSAO EXE_DO_DS ROM_DO_DS SAVE_DO_DS ROM_DO_GBA SAVE_DO_GBA [--passos N]
  O save do DS é o de DEPOIS da migração (palpark_migra.py) e tem de estar diante do atendente do Pal Park (a vez do jogador no balcão).
  Do menu inicial: Continue, o atendente (ENTER), as seis Park Balls, o campo; depois anda em ziguezague na grama até o jogo mostrar o botão BALL
  (tela de toque com o retângulo vermelho grande), joga a bola e espera o resultado, até o atendente voltar (o show acabou); passa a contagem de pontos,
  manda os Pokémon para as caixas (YES), abre o menu (X), SAVE e confirma. Imprime uma linha por etapa; a captura de cada uma fica em PASTA/shots/NNNN.png.
  Depois confira com `../save45.py compare ANTES DEPOIS` (os 6 saem do bloco do Pal Park e entram nas caixas) e `../party3.py --integro SAVE_GBA`."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo
from PIL import Image, ImageChops, ImageStat


def main(a):
    pasta, exe, rom, sav, grom, gsav = a[:6]
    passos = int(a[a.index("--passos") + 1]) if "--passos" in a else 700
    srv = subprocess.Popen([sys.executable, f"{D}/solo.py", "serve", pasta, exe, rom, sav, "--slot2", grom, "--slot2-save", gsav], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(100):
        if os.path.exists(f"{pasta}/out.txt"): break
        time.sleep(0.2)
    def run(n): solo.wait(pasta, solo.send(pasta, f"run {n}"))
    def key(k, h=4): solo.wait(pasta, solo.send(pasta, f"key {k} {h}"))
    def tap(x, y, h=8): solo.wait(pasta, solo.send(pasta, f"tap {x} {y} {h}"))
    def foto():
        n = solo.shot(pasta)
        return Image.open(f"{pasta}/shots/{int(n):04d}.png").convert("RGB"), n
    def botao_bola(im):
        """a tela de toque do encontro tem o retângulo vermelho grande (BALL): um pixel dele fora do texto, (80, 255) da imagem de 256x384"""
        r, g, b = im.getpixel((80, 255)); return r > 170 and g < 90 and b < 90
    def texto_caixa(im):  # a caixa de diálogo da tela de cima: a moldura marrom à esquerda (6, 170) e o filete escuro embaixo (128, 188); o texto não muda esses dois pontos
        def perto(p, c): return all(abs(a - b) < 8 for a, b in zip(im.getpixel(p), c))
        return perto((6, 170), (146, 113, 89)) and perto((128, 188), (40, 48, 40))
    def poketch(im):  # a tela de toque do campo e do balcão é o Pokétch (LCD verde); a do encontro é clara
        r, g, b = im.getpixel((100, 340)); return g > r + 25 and g > b + 25 and g < 200
    def grama(p):  # os tufos de grama alta são verde-escuros sobre o chão azul-esverdeado
        r, g, b = p; return r < 60 and 60 < g < 130 and b < 75
    def conta(im, x0, y0, x1, y1):
        return sum(1 for y in range(y0, y1) for x in range(x0, x1) if grama(im.getpixel((x, y))))
    def casa(im, dx, dy):  # tufos na casa vizinha (dx, dy): o jogador fica em (127, 88) e cada casa tem 16 pontos
        cx, cy = 127 + 16 * dx, 88 + 16 * dy
        return conta(im, cx - 7, cy - 7, cx + 7, cy + 7)
    def dif(A, B): return sum(ImageStat.Stat(ImageChops.difference(A, B)).mean)
    def andou(im, im2, d):
        """o jogador andou uma casa? A câmera o segue, mas a cena do Platinum é 3D e a casa não mede o mesmo em todo lugar (uns 10 pontos na vertical, uns 16 na horizontal): compara a imagem nova
        com a anterior deslocada de 6 a 20 pontos no sentido contrário ao do passo e vê se alguma alinha bem melhor que sem deslocar (a água e o jogador mexem sozinhos)."""
        sinal = -1 if d in ("left", "up") else 1
        eixo = 0 if d in ("left", "right") else 1
        W, H, m = 256, 150, 24
        base = dif(im2.crop((m, m, W - m, H - m)), im.crop((m, m, W - m, H - m)))
        melhor = base
        for s in range(6, 21, 2):
            o = sinal * s
            box = (m + o, m, W - m + o, H - m) if eixo == 0 else (m, m + o, W - m, H - m + o)
            melhor = min(melhor, dif(im2.crop((m, m, W - m, H - m)), im.crop(box)))
        return base > 1.0 and melhor < 0.85 * base
    ultimo = [None]
    bloq = {}                                                    # direção -> passos que ainda faltam para tentar de novo (o último passo nessa direção não mexeu o jogador: parede, degrau ou gente)
    def rumo(im):
        d = rumo0(im)
        if bloq.get(d, 0) > 0:                                   # essa direção travou há pouco: a primeira das outras que não travou
            for k in ("right", "up", "left"):
                if bloq.get(k, 0) == 0 and k != d: return k
        return d
    def rumo0(im):
        """para onde dar o próximo passo: dentro da grama, vai e volta entre casas de grama (nunca "para baixo": os degraus são de um sentido só); fora dela, rumo à faixa mais cheia de grama"""
        viz = {"left": casa(im, -1, 0), "right": casa(im, 1, 0), "up": casa(im, 0, -1)}
        aqui = casa(im, 0, 0)
        oposto = {"left": "right", "right": "left", "up": "up", "down": "up", None: None}
        if aqui >= 20:                                          # na grama: vaivém de duas casas (deslocamento líquido zero: o jogador não sai do campo); cada passo numa casa de grama sorteia um encontro
            d = "left" if ultimo[0] == "right" else "right"
            if bloq.get(d, 0) > 0: d = "left" if d == "right" else "right"
            if bloq.get(d, 0) > 0: return "up" if viz["up"] >= 20 else d
            return d
        if aqui < 20:                                           # fora da grama com ela do lado: entra (o lado antes de baixo)
            if conta(im, 105, 96, 150, 130) >= 40: return "down"   # a borda de cima do campo: a grama fica logo abaixo (as casas têm só uns 10 pontos de altura na vertical)
            for k in ("right", "left", "up"):
                if viz[k] >= 60: return k
            if casa(im, 0, 1) >= 60: return "down"
        faixas = {"up": conta(im, 95, 0, 160, 75), "left": conta(im, 0, 60, 110, 115), "right": conta(im, 145, 60, 256, 115)}
        melhor = max(faixas, key=lambda k: faixas[k])
        return melhor if faixas[melhor] > 0 else "up"
    def etapa(nome): print("etapa:", nome, "-> captura", foto()[1], flush=True)
    run(1000); key("start"); run(130); key("start"); run(200)
    key("a"); run(200); key("a"); run(200); key("a"); run(300); etapa("o atendente: Catching Show?")
    for _ in range(3): key("a"); run(150)
    for _ in range(4): key("a"); run(160)
    run(500); etapa("no campo")
    # Cada passo é uma olhada na tela (o `rumo` acima), então um encontro que puxa no meio do caminho é tratado na hora e a posição fica onde está.
    encontros = passo = 0
    for i in range(passos):
        im, n = foto()
        if botao_bola(im):
            encontros += 1
            tap(128, 83); run(300)
            for _ in range(8):  # avança o texto (A) até o botão voltar ou o encontro acabar
                im2, n2 = foto()
                if botao_bola(im2): break
                key("a"); run(150)
            print(f"encontro {encontros}: bola jogada (captura {n})", flush=True)
            continue
        if encontros and texto_caixa(im) and poketch(im): print("o show acabou (o atendente voltou)"); break
        if texto_caixa(im): key("a"); run(60); continue
        for k in list(bloq): bloq[k] = max(0, bloq[k] - 1)
        d = rumo(im); ultimo[0] = d
        key(d, 16); run(12); passo += 1
        im2 = foto()[0]
        if not andou(im, im2, d): bloq[d] = 8                      # o cenário não rolou uma casa na direção do passo: parede, degrau ou gente no caminho
    etapa("fim do show")
    for _ in range(60):                                           # contagem de pontos, prêmio, "enviar às caixas?" (YES é o padrão): A até a caixa de diálogo sumir DE VEZ (ela some um instante nas transições
        key("a"); run(170)                                        # de tela, então só vale depois de 5 olhadas seguidas sem ela); um A a mais puxaria outra conversa com o atendente
        livre = 0
        for _ in range(5):
            if texto_caixa(foto()[0]): break
            livre += 1; run(120)
        if livre == 5: break
    etapa("depois da contagem e das caixas")
    key("x"); run(120)
    for _ in range(4): key("down"); run(20)
    key("a"); run(150); etapa("pergunta: salvar?")
    key("a"); run(300); etapa("pergunta: sobrescrever?")
    key("a"); run(3000); etapa("salvo (o jogo grava o save em etapas, \"Saving a lot of data...\": só vale depois de uns 3.000 quadros)")
    key("a"); run(200)
    solo.wait(pasta, solo.send(pasta, "save"))
    solo.cmd(pasta, ["quit"]); srv.wait(timeout=30)


if __name__ == "__main__":
    main(sys.argv[1:])
