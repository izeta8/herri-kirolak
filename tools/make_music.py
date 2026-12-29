"""Prepara la canción de la intro para la Wii: la recorta y la pasa a IMA ADPCM estéreo a 32 kHz (bloques de 1024 bytes).

    python tools/make_music.py "ruta/cancion.m4a"      -> musica/intro.adp

La canción tiene derechos: ni ella ni musica/ van al repositorio, y solo entra en el ejecutable con build.ps1 -Wii / -Music.
Los tiempos de la intro (compás y "drop") están en src/engine/tuning.h (INTRO_*), contados desde START.
"""
import os
import subprocess
import sys

import imageio_ffmpeg

START = 3.25    # s: antes es silencio y la cuenta de 4, que no es la canción
LENGTH = 95.0   # s que se guardan (32 KB por segundo)
FADE = 5.0      # s de fundido al final
BLOCK = 1024


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "musica", "intro.adp")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    af = f"afade=t=in:d=0.02,afade=t=out:st={LENGTH - FADE}:d={FADE},aresample=32000:resampler=swr:filter_size=64"
    wav = subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-loglevel", "error", "-ss", str(START), "-i", sys.argv[1], "-t", str(LENGTH),
                          "-map", "0:a", "-ac", "2", "-af", af, "-c:a", "adpcm_ima_wav", "-block_size", str(BLOCK), "-f", "wav", "-"],
                         check=True, stdout=subprocess.PIPE).stdout
    i = wav.index(b"data") + 8
    data = wav[i:]
    data = data[:len(data) // BLOCK * BLOCK]
    open(out, "wb").write(data)
    print(f"{out}: {len(data) / 1024:.0f} KB, {len(data) // BLOCK * 1017 / 32000:.1f} s")


if __name__ == "__main__":
    main()
