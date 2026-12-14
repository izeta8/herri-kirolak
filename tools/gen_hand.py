"""Convierte la imagen de la mano del puntero (assets/ui/hand_source.png, la mandó el usuario) en textura GX.

- Quita la sombra suave que trae la imagen (fondo ya transparente): la sombra la pinta el juego.
- Borra el "1" azul (se rellena con el degradado de la palma): el número lo pinta el juego, del color de cada jugador.
- Recorta a la mano, la reduce a 128×128 y la guarda en RGBA8 en bloques 4×4 (32 bytes AR + 32 bytes GB por bloque).
- Imprime la punta del índice y el centro del número en fracciones de la textura: copiarlos a HAND_* en ui.cpp.

Uso: python tools/gen_hand.py   -> data/hand.bin (+ build/screenshots/hand_preview.png)
"""
import os
from collections import deque

import numpy as np
from PIL import Image, ImageFilter

OUT = 128


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    srcim = Image.open(os.path.join(root, "assets", "ui", "hand_source.png")).convert("RGBA")
    rgba0 = np.asarray(srcim).astype(np.int32)
    src = rgba0[..., :3]
    a0 = rgba0[..., 3].astype(np.float32)
    h, w, _ = src.shape
    r, g, b = src[..., 0], src[..., 1], src[..., 2]

    # 1) la imagen trae fondo transparente y una sombra suave (alfa bajo): fuera la sombra, que la pinta el juego.
    #    Fondo = lo que se alcanza desde los bordes por píxeles no opacos; la mano es el resto.
    thin = a0 < 200
    bg = np.zeros((h, w), bool)
    q = deque()
    for x in range(w):
        q.append((0, x)); q.append((h - 1, x))
    for y in range(h):
        q.append((y, 0)); q.append((y, w - 1))
    while q:
        y, x = q.popleft()
        if bg[y, x] or not thin[y, x]:
            continue
        bg[y, x] = True
        if y > 0: q.append((y - 1, x))
        if y < h - 1: q.append((y + 1, x))
        if x > 0: q.append((y, x - 1))
        if x < w - 1: q.append((y, x + 1))
    hand = Image.fromarray(np.where(bg, 0, 255).astype(np.uint8))
    near = np.asarray(hand.filter(ImageFilter.MaxFilter(5))) > 0
    a = np.where(bg, 0, 255).astype(np.float32)
    soft = near & bg
    a[soft] = np.clip((a0[soft] - 90) / (200 - 90), 0, 1) * 255  # antialias del contorno, sin la sombra
    out = src.copy()
    out[soft] = (0x26, 0x26, 0x26)
    lum = src.mean(axis=2)

    # 2) número azul: se rellena con el color de la palma de la misma fila (el degradado es vertical)
    blue = (b - r > 60) & (b > 150) & ~bg
    ys, xs = np.nonzero(blue)
    num_c = (xs.mean(), ys.mean())
    blue_d = np.asarray(Image.fromarray(blue.astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(9))) > 0
    x_ref = int(xs.max() + 60)
    for y in np.unique(np.nonzero(blue_d)[0]):
        row = blue_d[y]
        out[y, row] = src[y, x_ref]

    # 3) recorte cuadrado a la mano y reducción
    ys, xs = np.nonzero(a > 0)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    side = max(x1 - x0, y1 - y0) + 8
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    bx, by = int(cx - side / 2), int(cy - side / 2)
    rgba = np.dstack([out, a]).clip(0, 255).astype(np.uint8)
    im = Image.fromarray(rgba, "RGBA").crop((bx, by, bx + side, by + side))
    # premultiplicar antes de reducir para que el borde no salga con halo claro
    arr = np.asarray(im).astype(np.float32)
    arr[..., :3] *= arr[..., 3:4] / 255
    pm = Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGBA").resize((OUT, OUT), Image.LANCZOS)
    arr = np.asarray(pm).astype(np.float32)
    al = arr[..., 3:4]
    arr[..., :3] = np.where(al > 0, arr[..., :3] * 255 / np.maximum(al, 1), 0)
    small = Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGBA")

    # punta del índice: el píxel opaco más alto
    top = np.nonzero(a[y0] > 0)[0]
    tip = ((top.mean() - bx) / side, (y0 - by) / side)
    num = ((num_c[0] - bx) / side, (num_c[1] - by) / side)
    print("HAND_TIP_U/V = %.3f, %.3f   HAND_NUM_U/V = %.3f, %.3f" % (tip + num))

    prev = Image.new("RGBA", (OUT * 3, OUT * 3), (90, 140, 200, 255))
    prev.alpha_composite(small.resize((OUT * 3, OUT * 3), Image.NEAREST))
    os.makedirs(os.path.join(root, "build", "screenshots"), exist_ok=True)
    prev.save(os.path.join(root, "build", "screenshots", "hand_preview.png"))

    px = small.load()
    data = bytearray()
    for ty in range(0, OUT, 4):
        for tx in range(0, OUT, 4):
            ar, gb = bytearray(), bytearray()
            for y in range(ty, ty + 4):
                for x in range(tx, tx + 4):
                    rr, gg, bb, aa = px[x, y]
                    ar += bytes((aa, rr))
                    gb += bytes((gg, bb))
            data += ar + gb
    dst = os.path.join(root, "data", "hand.bin")
    with open(dst, "wb") as f:
        f.write(data)
    print(dst, len(data))


if __name__ == "__main__":
    main()
