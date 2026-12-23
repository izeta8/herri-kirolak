"""Dibuja el logo de la portada (HERRI KIROLAK): letras abombadas con brillo, la O como un corte de tronco y la txapela.

Cada letra va en su casilla para que el juego las haga caer una a una. Genera:
  data/logo.bin              textura RGBA8 (misma cabecera que data/tex_*.bin)
  src/scenes/title_logo.h    dónde va cada pieza (px virtuales, con el centro del logo en x = 0)

Uso: python tools/gen_logo.py [vista_previa.png]
"""
import struct
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

S = 4                       # sobremuestreo
CW, CH = 136, 128           # casilla en px virtuales (la pantalla 16:9 es de 854x480 virtuales y 640x480 reales)
TW, TH = 102, 128           # casilla en la textura: así cada texel es un píxel de la tele
COLS, TEX_W, TEX_H = 5, 512, 384
OUT, DEPTH = 6, 7           # borde blanco y grosor de la letra (px virtuales)
RED = ((255, 104, 84), (226, 30, 34), (142, 10, 24))
GREEN = ((92, 214, 96), (14, 158, 72), (4, 92, 52))


def font(size):
    f = ImageFont.truetype("assets/fonts/Nunito-Variable.ttf", int(size * S))
    f.set_variation_by_axes([1000])
    return f


def vgrad(size, stops):
    w, h = size
    t = np.linspace(0, 1, h)
    a = np.stack([np.interp(t, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)], 1)
    return Image.fromarray(np.repeat(a[:, None], w, 1).astype("uint8"), "RGB")


def shift(m, dy):
    return ImageChops.offset(m, 0, int(dy * S)) if dy else m


def grow(m, r):
    # engordar con esquinas redondas: desenfocar y cortar
    return m.filter(ImageFilter.GaussianBlur(r * S * 0.62)).point(lambda v: min(255, max(0, (v - 26) * 9)))


def finish(face, top, bottom, art, side):
    """De la silueta a la letra acabada: sombra, borde blanco, canto, cara y brillo."""
    w, h = face.size
    body = face
    for d in range(1, DEPTH + 1):
        body = ImageChops.lighter(body, shift(face, d))
    white = grow(body, OUT)
    shadow = shift(white, 6).filter(ImageFilter.GaussianBlur(4 * S)).point(lambda v: int(v * 0.42))
    im = Image.new("RGBA", (w, h), (12, 60, 120, 0))
    im.putalpha(shadow)
    rim = vgrad((w, h), [(0, (255, 255, 255)), (top / h, (255, 255, 255)), (min(1, (bottom + 14 * S) / h), (206, 226, 244)), (1, (206, 226, 244))])
    im.paste(Image.composite(rim, im.convert("RGB"), white).convert("RGBA"), (0, 0), white)
    alpha = ImageChops.lighter(shadow, white)
    rgb = im.convert("RGB")
    rgb.paste(Image.new("RGB", (w, h), side), (0, 0), body)
    rgb.paste(art, (0, 0), face)
    # Brillo: media luna clara arriba y filo de luz
    inner = face.filter(ImageFilter.GaussianBlur(2.2 * S)).point(lambda v: min(255, max(0, (v - 175) * 6)))
    gl = Image.new("L", (w, h), 0)
    mid = top + (bottom - top) * 0.47
    ImageDraw.Draw(gl).ellipse([-w * 0.35, top - (bottom - top) * 0.7, w * 1.35, mid], fill=255)
    gl = ImageChops.multiply(gl, inner)
    fade = Image.fromarray(np.repeat(np.interp(np.arange(h), [top, mid], [165, 45])[:, None], w, 1).astype("uint8"), "L")
    rgb.paste((255, 255, 255), (0, 0), ImageChops.multiply(gl, fade))
    edge = ImageChops.subtract(face, shift(face, 1.6)).filter(ImageFilter.GaussianBlur(0.4 * S))
    rgb.paste((255, 255, 255), (0, 0), edge.point(lambda v: int(v * 0.55)))
    rgb.putalpha(alpha)
    return rgb


def letter(ch, size, col):
    w, h = CW * S, CH * S
    f = font(size)
    x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
    cap = -f.getbbox("H", anchor="ls")[1]
    base = (h + cap) // 2 - 2 * S
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).text((w / 2 - (x0 + x1) / 2, base), ch, font=f, fill=255, anchor="ls")
    top = base - cap
    return finish(m, top, base, vgrad((w, h), [(0, col[0]), (top / h, col[0]), ((top + cap * 0.62) / h, col[1]), (base / h, col[1]), (1, col[1])]), col[2]), (x1 - x0) / S


def log_o(size):
    w, h = CW * S, CH * S
    cap = -font(size).getbbox("H", anchor="ls")[1]
    r, cx, cy = cap / 2 + 2 * S, w / 2, h / 2 - 2 * S
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
    y, x = np.mgrid[0:h, 0:w]
    a = np.arctan2(y - cy, x - cx)
    d = np.hypot(x - cx, y - cy) / r * (1 + 0.012 * np.sin(5 * a) + 0.01 * np.sin(9 * a + 1))
    bark, wood, dark = np.array([122, 72, 36.]), np.array([250, 218, 156.]), np.array([214, 160, 92.])
    ring = 0.5 + 0.5 * np.cos(d * 2 * np.pi * 5.2)
    art = wood + (dark - wood) * (ring ** 3 * 0.8)[..., None]
    art = np.where((d < 0.1)[..., None], np.array([168, 112, 58.]), art)
    k = np.clip((d - 0.77) * 30, 0, 1)[..., None]
    art = art * (1 - k) + bark * (1 + 0.12 * np.sin(a * 34))[..., None] * k
    return finish(m, cy - r, cy + r, Image.fromarray(np.clip(art, 0, 255).astype("uint8"), "RGB"), (74, 40, 20)), 2 * r / S


def beret():
    w, h = CW * S, CH * S
    m = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(m)
    cx, cy = w / 2, h / 2
    e = lambda x, y, rx, ry: d.ellipse([cx + (x - rx) * S, cy + (y - ry) * S, cx + (x + rx) * S, cy + (y + ry) * S], fill=255)
    e(4, -4, 50, 17)                    # vuelo, más caído a un lado
    e(-10, 0, 40, 15)
    d.rounded_rectangle([cx - 31 * S, cy + 0 * S, cx + 25 * S, cy + 17 * S], 7 * S, fill=255)  # tirilla
    d.line([cx + 3 * S, cy - 18 * S, cx + 7 * S, cy - 29 * S], fill=255, width=5 * S)            # txortena
    art = vgrad((w, h), [(0, (74, 88, 122)), (0.36, (58, 70, 104)), (0.55, (30, 36, 58)), (1, (18, 22, 38))])
    ImageDraw.Draw(art).rounded_rectangle([cx - 31 * S, cy + 10 * S, cx + 25 * S, cy + 17 * S], 3 * S, fill=(96, 26, 30))
    return finish(m, cy - 21 * S, cy + 17 * S, art, (10, 12, 24)).rotate(9, Image.BICUBIC, fillcolor=(12, 60, 120, 0))


def main():
    cells, pieces, index = [], [], {}
    rows = (("HERRI", 102, RED, 64), ("KIROLAK", 124, GREEN, 146))  # texto, cuerpo, color, y del centro
    for word, size, col, cy in rows:
        ws = []
        for ch in word:
            key = (ch, size)
            if key not in index:
                index[key] = len(cells)
                im, wd = log_o(size) if ch == "O" else letter(ch, size, col)
                cells.append((im, wd))
            ws.append(index[key])
        gap = OUT + 2.5
        total = sum(cells[i][1] for i in ws) + gap * (len(ws) - 1)
        x = -total / 2
        for i in ws:
            pieces.append((i, x + cells[i][1] / 2, cy))
            x += cells[i][1] + gap
    cells.append((beret(), 0))
    pieces.append((len(cells) - 1, pieces[0][1] - 4, 17))  # sobre la H
    tex = Image.new("RGBA", (TEX_W, TEX_H), (12, 60, 120, 0))
    for i, (im, _) in enumerate(cells):
        # reducir con el alfa premultiplicado: sin halos
        a = np.asarray(im, float)
        al = a[..., 3:] / 255
        pm = Image.fromarray(np.dstack([a[..., :3] * al, a[..., 3:]]).round().astype("uint8"), "RGBA").resize((TW, TH), Image.BOX)
        b = np.asarray(pm, float)
        ba = b[..., 3:] / 255
        rgb = np.where(ba > 0.004, b[..., :3] / np.maximum(ba, 0.004), [12, 60, 120])
        tex.paste(Image.fromarray(np.dstack([np.clip(rgb, 0, 255), b[..., 3:]]).astype("uint8"), "RGBA"), ((i % COLS) * TW, (i // COLS) * TH))
    t = np.asarray(tex)
    out = bytearray()
    for y in range(0, TEX_H, 4):
        for x in range(0, TEX_W, 4):
            b = t[y:y + 4, x:x + 4].reshape(16, 4)
            out += b[:, [3, 0]].tobytes() + b[:, [1, 2]].tobytes()
    with open("data/logo.bin", "wb") as f:  # GX_TF_RGBA8 = 6
        f.write((b"TEX1" + struct.pack(">4H", TEX_W, TEX_H, 6, 1)).ljust(32, b"\0") + out)
    with open("src/scenes/title_logo.h", "w", newline="\n") as f:
        f.write("#pragma once\n// Generado por tools/gen_logo.py: no editar. Piezas del logo (la última, la txapela): casilla de la textura y centro\n"
                f"constexpr float LOGO_CELL_W = {CW}, LOGO_CELL_H = {CH}, LOGO_CELL_U = {TW / TEX_W:.6f}f, LOGO_CELL_V = {TH / TEX_H:.6f}f;\n"
                f"constexpr int LOGO_COLS = {COLS};\nstruct LogoPiece {{ int cell; float x, y; }};\nconstexpr LogoPiece LOGO[] = {{\n"
                + "".join(f"    {{{i}, {x:.1f}f, {y:.1f}f}},\n" for i, x, y in pieces) + "};\nconstexpr int LOGO_N = sizeof(LOGO) / sizeof(LOGO[0]);\n")
    if len(sys.argv) > 1:
        pv = Image.new("RGB", (854, 240), (40, 140, 236))
        for i, x, y in pieces:
            c = tex.crop(((i % COLS) * TW, (i // COLS) * TH, (i % COLS + 1) * TW, (i // COLS + 1) * TH)).resize((CW, CH), Image.BICUBIC)
            pv.paste(c, (int(427 + x - CW / 2), int(y + 16 - CH / 2)), c)
        pv.save(sys.argv[1])


if __name__ == "__main__":
    main()
