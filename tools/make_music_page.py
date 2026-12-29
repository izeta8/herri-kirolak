"""Página para elegir en qué momento empieza cada canción de los menús: musica/ajustar.html (local, no va al repositorio).

    python tools/make_music_page.py     -> lee musica/menu/*.m4a y musica/menu/puntos.json

puntos.json, por canción: titulo, grupo, momento (s donde "engancha"; empieza 8 s antes), seguro (alta/media/baja), motivo y
opciones [[s, nombre], ...]. La página genera un texto con los ajustes para pegárselo al agente.
"""
import json
import os
import re
import subprocess

import imageio_ffmpeg
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "musica")
RATE, BARS = 8000, 480


def main():
    songs = json.load(open(os.path.join(ROOT, "menu", "puntos.json"), encoding="utf-8"))
    out = []
    for name, s in songs.items():
        path = os.path.join(ROOT, "menu", name + ".m4a")
        pcm = subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-loglevel", "error", "-i", path, "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"],
                             check=True, stdout=subprocess.PIPE).stdout
        a = np.frombuffer(pcm, np.int16).astype(float) / 32768
        rms = np.array([np.sqrt((x ** 2).mean() + 1e-12) for x in np.array_split(a, BARS)])
        level = float(np.sqrt((a ** 2).mean()))
        out.append(dict(s, id=name, dur=round(len(a) / RATE, 2), vol=round(min(1.0, 0.10 / level), 3), bars=[int(x) for x in np.round(99 * (rms / rms.max()) ** 1.3)]))
    here = os.path.dirname(os.path.abspath(__file__))
    page = open(os.path.join(here, "music_page.html"), encoding="utf-8").read()
    data = json.dumps(out, ensure_ascii=False).replace("</", "<\\/")
    page = re.sub(r"/\*DATA\*/.*?/\*FIN\*/", lambda m: data, page, flags=re.S)
    dst = os.path.join(ROOT, "ajustar.html")
    open(dst, "w", encoding="utf-8", newline="\n").write(page)
    print(dst, len(out), "canciones")


if __name__ == "__main__":
    main()
