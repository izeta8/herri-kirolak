"""Saca de la grabación del recorrido (scripts/review.ps1) una lámina por escena, y la compara con otra revisión.

Uso: python tools/review_sheet.py <video.avi> <carpeta de salida> [--shots 6] [--compare <carpeta de otra revisión>]
     python tools/review_sheet.py <video.avi> --done      (¿ha llegado al final el recorrido? código de salida 0/1)

La marca de cuadros de arriba a la izquierda (src/scenes/dev.cpp) dice qué escena y segundo es cada fotograma.
Deja: NN-lamina.png (varios momentos de la escena), NN-MM.png (cada momento a tamaño nativo), datos.json y, con
--compare, NN-antes-despues.png (izquierda antes, derecha después).
"""
import argparse
import json
import os
import subprocess
import sys

import imageio_ffmpeg
import numpy as np
from PIL import Image, ImageDraw

BITS = 28
SKIP = 1.5   # s de cada escena que no se miran (fundido de entrada)


def probe_size(path):
    r = imageio_ffmpeg.read_frames(path)
    meta = next(r)
    r.close()
    return meta["size"]


def read_marks(path, w, h):
    """(nº de fotograma, acabado, escena, segundo, miles de vértices) de cada fotograma con marca válida."""
    cell = 10 * w / 854.0
    cw, ch = (int(cell * BITS) + 2) // 2 * 2, 10  # par: ffmpeg redondea los recortes impares
    cmd = [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "quiet", "-i", path, "-vf", f"crop={cw}:{ch}:0:0,format=gray",
           "-fps_mode", "passthrough", "-f", "rawvideo", "-"]
    raw = subprocess.run(cmd, stdout=subprocess.PIPE).stdout
    size = cw * ch
    out = []
    xs = [int((i + 0.5) * cell) for i in range(BITS)]
    for n in range(len(raw) // size):
        img = np.frombuffer(raw, np.uint8, size, n * size).reshape(ch, cw)
        vals = [int(img[3:7, x - 1:x + 2].mean()) for x in xs]
        if any(90 < v < 165 for v in vals):
            continue
        b = [1 if v > 127 else 0 for v in vals]
        if b[:3] != [1, 0, 1] or sum(b[:-1]) % 2 != b[-1]:
            continue
        num = lambda a, c: int("".join(map(str, b[a:a + c])), 2)
        out.append((n, b[3], num(4, 5), num(9, 8) / 2.0, num(17, 10)))
    return out


def grab(path, frames, w, h):
    """Fotogramas concretos, en una sola pasada."""
    sel = "+".join(f"eq(n\\,{n})" for n in sorted(frames))
    cmd = [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "quiet", "-i", path, "-vf", f"select='{sel}'", "-fps_mode", "passthrough",
           "-pix_fmt", "rgb24", "-f", "rawvideo", "-"]
    raw = subprocess.run(cmd, stdout=subprocess.PIPE).stdout
    size = w * h * 3
    return {n: Image.frombytes("RGB", (w, h), raw[i * size:(i + 1) * size])
            for i, n in enumerate(sorted(frames)) if (i + 1) * size <= len(raw)}


def metrics(im):
    a = np.asarray(im).astype(int)[12:]
    hi, lo = a.max(2), a.min(2)
    return {"quemado": round(float((lo >= 250).mean() * 100), 1),   # % de blanco puro
            "negro": round(float((hi <= 12).mean() * 100), 1),
            "color": round(float(((hi - lo) / np.maximum(hi, 1)).mean() * 100), 1)}


def sheet(images, labels, cols):
    w, h = images[0].size
    rows = (len(images) + cols - 1) // cols
    s = Image.new("RGB", (w * cols, h * rows))
    d = ImageDraw.Draw(s)
    for i, (im, t) in enumerate(zip(images, labels)):
        x, y = i % cols * w, i // cols * h
        s.paste(im, (x, y))
        d.rectangle([x, y, x + 262, y + 14], fill=(0, 0, 0))
        d.text((x + 4, y + 1), t, fill=(255, 255, 0))
    return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("video")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--shots", type=int, default=6)
    ap.add_argument("--compare", default="")
    ap.add_argument("--done", action="store_true")
    o = ap.parse_args()
    w, h = probe_size(o.video)
    marks = read_marks(o.video, w, h)
    if o.done:
        sys.exit(0 if marks and marks[-1][1] else 1)
    if not marks:
        sys.exit("No hay marcas del recorrido en el vídeo: ¿se compiló con SCENE_TOUR y llegó a arrancar?")
    os.makedirs(o.out, exist_ok=True)
    scenes = {}
    for n, done, sc, t, kv in marks:
        if not done:
            scenes.setdefault(sc, []).append((n, t, kv))
    picks = {}
    for sc, fr in scenes.items():
        ok = [f for f in fr if f[1] >= SKIP] or fr
        end = ok[-1][1]
        # Segundos fijos (no fotogramas): así dos revisiones enseñan el mismo momento
        times = [SKIP + (end - SKIP) * (i + 0.5) / o.shots for i in range(o.shots)]
        picks[sc] = [min(ok, key=lambda f: abs(f[1] - t)) for t in times]
    imgs = grab(o.video, {f[0] for p in picks.values() for f in p}, w, h)
    data = {}
    for sc, p in picks.items():
        p = [f for f in p if f[0] in imgs]
        ims = [imgs[f[0]] for f in p]
        for i, im in enumerate(ims):
            im.save(os.path.join(o.out, f"{sc:02d}-{i:02d}.png"))
        sheet(ims, [f"escena {sc}  {f[1]:.1f} s" for f in p], 2).save(os.path.join(o.out, f"{sc:02d}-lamina.png"))
        m = [metrics(im) for im in ims]
        data[sc] = {k: round(sum(x[k] for x in m) / len(m), 1) for k in m[0]}
        data[sc]["kvert"] = max([f[2] for f in scenes[sc] if f[1] >= SKIP] or [0])
        line = f"escena {sc:2d}: " + "  ".join(f"{k} {v}" for k, v in data[sc].items())
        old = os.path.join(o.compare, "datos.json") if o.compare else ""
        if old and os.path.exists(old):
            prev = json.load(open(old, encoding="utf-8")).get(str(sc))
            if prev:
                line += "   (antes: " + "  ".join(f"{k} {v}" for k, v in prev.items()) + ")"
                pair, lab = [], []
                for i in (0, len(ims) // 2, len(ims) - 1):
                    q = os.path.join(o.compare, f"{sc:02d}-{i:02d}.png")
                    if os.path.exists(q):
                        pair += [Image.open(q).convert("RGB").resize((w, h)), ims[i]]
                        lab += ["ANTES", "DESPUES"]
                if pair:
                    sheet(pair, lab, 2).save(os.path.join(o.out, f"{sc:02d}-antes-despues.png"))
        print(line)
    json.dump(data, open(os.path.join(o.out, "datos.json"), "w", encoding="utf-8"), indent=1)
    print("->", o.out)


if __name__ == "__main__":
    main()
