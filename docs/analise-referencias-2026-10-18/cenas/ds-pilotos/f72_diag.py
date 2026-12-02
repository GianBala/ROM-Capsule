"""F7.2, diagnóstico da reconexão: sem a Union Room (só os títulos dos jogos, o link é do motor), repete "conecta, mata um, sobe um novo" e mostra, a cada passo de 100 quadros, o estado do link
dos dois lados, o tempo real e as linhas novas que cada processo escreveu em stderr ("link: ..."). Uso: f72_diag.py [JOGO_A JOGO_B [CICLOS [QUEM]]]   QUEM = b (padrão) ou a (quem morre)."""
import sys, os, time, hashlib
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
S = dspaths.WORK
from lv import Live
import f72_queda as F


def novas(arq, pos):
    try:
        t = open(arq, errors="replace").read()
    except FileNotFoundError:
        return pos, []
    return len(t), [l for l in t[pos:].splitlines() if l.strip()]


def main():
    ga = sys.argv[1] if len(sys.argv) > 1 else "Diamond"; gb = sys.argv[2] if len(sys.argv) > 2 else "Pearl"
    ciclos = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    quem = sys.argv[4] if len(sys.argv) > 4 else "b"
    pasta = f"{S}/live/f72d_{int(time.time())}"
    os.makedirs(pasta, exist_ok=True); open(f"{pasta}/id.txt", "w").write("0")
    sock = (os.environ.get("TEMP", "/tmp") + "/dsl_f72d_" + hashlib.md5(os.path.abspath(pasta).encode()).hexdigest()[:10] + ".sock").replace("\\", "/")
    if os.path.exists(sock): os.remove(sock)
    P = {"a": F.sobe(pasta, "a", ga, 1, sock), "b": F.sobe(pasta, "b", gb, 2, sock)}
    L = Live(pasta); pos = {"a": 0, "b": 0}
    t0 = time.time()
    def passo(lados, n=100):
        F.roda(L, lados, n)
        st = {l: F.link_de(L, l) for l in lados}
        for l in lados:
            pos[l], ls = novas(f"{pasta}/{l}.err", pos[l])
            for x in ls: print(f"     [{time.time()-t0:6.1f}s] {l}.err: {x}", flush=True)
        return st
    try:
        for ciclo in range(ciclos):
            print(f"== ciclo {ciclo} (morre o {quem.upper()})", flush=True)
            for k in range(60):
                st = passo(["a", "b"])
                if st["a"] == 2 and st["b"] == 2: print(f"   conectados no passo {k} ({time.time()-t0:.1f}s)", flush=True); break
            else: print("   NÃO CONECTOU", flush=True); break
            F.roda(L, ["a", "b"], 600)
            F.mata(P[quem]); print(f"   [{time.time()-t0:6.1f}s] matei o {quem.upper()}", flush=True)
            vivo = "b" if quem == "a" else "a"
            F.roda(L, [vivo], 1500); print("   sobrevivente: link =", F.link_de(L, vivo), flush=True)
            g = ga if quem == "a" else gb
            P[quem] = F.sobe(pasta, quem, g, 1 if quem == "a" else 2, sock); pos[quem] = 0
            print(f"   [{time.time()-t0:6.1f}s] subiu o {quem.upper()} novo", flush=True)
            t1 = time.time(); k = 0; ant = None
            while time.time() - t1 < 30:
                st = passo(["a", "b"]); k += 1
                if st != ant: print(f"   passo {k}: links {st} ({time.time()-t0:.1f}s)", flush=True); ant = st
                if st["a"] == 2 and st["b"] == 2: print(f"   RECONECTOU no passo {k} ({time.time()-t1:.1f}s depois de subir)", flush=True); break
            else: print(f"   NÃO RECONECTOU em 30 s ({k} passos)", flush=True)
    finally:
        for p in P.values(): F.mata(p)


if __name__ == "__main__":
    main()
