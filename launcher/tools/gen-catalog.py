#!/usr/bin/env python3
"""Gera o catálogo do launcher (catalog.c) a partir dos Pokemon-*/game.conf.

Uso: gen-catalog.py RAIZ_DO_REPOSITORIO SAIDA.c [--check-docs]

Cada game.conf ganha 3 chaves além das de sempre (sintaxe de shell, como o resto do arquivo):
  ORDEM=101        geração = ORDEM/100, posição na geração = o resto (única no repositório)
  ROM_CODE="..."   prefixo do código no cabeçalho da ROM (Game Boy: o título em 0x134; GBA: 0xAC; DS: 0x0C); vazio só nos jogos em breve
  ROM_SHA1="..."   SHA-1 das cópias verificadas (docs/jogos.md), separados por espaço; vazio só nos jogos em breve
  LAUNCHER=em-breve   (opcional) o jogo aparece na lista, mas ainda não dá para montar (hoje: os de 3DS)
Se algo faltar ou estiver errado o gerador FALHA com a mensagem do arquivo e da chave: não existe lista escrita à mão.
--check-docs confere também se cada SHA-1 está na tabela de docs/jogos.md, na linha do jogo certo.
"""
import glob
import os
import re
import sys

EXT_POR_SISTEMA = {"gb": {"gb"}, "gbc": {"gb", "gbc"}, "gba": {"gba"}, "nds": {"nds"}, "3ds": {"3ds"}}
FAMILIA = {"gb": "gb", "gbc": "gb", "gba": "gba", "nds": "nds", "3ds": "3ds"}


def erro(msg):
    print("gen-catalog: " + msg, file=sys.stderr)
    sys.exit(1)


def ler_conf(caminho):
    kv = {}
    texto = open(caminho, encoding="utf-8").read()
    for linha in texto.splitlines():
        m = re.match(r'^([A-Z_0-9]+)=(?:"([^"]*)"|(\S*))\s*(?:#.*)?$', linha)
        if m:
            kv[m.group(1)] = m.group(2) if m.group(2) is not None else m.group(3)
    return kv


def c_str(s):
    # UTF-8 cru dentro das aspas (o gcc aceita); só escapa o que quebra a sintaxe do C
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 2:
        print(__doc__)
        sys.exit(2)
    raiz, saida = args
    jogos = []
    confs = glob.glob(os.path.join(raiz, "games", "Pokemon-*", "game.conf")) or glob.glob(os.path.join(raiz, "Pokemon-*", "game.conf"))
    for conf in sorted(confs):
        pasta = os.path.basename(os.path.dirname(conf))
        chave = pasta.split("-", 1)[1]
        kv = ler_conf(conf)
        onde = f"{pasta}/game.conf"
        for k in ("NAME", "ID", "DIR", "BIN", "SYSTEM", "ROM", "APPIMAGE", "ORDEM"):
            if not kv.get(k):
                erro(f"{onde}: falta a chave {k}")
        sistema = kv["SYSTEM"]
        if sistema not in EXT_POR_SISTEMA:
            erro(f"{onde}: SYSTEM={sistema} desconhecido")
        if not kv["ORDEM"].isdigit() or not (100 <= int(kv["ORDEM"]) < 1000):
            erro(f"{onde}: ORDEM={kv['ORDEM']} deve ser um número de 3 dígitos (geração e posição, ex.: 101)")
        em_breve = kv.get("LAUNCHER", "") == "em-breve"
        if kv.get("LAUNCHER", "") not in ("", "em-breve"):
            erro(f"{onde}: LAUNCHER={kv['LAUNCHER']} desconhecido (só existe em-breve)")
        ext = kv["ROM"].rsplit(".", 1)[-1].lower() if "." in kv["ROM"] else ""
        if ext not in EXT_POR_SISTEMA[sistema]:
            erro(f"{onde}: a extensão de ROM={kv['ROM']} não combina com SYSTEM={sistema}")
        code, sha = kv.get("ROM_CODE", ""), kv.get("ROM_SHA1", "").split()
        if not em_breve:
            if not code:
                erro(f"{onde}: falta ROM_CODE (o código do jogo no cabeçalho da ROM)")
            if not sha:
                erro(f"{onde}: falta ROM_SHA1 (o SHA-1 da ROM verificada, de docs/jogos.md)")
        for s in sha:
            if not re.fullmatch(r"[0-9a-f]{40}", s):
                erro(f"{onde}: ROM_SHA1 tem um valor que não é SHA-1 em minúsculas: {s}")
        if len(code) > 15:
            erro(f"{onde}: ROM_CODE longo demais (o título do Game Boy tem 15 bytes)")
        jogos.append({
            "key": chave, "name": kv["NAME"], "id": kv["ID"], "dir": kv["DIR"], "bin": kv["BIN"], "system": sistema,
            "link": kv.get("LINK_SYSTEM", ""), "ordem": int(kv["ORDEM"]), "rom_file": kv["ROM"], "rom_ext": ext,
            "out_name": re.sub(r"\.AppImage$", "", kv["APPIMAGE"]), "code": code, "sha1": " ".join(sha), "soon": 1 if em_breve else 0, "onde": onde,
        })
    if not jogos:
        erro(f"nenhum Pokemon-*/game.conf em {raiz}")

    ordens = {}
    for j in jogos:
        if j["ordem"] in ordens:
            erro(f"ORDEM={j['ordem']} repetida: {ordens[j['ordem']]} e {j['onde']}")
        ordens[j["ordem"]] = j["onde"]
    # um código não pode ser prefixo de outro da mesma família: a identificação dependeria da ordem
    for a in jogos:
        for b in jogos:
            if a is not b and a["code"] and b["code"] and FAMILIA[a["system"]] == FAMILIA[b["system"]] and b["code"].startswith(a["code"]):
                erro(f"ROM_CODE ambíguo: {a['onde']} ({a['code']!r}) é prefixo de {b['onde']} ({b['code']!r})")
    # nem o mesmo SHA-1 em dois jogos
    vistos = {}
    for j in jogos:
        for s in j["sha1"].split():
            if s in vistos:
                erro(f"o SHA-1 {s} está em {vistos[s]} e em {j['onde']}")
            vistos[s] = j["onde"]

    if "--check-docs" in sys.argv:
        docs = open(os.path.join(raiz, "docs", "jogos.md"), encoding="utf-8").read().splitlines()
        for j in jogos:
            for s in j["sha1"].split():
                linhas = [l for l in docs if s in l]
                if not linhas:
                    erro(f"{j['onde']}: o SHA-1 {s} não está na tabela de docs/jogos.md")
                if j["name"] not in linhas[0]:
                    erro(f"{j['onde']}: o SHA-1 {s} está em docs/jogos.md, mas na linha de outro jogo: {linhas[0][:80]}")

    jogos.sort(key=lambda j: j["ordem"])
    linhas = ['/* Gerado por launcher/tools/gen-catalog.py a partir dos game.conf de cada Pokemon-<Jogo>. Não editar. */',
              '#include "../../launcher/core/catalog.h"', "", "const PknGame pkn_games[] = {"]
    for j in jogos:
        linhas.append("  {%s, %s, %s, %s, %s, %s, %s, %d, %s, %s, %s, %s, %s, %d}," % (
            c_str(j["key"]), c_str(j["name"]), c_str(j["id"]), c_str(j["dir"]), c_str(j["bin"]), c_str(j["system"]),
            c_str(j["link"]) if j["link"] else "0", j["ordem"], c_str(j["rom_file"]), c_str(j["rom_ext"]), c_str(j["out_name"]),
            c_str(j["code"]), c_str(j["sha1"]), j["soon"]))
    linhas += ["};", f"const int pkn_ngames = {len(jogos)};", ""]
    os.makedirs(os.path.dirname(os.path.abspath(saida)), exist_ok=True)
    novo = "\n".join(linhas)
    antigo = open(saida, encoding="utf-8").read() if os.path.exists(saida) else None
    if novo != antigo:  # só mexe no arquivo se mudou (o make não recompila à toa)
        with open(saida, "w", encoding="utf-8", newline="\n") as f:
            f.write(novo)
    print(f"gen-catalog: {len(jogos)} jogos ({sum(1 for j in jogos if not j['soon'])} disponíveis, {sum(1 for j in jogos if j['soon'])} em breve)")


if __name__ == "__main__":
    main()
