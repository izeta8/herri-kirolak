"""Icono del Homebrew Channel (128x48) con las letras, el tronco y la txapela de la portada, y el hacha y la pala cruzadas.
Todo es dibujo propio. Uso: python tools/gen_icon.py [vista_previa.png]"""
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import gen_logo as L

W, H, K = 128, 48, 8        # tamaño final y sobremuestreo
OUT = "hbc/herri-kirolak/icon.png"


def outlined(im, r, col=(255, 255, 255)):
    """Borde blanco alrededor de un dibujo con transparencia."""
    a = im.getchannel("A").filter(ImageFilter.GaussianBlur(r * 0.62)).point(lambda v: min(255, max(0, (v - 26) * 9)))
    o = Image.new("RGBA", im.size, col + (0,))
    o.putalpha(a)
    return Image.alpha_composite(o, im)


def solid(im):
    """Sin las sombras suaves: solo lo opaco."""
    im = im.copy()
    im.putalpha(im.getchannel("A").point(lambda v: 255 if v > 200 else 0))
    return im


def shadow(im, dy, blur, k):
    s = Image.new("RGBA", im.size, (8, 40, 84, 0))
    s.putalpha(ImageChops.offset(im.getchannel("A"), 0, int(dy)).filter(ImageFilter.GaussianBlur(blur)).point(lambda v: int(v * k)))
    return Image.alpha_composite(s, im)


def tool(kind):
    """Hacha o pala en vertical, en un lienzo de 400x400 con el centro en el cruce."""
    im = Image.new("RGBA", (400, 400), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if kind == "axe":
        d.rounded_rectangle([188, 36, 212, 372], 11, fill=(196, 128, 62))
        d.rounded_rectangle([188, 36, 197, 372], 5, fill=(232, 172, 100))
        d.polygon([(178, 48), (222, 48), (222, 104), (178, 104)], fill=(108, 124, 146))
        d.polygon([(180, 50), (112, 22), (92, 74), (112, 134), (180, 102)], fill=(150, 168, 190))
        d.polygon([(128, 30), (112, 22), (92, 74), (112, 134), (128, 124), (112, 76)], fill=(240, 246, 252))
    else:
        # La paleta del juego (pelotari.cpp): cabeza redonda con agujeros, cuello que se abre y talón
        w = (242, 200, 138)
        d.ellipse([148, 14, 252, 118], fill=w)
        d.polygon([(148, 70), (252, 70), (244, 108), (222, 170), (213, 230), (213, 372), (187, 372), (187, 230), (178, 170), (156, 108)], fill=w)
        d.rounded_rectangle([187, 346, 230, 374], 8, fill=w)
        for x, y in ((182, 44), (218, 44), (166, 72), (200, 72), (234, 72), (182, 100), (218, 100)):
            d.ellipse([x - 7, y - 7, x + 7, y + 7], fill=(142, 92, 56))
    return im


def background():
    w, h = W * K, H * K
    bg = L.vgrad((w, h), [(0, (18, 120, 226)), (0.6, (52, 170, 246)), (1, (130, 214, 255))]).convert("RGBA")
    rays = Image.new("RGBA", (w, h), (255, 255, 255, 0))
    d = ImageDraw.Draw(rays)
    for i in range(12):
        d.pieslice([21 * K - 1200, 26 * K - 1200, 21 * K + 1200, 26 * K + 1200], i * 30, i * 30 + 13, fill=(255, 255, 255, 46))
    bg = Image.alpha_composite(bg, rays)
    d = ImageDraw.Draw(bg)
    d.ellipse([-30 * K, 35 * K, 70 * K, 90 * K], fill=(66, 176, 72))
    d.ellipse([44 * K, 38 * K, 160 * K, 90 * K], fill=(96, 200, 84))
    gloss = Image.new("RGBA", (w, h), (255, 255, 255, 0))
    ImageDraw.Draw(gloss).ellipse([-20 * K, -34 * K, 148 * K, 13 * K], fill=(255, 255, 255, 60))
    return Image.alpha_composite(bg, gloss)


def put(dst, im, cx, cy, scale):
    im = im.resize((max(1, round(im.width * scale)), max(1, round(im.height * scale))), Image.LANCZOS)
    dst.alpha_composite(im, (round(cx * K - im.width / 2), round(cy * K - im.height / 2)))


def word(dst, text, size, col, x0, x1, cy):
    """Escribe la palabra justo entre x0 y x1 (px del icono)."""
    parts = [L.log_o(size) if c == "O" else L.letter(c, size, col) for c in text]
    gap = 5
    total = sum(p[1] for p in parts) + gap * (len(parts) - 1)
    u = (x1 - x0) / total   # px del icono por px virtual del logo
    x = x0
    for im, wd in parts:
        put(dst, im, x + wd * u / 2, cy, u * K / L.S)
        x += (wd + gap) * u


def main():
    im = background()
    for kind, ang in (("pala", -42), ("axe", 42)):
        t = outlined(tool(kind).rotate(ang, Image.BICUBIC), 11)
        put(im, shadow(t, 8, 8, 0.4), 23, 24, 1.0)
    o, _ = L.log_o(124)
    put(im, o, 23, 29, 0.225 * K / L.S)
    put(im, L.beret(), 22.7, 18.5, 0.215 * K / L.S)
    txt = Image.new("RGBA", im.size, (0, 0, 0, 0))
    word(txt, "HERRI", 124, L.RED, 53, 114, 14.5)
    word(txt, "KIROLAK", 124, L.GREEN, 47, 123, 33.5)
    im.alpha_composite(shadow(outlined(solid(txt), 1.1 * K), 0.8 * K, 0.7 * K, 0.6))  # un solo borde para todo el rótulo
    im.alpha_composite(txt)
    # Esquinas redondas y filo blanco, como los canales de la Wii
    m = Image.new("L", im.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, W * K - 1, H * K - 1], 7 * K, fill=255)
    ImageDraw.Draw(im).rounded_rectangle([0, 0, W * K - 1, H * K - 1], 7 * K, outline=(255, 255, 255, 255), width=K)
    im.putalpha(m)
    icon = im.resize((W, H), Image.LANCZOS)
    icon.save(OUT, optimize=True)
    if len(sys.argv) > 1:
        pv = Image.new("RGB", (W * 6 + 20, H * 6 * 2 + 30), (14, 40, 70))
        for i, p in enumerate((sys.argv[2:] + [OUT])[:2]):
            a = Image.open(p).convert("RGBA").resize((W * 6, H * 6), Image.BICUBIC)
            pv.paste(a, (10, 10 + i * (H * 6 + 10)), a)
        pv.save(sys.argv[1])


if __name__ == "__main__":
    main()
