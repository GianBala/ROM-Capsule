"""A arena da batalha de 4 da geração 5 lida da tela de cima: onde está cada avatar, em casas contadas a partir da atendente, que não sai do lugar. As marcas ficam em (0, 2), (0, 4), (-6, 2) e (-6, 4)."""
import numpy as np

MARCAS = ((0, 2), (0, 4), (-6, 2), (-6, 4))


def _soma(m, h, w):
    s = np.zeros((m.shape[0] + 1, m.shape[1] + 1), int); s[1:, 1:] = m.cumsum(0).cumsum(1)
    return s[h:, w:] - s[:-h, w:] - s[h:, :-w] + s[:-h, :-w]


def le(img):
    """(eu, ocupadas) em casas (coluna, linha), ou só a direção a tentar quando a tela não basta"""
    a = np.asarray(img.convert("RGB")).astype(int)[:192, :256]; r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 8) & (b > r + 8) & (g > 100)
    cabelo = (r > 95) & (r < 175) & (g > 55) & (g < 115) & (b > 25) & (b < 85) & (r - b > 50)
    v = _soma(cabelo, 14, 16); p = _soma(piso, 10, 36)                       # o cabelo castanho dela, com chão embaixo (o placar e a parede também são castanhos)
    amarelo = (r > 190) & (g > 190) & (b < 170) & (r - b > 40); q = np.zeros((a.shape[0] + 60, a.shape[1] + 60), bool); q[22:22 + a.shape[0], 22:22 + a.shape[1]] = amarelo
    lampada = _soma(q, 58, 60)                                               # perto da lâmpada da parede (até 22 px) a madeira passa por cabelo
    melhor = (0, 0, 0)
    for y in range(0, 95):
        for x in range(12, 224):
            if v[y, x] > melhor[0] and p[y + 18, x - 10] > 60 and lampada[y, x] == 0: melhor = (v[y, x], x + 7, y + 18)
    if melhor[0] < 45: return "up"                                            # sem ela à vista: está longe, para baixo
    _, x, y = melhor
    dn = (y - 86) / 13; c0 = (x - 128) / (17 + .4 * dn)
    m = ~piso & (a.max(axis=2) > 60)
    ocupadas = []
    for l in range(1, 8):
        yy = y + 13 * l; w = 17 + .4 * (yy - 86) / 13
        for c in range(-9, 3):
            xx = int(round(128 + (c0 + c) * w)); yi = int(round(yy))
            if xx < 8 or xx > 247 or yi > 140: continue
            if m[yi - 10:yi + 8, xx - 6:xx + 7].mean() > .40: ocupadas.append((c, l))
    eu = min(ocupadas, key=lambda q: abs(q[0] + c0) + 2 * abs(q[1] + dn), default=None)
    if dn > -.6: return "down"                                               # na linha dela, junto da parede
    if eu is None or abs(eu[1] + dn) > 1 or abs(eu[0] + c0) > 1.6: return "right" if c0 > 4.5 else "up" if dn < -3.2 else "left"   # lá embaixo a câmera se afasta e a conta não vale: primeiro sobe (saindo do canto, que é cortado)
    return eu, [q for q in ocupadas if q != eu]


def passo(eu, outros, alvo):
    """a primeira direção do caminho mais curto até o alvo, contornando os outros e as outras marcas (pisar numa abre a espera); None = não há"""
    cheia = set(outros) | {(0, 0)} | (set(MARCAS) - {alvo}); fila = [(eu, None)]; vistas = {eu}
    for q, d0 in fila:
        if q == alvo: return d0
        for d, (dx, dy) in (("up", (0, -1)), ("left", (-1, 0)), ("right", (1, 0)), ("down", (0, 1))):
            n = (q[0] + dx, q[1] + dy)
            if n in vistas or n in cheia or not (-8 <= n[0] <= 1 and 1 <= n[1] <= 6): continue
            vistas.add(n); fila.append((n, d0 or d))
    return None
