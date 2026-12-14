"""Dibuja la mano del puntero (diseño propio) y la guarda como textura RGBA8 de GX (Wii).

Mano recta: el índice apunta hacia arriba (paralelo al eje Y), tres dedos doblados a la derecha y el pulgar a la
izquierda; guante blanco con degradado azulado y contorno oscuro grueso. El número del jugador lo pinta el juego.

Uso: python tools/gen_hand.py            -> data/hand.bin (+ build/screenshots/hand_preview.png)
Formato: 128×128 RGBA8 en bloques 4×4 (por bloque: 32 bytes AR y 32 bytes GB). Constantes del punto caliente y del
número en ui.cpp (HAND_*), en fracciones de la textura.
"""
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

S = 512          # lienzo de trabajo (se reduce a OUT con buen filtrado)
OUT = 128
OUTLINE = 17     # grosor del contorno en el lienzo
DARK = (0x2A, 0x2B, 0x2E)


def capsule(d, a, b, r, fill):
    d.line([a, b], fill=fill, width=int(2 * r))
    for (x, y) in (a, b):
        d.ellipse([x - r, y - r, x + r, y + r], fill=fill)


def rrect(d, box, r, fill):
    d.rounded_rectangle(box, radius=r, fill=fill)


def shape_mask():
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    # índice: recto, de arriba abajo
    rrect(d, [150, 26, 236, 330], 43, 255)
    # tres dedos doblados (nudillos), cada uno un poco más bajo y estrecho
    rrect(d, [232, 170, 316, 340], 42, 255)
    rrect(d, [312, 186, 392, 350], 40, 255)
    rrect(d, [388, 206, 456, 360], 34, 255)
    # palma y muñeca (se estrecha un poco abajo)
    d.polygon([(150, 260), (458, 270), (452, 400), (420, 486), (196, 486), (150, 420)], fill=255)
    rrect(d, [150, 250, 458, 420], 60, 255)
    rrect(d, [190, 380, 428, 488], 34, 255)
    # pulgar: hacia arriba a la izquierda, pegado a la palma
    capsule(d, (88, 262), (176, 372), 40, 255)
    return m


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    mask = shape_mask()
    outline = mask.filter(ImageFilter.MaxFilter(2 * OUTLINE + 1))

    # relleno: blanco arriba, azul muy claro abajo a la derecha
    grad = Image.new("RGB", (S, S))
    gp = grad.load()
    for y in range(S):
        for x in range(S):
            t = max(0.0, min(1.0, (y - 250) / 240 + (x - 200) / 900))
            t = t * t * (3 - 2 * t)
            gp[x, y] = (int(255 - 60 * t), int(255 - 37 * t), int(255 - 19 * t))

    img = Image.new("RGBA", (S, S), DARK + (0,))
    img.putalpha(outline)
    img.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(img)
    w = 12
    # pliegues: separación índice / dedos doblados y entre los nudillos
    for (x0, y0, x1, y1) in ((236, 206, 244, 336), (314, 222, 320, 318), (390, 256, 394, 326)):
        d.line([(x0, y0), (x1, y1)], fill=DARK, width=w)
        for (x, y) in ((x0, y0), (x1, y1)):
            d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=DARK)
    # pliegue del pulgar
    d.line([(150, 300), (188, 360)], fill=DARK, width=w)
    d.ellipse([188 - w / 2, 360 - w / 2, 188 + w / 2, 360 + w / 2], fill=DARK)
    # brillo en el índice
    hl = Image.new("L", (S, S), 0)
    ImageDraw.Draw(hl).rounded_rectangle([172, 52, 190, 190], radius=9, fill=150)
    hl = hl.filter(ImageFilter.GaussianBlur(4))
    hl = ImageChops.multiply(hl, mask)
    img.paste(Image.new("RGB", (S, S), (255, 255, 255)), (0, 0), hl)

    small = img.resize((OUT, OUT), Image.LANCZOS)
    os.makedirs(os.path.join(root, "build", "screenshots"), exist_ok=True)
    prev = Image.new("RGBA", (OUT * 3, OUT * 3), (90, 140, 200, 255))
    prev.alpha_composite(small.resize((OUT * 3, OUT * 3), Image.NEAREST))
    prev.save(os.path.join(root, "build", "screenshots", "hand_preview.png"))

    px = small.load()
    out = bytearray()
    for ty in range(0, OUT, 4):
        for tx in range(0, OUT, 4):
            ar, gb = bytearray(), bytearray()
            for y in range(ty, ty + 4):
                for x in range(tx, tx + 4):
                    r, g, b, a = px[x, y]
                    ar += bytes((a, r))
                    gb += bytes((g, b))
            out += ar + gb
    dst = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "data", "hand.bin")
    with open(dst, "wb") as f:
        f.write(out)
    print(dst, len(out))


if __name__ == "__main__":
    main()
