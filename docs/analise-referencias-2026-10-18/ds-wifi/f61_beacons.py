"""F6.1 do plano da conexão do DS: decodifica os beacons de Download Play que um jogo de geração 5 (Poké Transfer, no Laboratório) manda ao ar.
Ferramenta de TESTE, código nosso; só LÊ o registro do ar (POKE_AIR_LOG, executáveis -DPOKE_TRACE) e imprime.

Uso: f61_beacons.py REGISTRO_DO_AR [--gravar-trechos ARQUIVO.bin]
  - confere cada quadro (cabeçalho 802.11, intervalo, canal, TIM, elemento do fabricante 0xDD);
  - confere a soma de verificação de cada trecho e remonta os trechos 0..8 (a "propaganda": ícone, nome, descrição);
  - mostra o nome e a descrição como o programa Download Play do outro DS os mostraria.
O formato dos campos segue o GBATEK ("DS Wifi Nintendo Beacons"); a leitura dos nomes dos campos do WM do NitroSDK explica o que o GBATEK chama de "Fixed ID" e "Beacon Type"."""
import re, sys, collections, struct


def quadros(arq):
    out = []
    for l in open(arq, encoding="latin-1"):
        m = re.match(r"(TX|RX) t=(\d+) k=(\d+) ch=(\d+) rate=(\d+) len=(\d+) \| (.*)", l)
        if m: out.append(dict(sentido=m[1], t=int(m[2]), canal=int(m[4]), taxa=int(m[5]), n=int(m[6]), b=bytes.fromhex(m[7].replace(" ", ""))))
    return out


def soma_trecho(b):
    """a soma do GBATEK: halfwords de [22h..87h] do elemento (a partir de +0x22 do corpo do elemento 0xDD), somados, dobra o carry e inverte"""
    s = 0
    for i in range(0x22, 0x88, 2): s += b[i] | b[i + 1] << 8
    return (~(s + (s >> 16))) & 0xFFFF


def decodifica(q):
    """devolve (campos, trecho) de um beacon de 192 bytes, ou None"""
    b = q["b"]
    if len(b) < 60 or b[0] != 0x80: return None
    cab = dict(da=b[4:10].hex(":"), sa=b[10:16].hex(":"), bssid=b[16:22].hex(":"), seq=b[22] >> 4 | b[23] << 4)
    intervalo = b[32] | b[33] << 8; capab = b[34] | b[35] << 8
    ies = {}; i = 36
    while i + 2 <= len(b) - 4:
        ies.setdefault(b[i], b[i + 2:i + 2 + b[i + 1]]); i += 2 + b[i + 1]
    cab.update(intervalo_tu=intervalo, capab=capab, taxas=ies.get(1, b"").hex(" "), canal=ies.get(3, b"\0")[0], tim=ies.get(5, b"").hex(" "))
    v = ies.get(0xDD)
    if v is None or v[:4] != bytes((0, 9, 0xBF, 0)): return cab, None
    cab.update(passo=v[4] | v[5] << 8, sync_lcd=v[6] | v[7] << 8, magia=v[8] | v[9] << 8, versao=v[10] | v[11] << 8,
               ggid=struct.unpack_from("<I", v, 12)[0], tgid=v[16] | v[17] << 8, tam_info=v[18], atributos=v[19],
               tam_cmd=v[20] | v[21] << 8, tam_resp=v[22] | v[23] << 8)
    if len(v) < 0x88: return cab, None
    cab.update(ggid2=struct.unpack_from("<I", v, 24)[0], ultimo=v[28], sessao=v[29], filhos=v[30], num=v[31], soma=v[32] | v[33] << 8, soma_ok=(soma_trecho(v) == (v[32] | v[33] << 8)),
               num2=v[34], maior=v[35], tam_trecho=v[36] | v[37] << 8)
    return cab, bytes(v[38:38 + 0x62])


def main(a):
    q = [x for x in quadros(a[0]) if x["sentido"] == "TX"]
    print("%d quadros enviados" % len(q), "| tamanhos:", dict(collections.Counter(x["n"] for x in q)))
    trechos = {}
    prim = None
    por_num = collections.Counter(); somas_ruins = 0; tgids = set(); sas = set(); intervalos = set(); canais = set()
    for x in q:
        r = decodifica(x)
        if r is None: print("quadro que não é beacon: controle %02X%02X" % (x["b"][0], x["b"][1])); continue
        cab, trecho = r
        if prim is None: prim = cab
        sas.add(cab["sa"]); intervalos.add(cab["intervalo_tu"]); canais.add(cab["canal"])
        if trecho is None: continue
        tgids.add(cab["tgid"]); por_num[cab["num"]] += 1
        if not cab["soma_ok"]: somas_ruins += 1
        trechos.setdefault(cab["num"], trecho[:cab["tam_trecho"]] if cab["num"] < 9 else trecho)
    print("endereço do distribuidor:", sorted(sas), "| intervalo (TU):", sorted(intervalos), "| canal:", sorted(canais), "| tgid (fluxo aleatório):", ["%04X" % t for t in sorted(tgids)])
    print("campos fixos do primeiro beacon:", {k: (hex(v) if isinstance(v, int) and k not in ("canal",) else v) for k, v in prim.items()})
    print("beacons por trecho:", dict(sorted(por_num.items())), "| somas de verificação erradas:", somas_ruins)
    falta = [n for n in range(10) if n not in trechos]
    print("trechos que faltam:", falta or "nenhum")
    if falta: return 1
    prop = b"".join(trechos[n] for n in range(9))
    print("propaganda remontada (trechos 0..8): %d bytes (esperado 8 x 0x62 + 0x48 = %d)" % (len(prop), 8 * 0x62 + 0x48))
    print("favorita: %d | nome do dono: %d letras" % (prop[0x220], prop[0x221]))
    print("máximo de jogadores:", prop[0x236])
    nome = prop[0x238:0x238 + 96].decode("utf-16-le").split("\0")[0]
    desc = prop[0x298:0x298 + 192].decode("utf-16-le").split("\0")[0]
    print("nome do jogo (1ª linha):", repr(nome)); print("descrição:", repr(desc))
    print("máscara de jogadores (trecho 9):", "%04X" % (trechos[9][0] | trechos[9][1] << 8), "| conectados:", trechos[9][0] if False else "")
    if len(a) > 2 and a[1] == "--gravar-trechos": open(a[2], "wb").write(prop); print("propaganda gravada em", a[2])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
