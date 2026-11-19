#!/usr/bin/env python3
"""validar.py CONFIG.json [--quadros N] [--passo N] [--ini N] [--sementes 1,2] [--jogos Nome,Nome] [--auditoria] [--exigir] [--saida PASTA]

Orquestra as estratégias E1, E3 e E4 de docs/validacao-de-jogo/README.md num comando, para cada jogo da configuração e cada semente de passeio aleatório:
  1. roda o NOSSO motor (compilado com build_instr.sh) com uma CÓPIA do save e o passeio de roteiro_aleatorio.py, capturando o estado de vídeo a cada --passo quadros (E3);
  2. põe cada estado na referência (replay_ds_mel, replay_gba_mgba ou replay_gb_mgba) e compara a imagem;
  3. extrai os recursos de hardware de cada quadro (features.py) e soma a cobertura (E4);
  4. com --auditoria, roda também a referência com o mesmo roteiro e compara os registradores lidos (E1, audit_compare.py).
Escreve SAIDA/relatorio.md (uma linha por jogo e semente, a cobertura e os quadros que diferem) e deixa os estados e as imagens de diferença em SAIDA/<jogo>_<semente>/.
Com --exigir o comando sai com 1 se algum quadro comparado diferir da referência em mais de 0,1% dos pixels (para a integração contínua: common/scripts/ci.sh, etapa validacao).
Os saves da configuração são SEMPRE copiados; o original nunca é aberto pelo motor.

CONFIG.json (veja corpus.exemplo.json): caminhos dos executáveis (nosso e de replay por sistema, o executor da referência), das ROMs ociosas e a lista de jogos."""
import datetime, glob, json, os, re, shutil, subprocess, sys

AQUI = os.path.dirname(os.path.abspath(__file__))


def run(cmd, env, cwd=None, timeout=3600):
    p = subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    return p.returncode, p.stdout.decode("utf-8", "replace")


def feats(path):
    sys.path.insert(0, AQUI)
    import features
    b = open(path, "rb").read(8)
    if b.startswith(b"PKCAP3"): return features.feat_ds(path) | features.feat_polys(path)
    if b.startswith(b"PKGBA1"): return features.feat_gba(path)
    if b.startswith(b"PKGB1"): return features.feat_gb(path)
    return set()


def main():
    a = sys.argv[1:]
    if not a or a[0].startswith("-"): sys.exit(__doc__)
    cfg = json.load(open(a[0], encoding="utf-8"))
    quadros, passo, ini, sementes, so_jogos, auditoria, saida, exigir = 9000, 60, 1500, [1], None, False, cfg.get("saida", "build/validacao"), False
    i = 1
    while i < len(a):
        if a[i] == "--quadros": quadros = int(a[i + 1]); i += 2
        elif a[i] == "--passo": passo = int(a[i + 1]); i += 2
        elif a[i] == "--ini": ini = int(a[i + 1]); i += 2
        elif a[i] == "--sementes": sementes = [int(x) for x in a[i + 1].split(",")]; i += 2
        elif a[i] == "--jogos": so_jogos = a[i + 1].split(","); i += 2
        elif a[i] == "--auditoria": auditoria = True; i += 1
        elif a[i] == "--exigir": exigir = True; i += 1
        elif a[i] == "--saida": saida = a[i + 1]; i += 2
        else: sys.exit("argumento? " + a[i])
    env = dict(os.environ)
    env["SDL_VIDEODRIVER"] = "dummy"
    if cfg.get("path_extra"): env["PATH"] = os.pathsep.join(cfg["path_extra"]) + os.pathsep + env["PATH"]
    saida = os.path.abspath(saida).replace("\\", "/")
    os.makedirs(saida, exist_ok=True)
    linhas, cobertura, cob_por_sis = [], {}, {}
    achados = []
    for jogo in cfg["jogos"]:
        if so_jogos and jogo["nome"] not in so_jogos: continue
        sis = jogo["sistema"]
        for sem in sementes:
            tag = "%s_%d" % (jogo["nome"].replace(" ", ""), sem)
            d = "%s/%s" % (saida, tag)
            shutil.rmtree(d, ignore_errors=True); os.makedirs(d + "/dif")
            sav = None
            if jogo.get("save"):
                sav = d + "/run.sav"; shutil.copy(jogo["save"], sav)
            _, rot = run([sys.executable, AQUI + "/roteiro_aleatorio.py", str(sem), str(quadros), "--abre", str(jogo.get("abre", 1400)), "--sistema", "nds" if sis == "nds" else "gba"], env)
            rot = rot.split()
            lista = ",".join(str(f) for f in range(ini, quadros - 100, passo))
            relogio = jogo.get("relogio", "2026-03-02T12:00")
            cmd = [cfg["nosso"][sis], jogo["rom"], "--headless", "--frames", str(quadros), "--config", d + "/run.cfg", "--clock", relogio] + (["--save", sav] if sav else []) + rot
            e2 = dict(env); e2["POKE_STATECAP"] = "%s|%s" % (d, lista); e2["POKE_DMG_GRAY"] = "1"
            if jogo.get("timing_ds"): e2["POKE_DS_TIMING"] = "1"
            if sis == "nds": e2["POKE_CLOCK_EMU"] = "1"  # sem isso o RTC do DS anda com o relógio de parede e duas execuções do mesmo roteiro nunca coincidem
            if auditoria: e2["POKE_IOTRACE"] = "audit|%s/nosso.tsv" % d
            rc, out = run(cmd, e2, timeout=7200)
            estados = sorted(glob.glob(d + "/cap_*.state"), key=lambda p: int(re.search(r"cap_(\d+)", p).group(1)))
            rep = cfg["replay"][sis]
            idle = cfg["idle"][sis]
            rcmd = [rep, idle] + estados + ["--dump", d + "/dif"] + (["--idle-cgb", cfg["idle"]["gbc"]] if sis in ("gb", "gbc") else [])
            _, rout = run(rcmd, env, timeout=7200)
            comparados = len(re.findall(r"^quadro\s+\d+:.*%", rout, re.M)) - len(re.findall(r"pulado", rout))
            m = re.search(r"==\s+(\d+) quadros processados, (\d+) .*comparad\w+, (\d+) com mais de", rout) or re.search(r"==\s+(\d+) quadros processados, (\d+) telas comparadas, (\d+) com mais de", rout)
            proc, cmp_, dif = (int(m.group(1)), int(m.group(2)), int(m.group(3))) if m else (0, 0, 0)
            ruins = re.findall(r"^quadro\s+(\d+):(?!.*pulado).*?([\d.]+)%", rout, re.M)
            piores = sorted(((float(p), int(q)) for q, p in ruins if float(p) > 0.1), reverse=True)[:5]
            F = set()
            for p in estados: F |= feats(p)
            cobertura[tag] = F
            cob_por_sis.setdefault(sis, set()).update(F)
            achado_aud = ""
            if auditoria and jogo.get("referencia"):
                ref = cfg["referencia"][sis]
                s_ref = d + "/ref.sav"
                if jogo.get("save"): shutil.copy(jogo["save"], s_ref)
                eref = dict(env); eref["POKE_IOTRACE"] = "audit|%s/ref.tsv" % d
                ts = int(datetime.datetime.strptime(relogio, "%Y-%m-%dT%H:%M").replace(tzinfo=datetime.timezone.utc).timestamp())
                if sis == "nds": rcmd = [ref, jogo["rom"], "--clock", relogio, "--save", s_ref, "--frames", str(quadros)] + rot
                else: rcmd = [ref, jogo["rom"], "--save", s_ref, "--frames", str(quadros), "--clock", str(ts)] + (["--dmg"] if sis == "gb" else []) + rot
                run(rcmd, eref, cwd=d, timeout=7200)
                _, aout = run([sys.executable, AQUI + "/audit_compare.py", d + "/nosso.tsv", d + "/ref.tsv", "--sistema", "ds" if sis == "nds" else ("gba" if sis == "gba" else "gb"), "--min", "5"], env)
                open(d + "/auditoria.txt", "w", encoding="utf-8").write(aout)
                n1 = int(re.search(r"## 1\..*\[(\d+)\]", aout).group(1)) if re.search(r"## 1\..*\[(\d+)\]", aout) else 0
                n2 = int(re.search(r"## 2\..*\[(\d+)\]", aout).group(1)) if re.search(r"## 2\..*\[(\d+)\]", aout) else 0
                achado_aud = "constantes %d, bits %d" % (n1, n2)
            linhas.append((tag, sis, len(estados), proc, cmp_, dif, piores, len(F), achado_aud))
            for p, q in piores: achados.append((tag, q, p))
            print("%-22s estados %3d, comparados %3d, com diferença %3d, recursos %3d %s" % (tag, len(estados), cmp_, dif, len(F), achado_aud), flush=True)
    with open(saida + "/relatorio.md", "w", encoding="utf-8") as f:
        f.write("# Relatório de validação em jogo real\n\nGerado por validar.py (%s). Quadros %d, passo %d, a partir do quadro %d.\n\n" % (datetime.date.today().isoformat(), quadros, passo, ini))
        f.write("| jogo_semente | sistema | estados | processados | telas comparadas | com mais de 0,1% de diferença | piores (% @ quadro) | recursos vistos | auditoria |\n|---|---|---|---|---|---|---|---|---|\n")
        for tag, sis, ne, proc, cmp_, dif, piores, nf, aud in linhas:
            f.write("| %s | %s | %d | %d | %d | %d | %s | %d | %s |\n" % (tag, sis, ne, proc, cmp_, dif, ", ".join("%.2f%% @ %d" % (p, q) for p, q in piores) or "-", nf, aud or "-"))
        f.write("\n## Cobertura de recursos por sistema\n\n")
        for sis, F in sorted(cob_por_sis.items()):
            f.write("**%s** (%d recursos vistos): %s\n\n" % (sis, len(F), ", ".join(sorted(F))))
        f.write("## Lacunas de cobertura (recursos de vídeo que nenhum quadro usou)\n\n")
        sys.path.insert(0, AQUI)
        import features
        for sis, F in sorted(cob_por_sis.items()):
            fa = features.faltando(sis, F)
            f.write("**%s**: %d de %d recursos nunca apareceram: %s\n\n" % (sis, len(fa), len(features.UNIVERSO[sis]), ", ".join(fa) or "nenhum"))
    print("relatório em %s/relatorio.md" % saida)
    if exigir and any(l[5] for l in linhas): sys.exit(1)


if __name__ == "__main__":
    main()
