#!/usr/bin/env python3
"""features.py ESTADO.state...  : imprime os RECURSOS DE HARDWARE de vídeo que cada quadro capturado usa (estratégia E4, docs/validacao-de-jogo/README.md).

A cobertura de uma validação não se mede em mapas ou minutos de jogo, e sim em recursos do vídeo: um quadro novo só vale a pena se acrescenta um recurso que nenhum quadro anterior
tinha. Lê o .state de qualquer um dos três formatos (PKCAP3 do DS, PKGBA1 do GBA, PKGB1 do Game Boy e do Color) e devolve um conjunto de nomes. Usado pelo validar.py, que soma os
conjuntos de todos os quadros e lista o que nunca apareceu."""
import struct, sys


def feat_ds(path):
    b = open(path, "rb").read()
    off = 8
    quadro, dispcap, powcnt = struct.unpack_from("<IIH", b, off); off += 12
    vramcnt = b[off:off + 9]; off += 12
    off += 20
    io = [b[off:off + 0x70], b[off + 0x70:off + 0xE0]]; off += 0xE0
    pal = b[off:off + 0x800]; off += 0x800
    oam = b[off:off + 0x800]; off += 0x800
    off += 0xA4000 + 2 * 256 * 192 * 3
    h3 = struct.unpack_from("<12I", b, off); off += 48
    off += 32 + 64 + 16
    F = set()
    for m, nome in ((0, "A"), (1, "B")):
        r = io[m]
        d = struct.unpack_from("<I", r, 0)[0]
        F.add("ds.%s.modo_bg%d" % (nome, d & 7))
        if d & 0x10: F.add("ds.%s.obj_1d" % nome)
        if (d >> 16) & 3 == 2: F.add("ds.%s.exibe_vram" % nome)
        if (d >> 16) & 3 == 3: F.add("ds.%s.exibe_fifo" % nome)
        if (d >> 16) & 3 == 0: F.add("ds.%s.exibe_branco" % nome)
        if d & 0x80: F.add("ds.%s.bloqueio" % nome)
        if d & 0x2000: F.add("ds.%s.janela0" % nome)
        if d & 0x4000: F.add("ds.%s.janela1" % nome)
        if d & 0x8000: F.add("ds.%s.janela_obj" % nome)
        if d & 0x40000000: F.add("ds.%s.pal_ext_bg" % nome)
        if d & 0x80000000: F.add("ds.%s.pal_ext_obj" % nome)
        if d & 0x100000: F.add("ds.%s.obj_bitmap_2d_ou_1d" % nome)
        for bg in range(4):
            if not (d >> (8 + bg)) & 1: continue
            c = struct.unpack_from("<H", r, 8 + 2 * bg)[0]
            if c & 0x80: F.add("ds.%s.bg_256cores" % nome)
            if c & 0x40: F.add("ds.%s.bg_mosaico" % nome)
            if bg >= 2 and d & 7 in (1, 2, 3, 4, 5): F.add("ds.%s.bg_afim_ou_ext" % nome)
        bld = struct.unpack_from("<H", r, 0x50)[0]
        if (bld >> 6) & 3: F.add("ds.%s.blend_modo%d" % (nome, (bld >> 6) & 3))
        if struct.unpack_from("<H", r, 0x4C)[0]: F.add("ds.%s.mosaico_reg" % nome)
        mb = struct.unpack_from("<H", r, 0x6C)[0]
        if (mb >> 14) & 3: F.add("ds.%s.brilho_modo%d" % (nome, (mb >> 14) & 3))
        o = oam[m * 0x400:(m + 1) * 0x400]
        for i in range(128):
            a0, a1, a2 = struct.unpack_from("<HHH", o, i * 8)
            if (a0 & 0x300) == 0x200: continue  # desligado
            F.add("ds.%s.obj_usado" % nome)
            if a0 & 0x100: F.add("ds.%s.obj_afim" % nome)
            if (a0 & 0x300) == 0x300: F.add("ds.%s.obj_afim_dobro" % nome)
            md = (a0 >> 10) & 3
            if md: F.add("ds.%s.obj_modo%d" % (nome, md))
            if a0 & 0x2000: F.add("ds.%s.obj_256cores" % nome)
            if a0 & 0x1000: F.add("ds.%s.obj_mosaico" % nome)
            F.add("ds.%s.obj_forma%d_tam%d" % (nome, (a0 >> 14) & 3, (a1 >> 14) & 3))
    if dispcap >> 31 & 1: F.add("ds.captura_ligada")
    da = struct.unpack_from("<I", io[0], 0)[0]
    if (da & 0x108) == 0x108:
        F.add("ds.3d_ligado")
        rd = h3[1]
        for bit, nome in ((0, "textura"), (1, "toon_ou_realce"), (2, "teste_alfa"), (3, "mistura_alfa"), (4, "antiserrilhado"), (5, "bordas"), (6, "nevoa_modo"), (7, "nevoa"), (14, "imagem_fundo")):
            if rd >> bit & 1: F.add("ds.3d.%s" % nome)
        if h3[0] == 0: F.add("ds.3d.sem_poligonos")
    return F


def feat_polys(path):
    """os atributos dos polígonos da lista 3D exibida (DS)"""
    b = open(path, "rb").read()
    off = 8 + 12 + 12 + 20 + 0xE0 + 0x800 + 0x800 + 0xA4000 + 2 * 256 * 192 * 3
    h3 = struct.unpack_from("<12I", b, off); off += 48 + 32 + 64 + 16
    F = set()
    for i in range(h3[0]):
        h = struct.unpack_from("<14i", b, off); off += 14 * 4 + 10 * 9 * 4
        attr, tex, nv, flags = h[0] & 0xFFFFFFFF, h[1] & 0xFFFFFFFF, h[3], h[4]
        alfa = (attr >> 16) & 31
        if alfa == 0: F.add("ds.3d.poligono_arame")
        elif alfa < 31: F.add("ds.3d.poligono_translucido")
        md = (attr >> 4) & 3
        F.add("ds.3d.modo_poligono%d" % md)
        if attr & 0x8000: F.add("ds.3d.poligono_nevoa")
        if attr & (1 << 11): F.add("ds.3d.translucido_escreve_z")
        if attr & (1 << 14): F.add("ds.3d.z_igual")
        if attr & (1 << 12): F.add("ds.3d.poligono_longe_cruza")
        if attr & 0xF: F.add("ds.3d.luz_ligada")
        fmt = (tex >> 26) & 7
        if fmt: F.add("ds.3d.textura_formato%d" % fmt)
        if tex & (1 << 16) or tex & (1 << 17): F.add("ds.3d.textura_repete")
        if tex & (1 << 18) or tex & (1 << 19): F.add("ds.3d.textura_espelha")
        if flags & 4: F.add("ds.3d.sombra_mascara")
        if flags & 8: F.add("ds.3d.sombra")
        if flags & 32: F.add("ds.3d.w_buffer")
        if nv > 4: F.add("ds.3d.poligono_recortado")
    return F


def feat_gba(path):
    b = open(path, "rb").read()
    off = 8 + 4 + 16
    io = b[off:off + 0x58]; off += 0x58 + 0x400
    off += 0x18000
    oam = b[off:off + 0x400]
    F = set()
    d = struct.unpack_from("<H", io, 0)[0]
    F.add("gba.modo%d" % (d & 7))
    if d & 0x80: F.add("gba.bloqueio")
    if d & 0x40: F.add("gba.obj_1d")
    if d & 0x20: F.add("gba.hblank_livre")
    if d & 0x10 and (d & 7) in (4, 5): F.add("gba.quadro1")
    for bit, nome in ((13, "janela0"), (14, "janela1"), (15, "janela_obj")):
        if d >> bit & 1: F.add("gba." + nome)
    for bg in range(4):
        if not d >> (8 + bg) & 1: continue
        c = struct.unpack_from("<H", io, 8 + 2 * bg)[0]
        if c & 0x80: F.add("gba.bg_256cores")
        if c & 0x40: F.add("gba.bg_mosaico")
        if bg >= 2 and (d & 7) in (1, 2): F.add("gba.bg_afim")
        if bg >= 2 and c & 0x2000: F.add("gba.bg_afim_repete")
    bld = struct.unpack_from("<H", io, 0x50)[0]
    if (bld >> 6) & 3: F.add("gba.blend_modo%d" % ((bld >> 6) & 3))
    if struct.unpack_from("<H", io, 0x4C)[0]: F.add("gba.mosaico_reg")
    for i in range(128):
        a0, a1, a2 = struct.unpack_from("<HHH", oam, i * 8)
        if (a0 & 0x300) == 0x200: continue
        F.add("gba.obj_usado")
        if a0 & 0x100: F.add("gba.obj_afim")
        if (a0 & 0x300) == 0x300: F.add("gba.obj_afim_dobro")
        md = (a0 >> 10) & 3
        if md: F.add("gba.obj_modo%d" % md)
        if a0 & 0x2000: F.add("gba.obj_256cores")
        if a0 & 0x1000: F.add("gba.obj_mosaico")
        F.add("gba.obj_forma%d_tam%d" % ((a0 >> 14) & 3, (a1 >> 14) & 3))
    return F


def feat_gb(path):
    b = open(path, "rb").read()
    off = 8
    quadro, cgb, tv = struct.unpack_from("<III", b, off); off += 12 + 16
    io = b[off:off + 0x80]; off += 0x80 + tv
    oam = b[off:off + 0xA0]
    F = set()
    pre = "gbc." if cgb else "gb."
    l = io[0x40]
    for bit, nome in ((0, "bg"), (1, "obj"), (2, "obj_8x16"), (3, "mapa_bg_9C00"), (4, "tiles_8000"), (5, "janela"), (6, "mapa_janela_9C00")):
        if l >> bit & 1: F.add(pre + nome)
    if io[0x43] & 7: F.add(pre + "scx_fino")
    if io[0x42]: F.add(pre + "scy")
    if l & 0x20 and io[0x4B] < 167: F.add(pre + "janela_visivel")
    for i in range(40):
        y, x, t, a = oam[i * 4:i * 4 + 4]
        if y == 0 or y >= 160: continue
        F.add(pre + "obj_usado")
        if a & 0x80: F.add(pre + "obj_atras_do_bg")
        if a & 0x40: F.add(pre + "obj_vflip")
        if a & 0x20: F.add(pre + "obj_hflip")
        if cgb and a & 0x08: F.add(pre + "obj_banco1")
    return F


def _universo():
    obj_ds = ["obj_usado", "obj_afim", "obj_afim_dobro", "obj_modo1", "obj_modo2", "obj_modo3", "obj_256cores", "obj_mosaico"] + ["obj_forma%d_tam%d" % (f, t) for f in range(3) for t in range(4)]
    ds = []
    for m in "AB":
        ds += ["ds.%s.%s" % (m, x) for x in ["modo_bg%d" % i for i in range(7)] + ["obj_1d", "exibe_vram", "exibe_fifo", "exibe_branco", "bloqueio", "janela0", "janela1", "janela_obj", "pal_ext_bg",
               "pal_ext_obj", "bg_256cores", "bg_mosaico", "bg_afim_ou_ext", "blend_modo1", "blend_modo2", "blend_modo3", "mosaico_reg", "brilho_modo1", "brilho_modo2"] + obj_ds]
    ds += ["ds.captura_ligada", "ds.3d_ligado"] + ["ds.3d.%s" % x for x in ["textura", "toon_ou_realce", "teste_alfa", "mistura_alfa", "antiserrilhado", "bordas", "nevoa_modo", "nevoa", "imagem_fundo",
          "sem_poligonos", "poligono_arame", "poligono_translucido", "poligono_nevoa", "translucido_escreve_z", "z_igual", "poligono_longe_cruza", "luz_ligada", "textura_repete", "textura_espelha",
          "sombra_mascara", "sombra", "w_buffer", "poligono_recortado"] + ["modo_poligono%d" % i for i in range(4)] + ["textura_formato%d" % i for i in range(1, 8)]]
    gba = ["gba.modo%d" % i for i in range(6)] + ["gba." + x for x in ["bloqueio", "obj_1d", "hblank_livre", "quadro1", "janela0", "janela1", "janela_obj", "bg_256cores", "bg_mosaico", "bg_afim",
           "bg_afim_repete", "blend_modo1", "blend_modo2", "blend_modo3", "mosaico_reg", "obj_usado", "obj_afim", "obj_afim_dobro", "obj_modo1", "obj_modo2", "obj_256cores", "obj_mosaico"]] + \
          ["gba.obj_forma%d_tam%d" % (f, t) for f in range(3) for t in range(4)]
    gbx = ["bg", "obj", "obj_8x16", "mapa_bg_9C00", "tiles_8000", "janela", "mapa_janela_9C00", "scx_fino", "scy", "janela_visivel", "obj_usado", "obj_atras_do_bg", "obj_vflip", "obj_hflip"]
    return {"nds": ds, "gba": gba, "gb": ["gb." + x for x in gbx], "gbc": ["gbc." + x for x in gbx + ["obj_banco1"]]}


UNIVERSO = _universo()


def faltando(sistema, vistos):
    """os recursos de vídeo do sistema que NENHUM quadro capturado usou: são as lacunas de cobertura (precisam de outros jogos, outras cenas ou ROMs de teste)"""
    return [f for f in UNIVERSO[sistema] if f not in vistos]


def main():
    for p in sys.argv[1:]:
        b = open(p, "rb").read(8)
        if b.startswith(b"PKCAP3"): F = feat_ds(p) | feat_polys(p)
        elif b.startswith(b"PKGBA1"): F = feat_gba(p)
        elif b.startswith(b"PKGB1"): F = feat_gb(p)
        else: continue
        print(p, " ".join(sorted(F)))


if __name__ == "__main__":
    main()
