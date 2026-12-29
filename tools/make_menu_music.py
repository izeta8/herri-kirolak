"""Prepara las canciones de los menús: musica/menu/*.m4a (o .mp3, .opus…) -> musica/menu/wii/*.adp + lista.txt

    python tools/make_menu_music.py            -> convierte las que falten o hayan cambiado
    python tools/make_menu_music.py --force    -> todas otra vez

Cada una empieza LEAD segundos antes de su "momento" (musica/menu/puntos.json; se eligen en musica/ajustar.html, que hace
tools/make_music_page.py). Con "quitar": true, esa canción no va. Quita el silencio de los extremos, las deja todas al mismo volumen y las pasa a IMA ADPCM estéreo a 32 kHz (32 KB por segundo).
Para quitar una canción del juego: borrar su fichero de musica/menu y volver a pasar esto y scripts/send-music.ps1.
Las canciones tienen derechos: musica/ no va al repositorio.
"""
import glob
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import imageio_ffmpeg

LUFS = -16.0    # volumen de todas (la de la intro está a -16,9)
PEAK = -1.0     # dBFS: tope, con limitador
FADE = 1.5      # s de fundido al final
FADE_IN = 0.4   # s de fundido al empezar, si empieza a mitad
LEAD = 8.0      # s antes del momento en que engancha (lo pidió el usuario)
BLOCK = 1024
MAX_SECONDS = 330
# Final a mano (s), si detrás de la canción hay otra cosa
END = {"zetak-xiberutikan": 190.2}  # créditos del vídeo
FF = imageio_ffmpeg.get_ffmpeg_exe()


def measure(path):
    log = subprocess.run([FF, "-hide_banner", "-nostats", "-i", path, "-map", "0:a", "-af", "silencedetect=n=-45dB:d=0.3,ebur128", "-f", "null", "-"],
                         check=True, stderr=subprocess.PIPE).stderr.decode("utf-8", "replace")
    h, m, s = re.search(r"Duration: (\d+):(\d+):([\d.]+)", log).groups()
    dur = int(h) * 3600 + int(m) * 60 + float(s)
    starts = [float(x) for x in re.findall(r"silence_start: (-?[\d.]+)", log)]
    ends = [float(x) for x in re.findall(r"silence_end: ([\d.]+)", log)]
    begin = max(0.0, ends[0] - 0.05) if starts and starts[0] <= 0.05 and ends else 0.0
    end = starts[-1] + 0.3 if starts and (len(ends) < len(starts) or ends[-1] > dur - 0.3) and starts[-1] > begin else dur
    return begin, min(end, dur), float(re.findall(r"I:\s+(-?[\d.]+) LUFS", log)[-1])


def convert(src, dst, moment):
    name = os.path.splitext(os.path.basename(src))[0]
    begin, end, lufs = measure(src)
    fade_in = 0.02
    if moment is not None and moment - LEAD > begin:
        begin, fade_in = moment - LEAD, FADE_IN
    length = min(END.get(name, end) - begin, MAX_SECONDS)
    af = (f"volume={LUFS - lufs:.2f}dB,aresample=32000:resampler=swr:filter_size=64,alimiter=limit={10 ** (PEAK / 20):.4f}:level=disabled,"
          f"afade=t=in:d={fade_in},afade=t=out:st={length - FADE:.3f}:d={FADE}")
    wav = subprocess.run([FF, "-loglevel", "error", "-ss", f"{begin:.3f}", "-i", src, "-t", f"{length:.3f}", "-map", "0:a", "-ac", "2", "-af", af,
                          "-c:a", "adpcm_ima_wav", "-block_size", str(BLOCK), "-f", "wav", "-"], check=True, stdout=subprocess.PIPE).stdout
    data = wav[wav.index(b"data") + 8:]
    data = data[:len(data) // BLOCK * BLOCK]
    with open(dst, "wb") as f:
        f.write(data)
    return f"{name}: {begin:.1f}-{begin + length:.1f} s, {LUFS - lufs:+.1f} dB, {len(data) / 1024 / 1024:.1f} MB"


def main():
    root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "musica", "menu")
    out = os.path.join(root, "wii")
    os.makedirs(out, exist_ok=True)
    songs = sorted(p for p in glob.glob(os.path.join(root, "*.*")) if os.path.isfile(p))
    if not songs:
        sys.exit("No hay canciones en musica/menu")
    points = os.path.join(root, "puntos.json")
    info = json.load(open(points, encoding="utf-8")) if os.path.exists(points) else {}
    stamp = os.path.getmtime(points) if info else 0
    songs = [p for p in songs if not p.endswith(".json") and not info.get(os.path.splitext(os.path.basename(p))[0], {}).get("quitar")]
    names, todo = [], []
    for src in songs:
        name = os.path.splitext(os.path.basename(src))[0]
        if not re.fullmatch(r"[a-z0-9-]{1,34}", name):
            sys.exit(f"{name}: el nombre solo puede llevar minúsculas sin tilde, números y guiones (34 como mucho)")
        dst = os.path.join(out, name + ".adp")
        names.append(name + ".adp")
        if "--force" in sys.argv or not os.path.exists(dst) or os.path.getmtime(dst) < max(os.path.getmtime(src), stamp):
            todo.append((src, dst, info.get(name, {}).get("momento")))
    with ThreadPoolExecutor(4) as pool:
        for line in pool.map(lambda a: convert(*a), todo):
            print(line)
    with open(os.path.join(out, "lista.txt"), "w", newline="\n") as f:
        f.write("\n".join(names) + "\n")
    print(f"{len(names)} canciones, {sum(os.path.getsize(os.path.join(out, n)) for n in names) / 1024 / 1024:.0f} MB")


if __name__ == "__main__":
    main()
