"""F4 do plano de até 4 janelas: sobe N jogos do DS (2 a 4) em modo remoto, ligados pelo grupo (dsgroup.c), e os dirige em passo de bloqueio. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso como biblioteca:  G = Grupo(PASTA, ["HeartGold", "SoulSilver", "Diamond", "Pearl"]); G.run(600); G.shot_all(); G.info(); G.quit()
O perfil de cada janela: 1 na primeira vez que o jogo aparece, 2, 3 e 4 nas seguintes (o mesmo jogo duas vezes usa o `<save>-perfilN.sav`, que é uma cópia do save de verdade do jogo).
Todas as janelas andam juntas (lockstep): `run N` vale para todas; `key`/`tap` valem para uma. `drive(G, geradores)` dirige um gerador por janela (como o g4.drive, para N lados).
Variáveis: CLOCK (padrão 2026-12-02T12:00), DS_EXE_DIR / EXE_DIR (executáveis <bin>.exe de outra pasta), SHOW=1 (abre as janelas), GRUPO_AR=1 (POKE_AIR_LOG e POKE_IR_LOG, só nos executáveis -DPOKE_TRACE e -DPOKE_IRLOG)."""
import os, sys, time, subprocess, shutil, glob, hashlib
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
from PIL import Image

BIN = {"HeartGold": "pokeheartgold", "SoulSilver": "pokesoulsilver", "Diamond": "pokediamond", "Pearl": "pokepearl", "Platinum": "pokeplatinum", "Black": "pokeblack", "White": "pokewhite",
       "Black2": "pokeblack2", "White2": "pokewhite2"}


def exe_de(g):
    pasta = os.environ.get("EXE_DIR")
    return f"{pasta}/{BIN[g]}.exe" if pasta else f"{dspaths.REPO}/games/Pokemon-{g}/build/{BIN[g]}.exe"


class Grupo:
    def __init__(self, pasta, jogos, perfis=None, sav_de=None, peers=None):
        self.p = os.path.abspath(pasta).replace("\\", "/")
        self.jogos = list(jogos)
        self.n = len(self.jogos)
        self.nshot = 0
        vistos = {}
        self.perfis = list(perfis) if perfis else []
        if not self.perfis:
            for g in self.jogos:
                vistos[g] = vistos.get(g, 0) + 1
                self.perfis.append(vistos[g])
        os.makedirs(self.p, exist_ok=True)
        shutil.rmtree(f"{self.p}/shots", ignore_errors=True); os.makedirs(f"{self.p}/shots")
        open(f"{self.p}/id.txt", "w").write("0")
        if os.path.exists(f"{self.p}/stop"): os.remove(f"{self.p}/stop")
        self.sock = (os.environ.get("TEMP", "/tmp") + "/dsg_" + hashlib.md5(self.p.encode()).hexdigest()[:10]).replace("\\", "/")
        for f in glob.glob(self.sock + "-*"):
            try: os.remove(f)
            except OSError: pass
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1")
        if os.environ.get("SHOW"): env.pop("SDL_VIDEODRIVER", None)
        else: env["SDL_VIDEODRIVER"] = "dummy"
        env["PATH"] = dspaths.SDL2_BIN + os.pathsep + env["PATH"]
        self.env = env; self.mortos = set()
        self.procs = []
        for i, (g, perfil) in enumerate(zip(self.jogos, self.perfis)):
            d = f"{self.p}/r{i}"; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
            origem = (sav_de or {}).get(i) or dspaths.orig_sav(g)
            base = f"{self.p}/j{i}.sav"
            destino = base if perfil == 1 else f"{self.p}/j{i}-perfil{perfil}.sav"
            shutil.copy(origem, destino)
            a = [exe_de(g), dspaths.rom(g), "--headless", "--remote", d, "--perfil", str(perfil), "--save", base, "--clock", os.environ.get("CLOCK", "2026-12-02T12:00"),
                 "--link", "--link-sock", self.sock, "--link-peers", str(peers if peers is not None else self.n - 1)] + (["--show"] if os.environ.get("SHOW") else [])
            e2 = dict(env, POKE_AIR_LOG=f"{self.p}/air_{i}.log", POKE_IR_LOG=f"{self.p}/ir_{i}.log") if os.environ.get("GRUPO_AR") else env
            a, e2 = dspaths.lan(a, e2, self.sock, i)
            for kv in filter(None, os.environ.get(f"GRUPO_ENV_{i}", "").split("|")):   # GRUPO_ENV_<i>="CHAVE=valor|CHAVE=valor": variáveis só da janela i (por exemplo POKE_WATCHR de uma janela, em build -DPOKE_TRACE)
                k, _, v = kv.partition("="); e2 = dict(e2, **{k: v})
            if os.environ.get("REMOTO_N"):                          # REMOTO_N="2,3" (com LAN=1): essas janelas rodam em outro computador (ponte.py), e todas se acham pela rede de verdade
                e2 = {k: v for k, v in e2.items() if k != "POKE_AIR_PORTS"}
                if str(i) in os.environ["REMOTO_N"].split(","):
                    a = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ponte.py"), self.p, g, destino, self.sock, f"r{i}", str(perfil), str(self.n - 1), f"j{i}.err"]; e2 = dict(os.environ, MSYS2_ARG_CONV_EXCL="*")
            self.procs.append(subprocess.Popen(a, env=e2, stderr=open(f"{self.p}/j{i}.err", "w"), stdout=subprocess.DEVNULL))

    @classmethod
    def anexar(cls, pasta, jogos, perfis=None):
        """liga a uma sessão que outro processo subiu (grupo_sessao.py serve): só fala com as pastas r<i>, não sobe nem encerra nada"""
        self = cls.__new__(cls)
        self.p = os.path.abspath(pasta).replace("\\", "/")
        self.jogos = list(jogos); self.n = len(self.jogos); self.perfis = list(perfis) if perfis else [1] * self.n
        self.procs = [None] * self.n; self.mortos = set(); self.env = None
        feitos = [int(os.path.basename(f)[3:7]) for f in glob.glob(f"{self.p}/shots/j0_*.png")]
        self.nshot = max(feitos) if feitos else 0
        return self

    # ---- comandos
    def _id(self):
        f = f"{self.p}/id.txt"; n = int(open(f).read()) + 1; open(f, "w").write(str(n)); return n

    def _send(self, i, line):
        k = self._id()
        with open(f"{self.p}/r{i}/cmd.txt", "ab") as f: f.write(f"{k} {line}\n".encode())
        return k

    def _wait(self, i, k, tmo=600):
        t0 = time.time()
        while time.time() - t0 < tmo:
            try:
                for l in open(f"{self.p}/r{i}/out.txt", errors="replace").read().splitlines():
                    if l.startswith(f"{k} "): return l
            except FileNotFoundError: pass
            if self.procs[i] is not None and self.procs[i].poll() is not None: raise RuntimeError(f"a janela {i} ({self.jogos[i]}) morreu (saída {self.procs[i].returncode}): veja {self.p}/j{i}.err")
            time.sleep(0.01)
        raise RuntimeError(f"tempo esgotado esperando a janela {i}")

    def vivos(self): return [i for i in range(self.n) if i not in self.mortos]

    def todas(self, line):
        ids = [(i, self._send(i, line)) for i in self.vivos()]
        return [self._wait(i, k) for i, k in ids]

    def matar(self, i):
        """derruba a janela i de uma vez (como fechar o processo no meio da sessão); as outras seguem"""
        self.mortos.add(i)
        p = self.procs[i]
        if p is not None:
            p.kill()
            try: p.wait(timeout=30)
            except Exception: pass

    def adicionar(self, jogo, perfil=1, origem=None, peers=1):
        """abre mais uma janela com a sessão em andamento (ela espera achar `peers` outra(s) antes do primeiro quadro e entra no grupo); devolve o índice dela"""
        i = self.n
        d = f"{self.p}/r{i}"; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
        base = f"{self.p}/j{i}.sav"
        destino = base if perfil == 1 else f"{self.p}/j{i}-perfil{perfil}.sav"
        shutil.copy(origem or dspaths.orig_sav(jogo), destino)
        a = [exe_de(jogo), dspaths.rom(jogo), "--headless", "--remote", d, "--perfil", str(perfil), "--save", base, "--clock", os.environ.get("CLOCK", "2026-12-02T12:00"),
             "--link", "--link-sock", self.sock, "--link-peers", str(peers)]
        self.jogos.append(jogo); self.perfis.append(perfil); self.n += 1
        a, e2 = dspaths.lan(a, self.env, self.sock, i)
        self.procs.append(subprocess.Popen(a, env=e2, stderr=open(f"{self.p}/j{i}.err", "w"), stdout=subprocess.DEVNULL))
        return i

    def run(self, n):
        r = self.todas(f"run {n}")
        if os.environ.get("GRUPO_FILME") and n >= 100:              # GRUPO_FILME=1: uma captura das N telas depois de cada espera, com o que foi apertado antes (PASTA/filme.txt)
            self.shot_all(); open(f"{self.p}/filme.txt", "a").write(f"{self.nshot} {getattr(self, 'ult', '')} run {n}\n"); self.ult = ""
        return r
    def key(self, i, btn, hold=4): self.ult = getattr(self, "ult", "") + f" {i}:{btn}"; self._wait(i, self._send(i, f"key {btn} {hold}"))
    def tap(self, i, x, y, hold=8): self._wait(i, self._send(i, f"tap {x} {y} {hold}"))
    def drag(self, i, x0, y0, x1, y1, q=8, parada=0): self._wait(i, self._send(i, f"drag {x0} {y0} {x1} {y1} {q} {parada}"))   # a caneta anda em linha reta de (x0, y0) a (x1, y1) em q quadros
    def save(self): return self.todas("save")
    def info(self): return self.todas("info")

    def peers(self):
        """quantas janelas cada uma tem no grupo, e as contas da fila de recepção do chip: [(peers, rxq_max, rxq_perdidos)]"""
        saida = []
        for l in self.info():
            if " volta=" in l and "volta=0.00" not in l: print("    o pai do ciclo:", l[l.index("volta="):], flush=True)      # pela rede local: em quantos ciclos a resposta de um convidado volta
            def campo(nome):
                for tok in l.split():
                    if tok.startswith(nome + "="): return int(tok.split("=")[1])
                return -1
            saida.append((campo("peers"), campo("rxmax"), campo("rxlost")))
        return saida

    def shot_all(self, nome=None):
        self.nshot += 1
        pasta = f"{self.p}/shots"
        ids = [(i, self._send(i, f"shot {pasta}/j{i}_{self.nshot:04d}.ppm")) for i in self.vivos()]
        for i, k in ids: self._wait(i, k)
        ims = []
        for i in range(self.n):
            if i in self.mortos: ims.append(Image.new("RGB", (256, 384), (0, 0, 0))); continue
            im = Image.open(f"{pasta}/j{i}_{self.nshot:04d}.ppm").convert("RGB")
            im.save(f"{pasta}/j{i}_{self.nshot:04d}.png"); os.remove(f"{pasta}/j{i}_{self.nshot:04d}.ppm"); ims.append(im)
        W = Image.new("RGB", (264 * self.n, 384), (255, 0, 255))
        for i, im in enumerate(ims): W.paste(im, (264 * i, 0))
        W.save(f"{self.p}/view.png")
        if nome: W.save(f"{self.p}/{nome}.png")
        return ims

    def quit(self):
        try: self.todas("quit")
        except Exception: pass
        open(f"{self.p}/stop", "w").write("1")
        for i, p in enumerate(self.procs):
            if p is None: continue
            try: p.wait(timeout=30)
            except Exception: p.kill()


class Lado:
    def __init__(s, i, gen): s.i, s.gen, s.wake, s.done, s.send, s.ret = i, gen, 0, False, None, None


class Papeis:
    """o Grupo visto pelo papel de cada um, qualquer que seja a janela: papel[p] = a janela que faz o papel p. Pela rede local os avatares mudam de lugar, e quem responde a um contato não é sempre a mesma"""
    def __init__(self, G, papel): self.real, self.papel, self.n = G, papel, G.n
    def __getattr__(self, nome): return getattr(self.real, nome)
    def key(self, i, *a): self.real.key(self.papel[i], *a)
    def tap(self, i, *a): self.real.tap(self.papel[i], *a)
    def drag(self, i, *a): self.real.drag(self.papel[i], *a)
    def peers(self): ps = self.real.peers(); return [ps[i] for i in self.papel]
    def shot_all(self, nome=None): ims = self.real.shot_all(nome); return [ims[i] for i in self.papel]


def quem_respondeu(G, eu, dialogo, padrao):
    """depois de um contato da janela eu: a janela que mostra a caixa de diálogo. Entre janelas é sempre a do roteiro (padrao)"""
    if not (os.environ.get("LAN") or os.environ.get("PROCURA")): return padrao   # PROCURA=1: descobre também entre janelas
    for _ in range(8):
        G.run(60)
        fala = [k for k, im in enumerate(G.shot_all()) if k != eu and dialogo(im)]
        if fala: return fala[0]
    return padrao


def par_primeiro(G, eu, dialogo, jogos):
    """(grupo, jogos) com quem respondeu a um contato da janela eu no papel 0"""
    q = quem_respondeu(G, eu, dialogo, 0)
    if q == 0: return G, jogos
    papel = [q, eu] + [k for k in range(G.n) if k not in (q, eu)]
    print(f"quem respondeu foi a janela {q} ({jogos[q]})", flush=True)
    return Papeis(G, papel), [jogos[k] for k in papel]


def drive(G, gens, limite=80000):
    """gens: um gerador por janela. O gerador cede ('key', botão, hold), ('tap', x, y, hold), ('drag', x0, y0, x1, y1, quadros[, parada]), ('wait', n), ('shot',) -> imagem da própria janela, ('t',) -> quadro atual. Devolve (quadros, [retorno de cada gerador])."""
    lados = [Lado(i, g) for i, g in enumerate(gens)]
    t = 0
    imgs = None
    while not all(s.done for s in lados) and t < limite:
        for s in lados:
            while not s.done and s.wake <= t:
                try:
                    req = s.gen.send(s.send) if s.send is not None else next(s.gen)
                except StopIteration as e:
                    s.done = True; s.ret = e.value; break
                s.send = None
                if req[0] == "key": G.key(s.i, req[1], req[2])
                elif req[0] == "tap": G.tap(s.i, req[1], req[2], req[3])
                elif req[0] == "drag": G.drag(s.i, *req[1:])
                elif req[0] == "wait": s.wake = t + req[1]
                elif req[0] == "shot":
                    imgs = G.shot_all(); s.send = imgs[s.i]
                elif req[0] == "t": s.send = t
        pend = [s.wake for s in lados if not s.done and s.wake > t]
        if not pend: continue
        n = min(pend) - t
        G.run(n); t += n
    return t, [s.ret for s in lados]
