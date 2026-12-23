"""Pinta las texturas de los escenarios (propias, por código) y las deja listas para GX en data/tex_*.bin.

Uso: python tools/gen_textures.py data [lamina.png]      (la lámina enseña cada textura repetida 2x2)

Estilo: limpio y luminoso, formas redondeadas con un brillo suave arriba a la izquierda y juntas blandas; poco contraste, para
que el fondo no compita con los jugadores. Todas se repiten sin costura. Dos clases:
 - de color (CMPR, 4 bits por píxel): se dibujan con el vértice en blanco (o con una sombra);
 - neutras (I8, solo claridad, casi blancas): toman el color del vértice (paredes, cemento, madera, hierba).
Fichero: "HKTX", ancho, alto, formato GX, niveles (u16 big endian), relleno hasta 32 bytes, y los niveles seguidos.
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

N = 256
FMT_I8, FMT_IA4, FMT_CMPR = 1, 2, 14


# ------------------------------------------------------------------ utilidades (todo periódico)
def blur(a, s, sy=None):
    sy = s if sy is None else sy
    h, w = a.shape
    fy, fx = np.fft.fftfreq(h)[:, None], np.fft.fftfreq(w)[None, :]
    k = np.exp(-2 * (np.pi ** 2) * ((fx * s) ** 2 + (fy * sy) ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a) * k))


def noise(rng, s, sy=None, n=N):
    """Ruido suave de media 0 y desviación 1; s = tamaño de la mancha en píxeles."""
    a = blur(rng.standard_normal((n, n)), s, sy)
    return (a - a.mean()) / a.std()


def grid(n=N):
    return np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5)


def rgb(h):
    return np.array([(h >> 16) & 255, (h >> 8) & 255, h & 255], float) / 255


def step(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return a * (1 - t) + b * t


def blocks(rows, widths, rng, radius, gap, wobble=0.0):
    """Hileras de piezas redondeadas. Devuelve: distancia al borde (>0 dentro), nº de pieza y posición local (-1..1)."""
    x, y = grid()
    if wobble:
        x = x + noise(rng, 9) * wobble
        y = y + noise(rng, 9) * wobble
    rh = N / rows
    dist = np.full((N, N), -9.0)
    idx = np.zeros((N, N), int)
    lx, ly = np.zeros((N, N)), np.zeros((N, N))
    count = 0
    for r in range(rows):
        ws = np.array(widths[r % len(widths)], float)
        ws = ws / ws.sum() * N
        x0 = (r * 0.37 % 1.0) * N if len(widths) == 1 else (rng.random() * N)
        cy = (r + 0.5) * rh
        for w in ws:
            cx = x0 + w / 2
            dx = (x - cx + N / 2) % N - N / 2
            dy = (y - cy + N / 2) % N - N / 2
            hx, hy = w / 2 - gap, rh / 2 - gap
            qx, qy = np.abs(dx) - (hx - radius), np.abs(dy) - (hy - radius)
            d = radius - (np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0))
            m = d > dist
            dist[m], idx[m], lx[m], ly[m] = d[m], count, (dx / hx)[m], (dy / hy)[m]
            count += 1
            x0 += w
    return dist, idx, lx, ly, count


def stones(rng, dist, idx, lx, ly, count, tones, joint, bevel, gloss, grain):
    """Colorea piezas: tono propio, canto iluminado arriba-izquierda, sombra abajo-derecha y junta blanda."""
    tones = np.array([rgb(t) for t in tones])
    pick = tones[rng.integers(0, len(tones), count)] * (1 + rng.uniform(-0.035, 0.035, (count, 1)))
    col = pick[idx]
    light = np.clip(-(lx + ly * 1.4) / 2.4, -1, 1)
    edge = 1 - step(0, bevel, dist)
    k = 1 + gloss * light * (0.35 + 0.65 * edge) + grain * noise(rng, 2.2) + grain * noise(rng, 14)
    col = col * k[..., None]
    return mix(np.broadcast_to(rgb(joint), col.shape), col, step(-1.2, 1.6, dist))


# ------------------------------------------------------------------ texturas
def paving(rng):
    # Adoquín de la plaza: 8 hileras; gris cálido claro
    w = [[5, 6, 4, 5, 6, 5], [6, 5, 5, 4, 6, 5], [4, 6, 5, 6, 5, 5]]
    return stones(rng, *blocks(8, w, rng, 7, 1.6, 0.5), [0xDDD3C0, 0xD3C9B8, 0xE4DAC6, 0xCFC6B7, 0xDCCDB8], 0xAFA490, 7, 0.11, 0.012)


def slabs(rng):
    w = [[1, 1], [1, 1]]
    d = blocks(2, [[1, 1]], rng, 5, 1.3)
    return stones(rng, *d, [0xD9D5CB, 0xD3CFC5, 0xDEDACF], 0xAAA59A, 5, 0.05, 0.010)


def ashlar(rng):
    # Sillares de arenisca dorada de la iglesia
    w = [[7, 9, 8], [9, 6, 9], [8, 8, 7, 5]]
    return stones(rng, *blocks(6, w, rng, 5, 1.4, 0.4), [0xE6CD9C, 0xDFC592, 0xEBD5A8, 0xD9BE8C, 0xE4CBA0], 0xBB9F72, 7, 0.08, 0.014)


def pebbles(rng):
    # Canto rodado: Voronoi periódico de puntos en rejilla movida
    g = 8
    pts = np.array([((i + 0.5 + rng.uniform(-0.3, 0.3) + (j % 2) * 0.5) * N / g, (j + 0.5 + rng.uniform(-0.25, 0.25)) * N / g)
                    for j in range(g) for i in range(g)])
    x, y = grid()
    ds = np.stack([np.hypot((x - px + N / 2) % N - N / 2, ((y - py + N / 2) % N - N / 2) * 1.12) for px, py in pts])
    o = np.argsort(ds, 0)
    d1, d2 = np.take_along_axis(ds, o[:1], 0)[0], np.take_along_axis(ds, o[1:2], 0)[0]
    idx = o[0]
    dist = blur((d2 - d1) * 0.5, 1.4) - 2.0
    lx = ((x - pts[idx, 0] + N / 2) % N - N / 2) / 16
    ly = ((y - pts[idx, 1] + N / 2) % N - N / 2) / 16
    return stones(rng, dist, idx, lx, ly, len(pts), [0xCDBFA3, 0xB7AC98, 0xDACDB2, 0xA9A192, 0xC2AE8C], 0x8C8069, 9, 0.24, 0.010)


def rooftiles(rng):
    # Teja: hileras que se montan; canal redondeado y sombra bajo cada borde
    x, y = grid()
    rows, cols = 8, 8
    r = np.floor(y / (N / rows))
    ty = (y / (N / rows)) % 1
    tx = (x / (N / cols)) % 1
    idx = (np.floor(x / (N / cols)) + r * cols).astype(int)
    tones = np.array([rgb(t) for t in (0xE08A5C, 0xD87C50, 0xE69768, 0xD0744A)])
    col = (tones[rng.integers(0, 4, rows * cols)] * (1 + rng.uniform(-0.04, 0.04, (rows * cols, 1))))[idx]
    round_ = np.sin(np.pi * tx)
    k = 0.70 + 0.36 * round_ ** 0.7 + 0.10 * np.exp(-((tx - 0.36) / 0.12) ** 2)
    k *= 0.74 + 0.26 * step(0.0, 0.30, ty)
    k += 0.05 * step(0.80, 0.97, ty)
    return col * k[..., None]


def bark(rng):
    # Corteza de haya: u = a lo largo del tronco; vetas alargadas y suaves
    a = noise(rng, 22, 5)
    b = noise(rng, 9, 2)
    k = step(-1.6, 1.6, a * 0.8 + b * 0.5)
    col = mix(rgb(0x7A5232), rgb(0xA97A4E), k)
    crack = step(1.0, 1.9, noise(rng, 16, 1.8))
    col = mix(col, rgb(0x5C3B24), crack * 0.75)
    return col * (1 + 0.05 * np.roll(b, 2, 0) - 0.05 * b)[..., None]


def endgrain(rng):
    # Testa del tronco: anillos concéntricos (no se repite: va de 0 a 1)
    x, y = grid()
    dx, dy = (x - N / 2) / (N / 2), (y - N / 2) / (N / 2)
    r = np.hypot(dx, dy) * (1 + 0.007 * noise(rng, 40))
    ring = 0.5 + 0.5 * np.cos(r * 2 * np.pi * 6)
    col = mix(rgb(0xFBE4AE), rgb(0xCF9A56), ring ** 2.2 * 0.85)
    col = mix(col, rgb(0xDDAF6A), 1 - step(0.0, 0.16, r))
    col = mix(col, rgb(0xC79A5E), step(0.86, 0.90, r))
    return mix(col, rgb(0x7A5232), step(0.92, 0.95, r))


def cutwood(rng):
    # Madera recién cortada: clara, con vetas finas
    k = 0.5 + 0.22 * noise(rng, 40, 2.2) + 0.12 * noise(rng, 26, 1.0)
    return mix(rgb(0xFBE6B4), rgb(0xE9C584), np.clip(k, 0, 1))


def plaster(rng):
    return 0.980 + 0.004 * noise(rng, 20) + 0.004 * noise(rng, 3)


def concrete(rng):
    return 0.975 + 0.003 * noise(rng, 24) + 0.003 * noise(rng, 6) + 0.007 * noise(rng, 1.4)


def planks(rng):
    # 4 tablas a lo largo de u
    x, y = grid(128)
    n = 128
    p = np.floor(y / 32).astype(int)
    e = np.minimum(y % 32, 32 - y % 32)
    tone = np.array([0.95, 0.90, 0.97, 0.92])[p]
    g = noise(rng, 26, 1.6, n) * 0.022 + noise(rng, 12, 0.8, n) * 0.012
    k = (tone + g) * (0.72 + 0.28 * step(0.0, 3.0, e))
    return k + 0.05 * np.exp(-((y % 32 - 5) / 2.0) ** 2)


def lawn(rng):
    # Hierba: matas blandas
    a = step(-1.4, 1.6, noise(rng, 5, 7, 128) + 0.7 * noise(rng, 2.0, 3.4, 128))
    return 0.86 + 0.13 * a + 0.010 * noise(rng, 22, None, 128)


def leaves(rng):
    # Follaje: bolitas con luz por arriba, como hojas agrupadas
    n = 128
    x, y = grid(n)
    k = np.full((n, n), 0.70)
    for i in range(150):
        px, py, r = rng.random() * n, rng.random() * n, rng.uniform(7, 12)
        dx, dy = (x - px + n / 2) % n - n / 2, (y - py + n / 2) % n - n / 2
        d = np.hypot(dx, dy) / r
        v = 0.86 + 0.13 * np.clip(-(dy + dx * 0.4) / r, -1, 1) - 0.05 * d ** 2
        k = np.where(d < 1, np.maximum(v, k * 0.86) if i < 40 else v, k)
    return blur(k, 0.7)


def clouds(rng):
    """4 nubes (cuadrantes de 128x64): claridad y alfa. Bordes blandos y panza un poco azulada (la da el alfa)."""
    lum, alpha = np.ones((128, 256)), np.zeros((128, 256))
    y, x = np.mgrid[0:64, 0:128] + 0.5
    for q in range(4):
        field, shade = np.zeros((64, 128)), np.zeros((64, 128))
        for i in range(16):
            t = rng.uniform(-1, 1)
            r = (1 - abs(t) ** 1.5) * rng.uniform(12, 16) + 7
            cx, cy = 64 + t * 34, 46 - r * rng.uniform(0.45, 0.95)
            d = np.hypot(x - cx, (y - cy) * 1.08) / r
            g = np.clip(1 - d * d, 0, 1)
            shade = np.where(g > 0, np.maximum(shade * 0.75, g ** 0.5 * (0.80 + 0.20 * np.clip((cy + r * 0.5 - y) / r, 0, 1))), shade)
            field = np.maximum(field, g)
        a = step(0.02, 0.42, field) * (1 - step(47, 56, y)) * step(1, 8, x) * (1 - step(120, 127, x)) * step(0, 5, y)
        s = np.s_[(q // 2) * 64:(q // 2) * 64 + 64, (q % 2) * 128:(q % 2) * 128 + 128]
        lum[s] = 0.86 + 0.14 * step(0.45, 0.98, shade)
        alpha[s] = a
    return lum, alpha


# ------------------------------------------------------------------ formatos de GX
def half(a):
    return (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) / 4


def tile(a, bw, bh):
    h, w = a.shape[:2]
    return a.reshape(h // bh, bh, w // bw, bw, *a.shape[2:]).swapaxes(1, 2).reshape(-1, bh, bw, *a.shape[2:])


def enc_cmpr(img):
    sub = tile(img, 8, 8)                                   # bloques de 8x8, y dentro cuatro de 4x4 en orden Z
    q = np.stack([sub[:, :4, :4], sub[:, :4, 4:], sub[:, 4:, :4], sub[:, 4:, 4:]], 1).reshape(-1, 16, 3)
    mean = q.mean(1, keepdims=True)
    c = q - mean
    cov = np.einsum("nij,nik->njk", c, c)
    axis = np.linalg.eigh(cov)[1][:, :, 2]
    t = np.einsum("nij,nj->ni", c, axis)
    lo, hi = np.percentile(t, 4, axis=1)[:, None], np.percentile(t, 96, axis=1)[:, None]

    def to565(v):
        v = np.clip(v, 0, 1)
        return ((np.round(v[:, 0] * 31).astype(int) << 11) | (np.round(v[:, 1] * 63).astype(int) << 5)
                | np.round(v[:, 2] * 31).astype(int))

    def from565(c5):
        return np.stack([(c5 >> 11) / 31, ((c5 >> 5) & 63) / 63, (c5 & 31) / 31], 1)

    a, b = to565(mean[:, 0] + axis * hi), to565(mean[:, 0] + axis * lo)
    a, b = np.maximum(a, b), np.minimum(a, b)
    same = a == b                                           # a > b: 4 colores sin transparencia
    a = np.where(same & (a < 0xFFFF), a + 1, a)
    b = np.where(a == b, b - 1, b)
    ca, cb = from565(a), from565(b)
    pal = np.stack([ca, cb, (ca * 5 + cb * 3) / 8, (ca * 3 + cb * 5) / 8], 1)   # los pesos de GX (3/8, 5/8)
    sel = ((q[:, :, None] - pal[:, None]) ** 2).sum(3).argmin(2)
    bits = (sel << (30 - 2 * np.arange(16))).sum(1)
    out = np.zeros(len(q), dtype=[("a", ">u2"), ("b", ">u2"), ("i", ">u4")])
    out["a"], out["b"], out["i"] = a, b, bits
    return out.tobytes()


def enc_i8(img):
    return tile(np.clip(np.round(img * 255), 0, 255).astype(np.uint8), 8, 4).tobytes()


def enc_ia4(lum, alpha):
    v = (np.round(np.clip(alpha, 0, 1) * 15).astype(int) << 4) | np.round(np.clip(lum, 0, 1) * 15).astype(int)
    return tile(v.astype(np.uint8), 8, 4).tobytes()


def save(path, img):
    if isinstance(img, tuple):
        h, w = img[0].shape
        fmt, data, levels = FMT_IA4, enc_ia4(*img), 1
    else:
        h, w = img.shape[:2]
        fmt = FMT_CMPR if img.ndim == 3 else FMT_I8
        data, levels = b"", 0
        while min(img.shape[:2]) >= 8:
            data += enc_cmpr(img) if fmt == FMT_CMPR else enc_i8(img)
            levels += 1
            img = half(img)
    with open(path, "wb") as f:
        f.write(struct.pack(">4s4H", b"HKTX", w, h, fmt, levels).ljust(32, b"\0") + data)
    return len(data)


TEXTURES = [paving, slabs, ashlar, pebbles, rooftiles, bark, endgrain, cutwood, plaster, concrete, planks, lawn, leaves, clouds]


def main():
    out = sys.argv[1]
    thumbs = []
    for i, fn in enumerate(TEXTURES):
        img = fn(np.random.default_rng(100 + i))
        if not isinstance(img, tuple):
            img = np.clip(img, 0, 1)
        size = save(os.path.join(out, f"tex_{fn.__name__}.bin"), img)
        print(f"{fn.__name__:10s} {size / 1024:6.1f} KB")
        if isinstance(img, tuple):
            sky = rgb(0x4AA8F0)
            v = mix(np.broadcast_to(sky, img[0].shape + (3,)), np.repeat(img[0][..., None], 3, 2), img[1])
        else:
            v = img if img.ndim == 3 else np.repeat(img[..., None], 3, 2)
            v = np.tile(v, (2, 2, 1)) if fn is not endgrain else v
        thumbs.append(Image.fromarray((np.clip(v, 0, 1) * 255).astype(np.uint8)).resize((320, 320 if fn is not clouds else 160)))
    if len(sys.argv) > 2:
        s = Image.new("RGB", (320 * 5, 320 * 3))
        for i, t in enumerate(thumbs):
            s.paste(t, (i % 5 * 320, i // 5 * 320))
        s.save(sys.argv[2])


if __name__ == "__main__":
    main()
