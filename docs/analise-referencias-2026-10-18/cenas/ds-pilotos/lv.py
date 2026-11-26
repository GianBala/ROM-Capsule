# lv.py: biblioteca para dirigir uma sessão "live.py serve" (par de jogos do DS em modo remoto) em Python.
import os, time, glob
from PIL import Image
NAV = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/")
def _dist(x, y): return sum(abs(p - q) for p, q in zip(x.getdata(), y.getdata()))
T_TALK = Image.open(NAV + "/tmpl_talk.png").convert("L"); T_CHECK = Image.open(NAV + "/tmpl_check.png").convert("L")

class Live:
    def __init__(self, pasta):
        self.p = pasta.replace("\\", "/"); self.n = 0
    def _id(self):
        f = f"{self.p}/id.txt"; n = int(open(f).read()) + 1; open(f, "w").write(str(n)); return n
    def _send(self, t, line):
        i = self._id()
        with open(f"{self.p}/r{t}/cmd.txt", "ab") as f: f.write(f"{i} {line}\n".encode())
        return i
    def _wait(self, t, i, tmo=600):
        t0 = time.time()
        while time.time() - t0 < tmo:
            try:
                for l in open(f"{self.p}/r{t}/out.txt", errors="replace").read().splitlines():
                    if l.startswith(f"{i} "): return l
            except FileNotFoundError: pass
            time.sleep(0.01)
        raise RuntimeError("tempo esgotado")
    def _both(self, line):
        ia, ib = self._send("a", line), self._send("b", line); return self._wait("a", ia), self._wait("b", ib)
    def run(self, n): return self._both(f"run {n}")
    def key(self, who, btn, hold=4):
        for t in (["a", "b"] if who == "ab" else [who]): self._wait(t, self._send(t, f"key {btn} {hold}"))
    def tap(self, who, x, y, hold=8):
        for t in (["a", "b"] if who == "ab" else [who]): self._wait(t, self._send(t, f"tap {x} {y} {hold}"))
    def save(self): return self._both("save")
    def info(self): return self._both("info")
    def regs(self): return self._both("regs")
    def dump(self, who, cpu, addr, size, path):
        t = "a" if who.startswith("a") else "b"
        return self._wait(t, self._send(t, f"dump {cpu} {addr:#x} {size:#x} {path}"))
    def quit(self): self._both("quit"); open(f"{self.p}/stop", "w").write("1")
    def shot(self):
        self.n = len(glob.glob(f"{self.p}/shots/a_*.png")) + 1
        ra = self.p + "/shots"
        ia = self._send("a", f"shot {ra}/a_{self.n:04d}.ppm"); ib = self._send("b", f"shot {ra}/b_{self.n:04d}.ppm")
        self._wait("a", ia); self._wait("b", ib)
        ims = []
        for t in "ab":
            im = Image.open(f"{self.p}/shots/{t}_{self.n:04d}.ppm").convert("RGB"); im.save(f"{self.p}/shots/{t}_{self.n:04d}.png"); ims.append(im)
        W = Image.new("RGB", (520, 384), (255, 0, 255)); W.paste(ims[0], (0, 0)); W.paste(ims[1], (264, 0)); W.save(f"{self.p}/view.png")
        return ims
    @staticmethod
    def label(im):
        c = im.crop((170, 360, 256, 382)).convert("L"); dt, dc = _dist(c, T_TALK), _dist(c, T_CHECK)
        return "TALK" if dt < 4000 and dt < dc else "CHECK" if dc < 4000 else None
    def espera_mundo(self, max_quadros=6000):
        """roda de 100 em 100 quadros até as duas telas mostrarem o rótulo TALK/CHECK (o mundo carregou e o jogador pode andar)"""
        for _ in range(max_quadros // 100):
            self.run(100); a, b = self.shot()
            if self.label(a) and self.label(b): return True
        return False
    def anda(self, who, direcao, n=1, hold=20, folga=20):
        for _ in range(n): self.key(who, direcao, hold); self.run(hold + folga)
    def compara(self, a, b):
        from PIL import ImageChops, ImageStat
        return sum(ImageStat.Stat(ImageChops.difference(a.convert("RGB"), b.convert("RGB"))).mean)

def fechar(L, who="a", max_vezes=40):
    """aperta B até o rótulo TALK/CHECK voltar (ou seja, sem diálogo aberto)"""
    for _ in range(max_vezes):
        a, b = L.shot()
        if Live.label(a if who == "a" else b): return True
        L.key(who, "b", 4); L.run(40)
    return False

def deslocamento(im0, im1, y0=100, y1=116):
    """quanto o cenário andou na horizontal entre duas capturas da tela de cima (px; o jogador é centralizado, então o cenário anda ao contrário dele)"""
    import numpy as np
    a = np.asarray(im0.convert("L").crop((0, y0, 256, y1)), dtype=float); b = np.asarray(im1.convert("L").crop((0, y0, 256, y1)), dtype=float)
    melhor = (1e18, 0)
    for dx in range(-64, 65):
        if dx >= 0: x = a[:, dx:] - b[:, :256 - dx]
        else: x = a[:, :256 + dx] - b[:, -dx:]
        e = (np.abs(x)).mean()
        if e < melhor[0]: melhor = (e, dx)
    return melhor[1]

def entrar_mundo(L):
    """título -> continuar -> mundo carregado (jogos de geração 4 posicionados diante do balcão do Centro Pokémon)"""
    L.run(700); L.key("ab", "start", 4); L.run(150)
    for _ in range(3): L.key("ab", "a", 4); L.run(150)
    return L.espera_mundo()

def ir_balcao(L, who, destino):
    """destino: 'coliseu' (casa 5 a partir da parede esquerda) ou 'union' (casa 2); parte da posição inicial e para diante do atendente, virado para cima"""
    n = 5 if destino == "coliseu" else 2
    L.anda(who, "left", 12, 16, 12); L.anda(who, "right", n, 16, 14)
    L.key(who, "up", 12); L.run(40)

def coliseu_ate_arena(L):
    """HG(A)/SS(B) diante do balcão -> as duas máquinas dentro da arena do Coliseu (A entra no grupo de B, que é o líder)"""
    ir_balcao(L, "ab", "coliseu")
    L.key("ab", "a", 4); L.run(120)
    for _ in range(4): L.key("ab", "a", 4); L.run(110)       # textos do atendente até a escolha das regras
    L.key("ab", "a", 4); L.run(120)                            # sem restrições
    for _ in range(11): L.key("ab", "a", 4); L.run(250)        # salvar, avisos, sem fio...
    # nesta altura A pergunta "Battle with how many players?" etc.; replicado da exploração: A segue sozinho

def passo(L, who, direcao, n=1):
    """n passos de uma casa com tempo folgado (hold 16, 60 quadros por passo)"""
    for _ in range(n): L.key(who, direcao, 16); L.run(60)
