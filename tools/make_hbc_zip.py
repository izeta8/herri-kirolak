"""ZIP instalable por el Homebrew Channel: una sola carpeta con boot.dol, meta.xml e icon.png.
Uso: make_hbc_zip.py boot.dol carpeta-hbc salida.zip"""
import os
import sys
import zipfile

dol, hbc, out = sys.argv[1:4]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(dol, "herri-kirolak/boot.dol")
    for f in ("meta.xml", "icon.png"):
        z.write(os.path.join(hbc, f), "herri-kirolak/" + f)
print("OK ->", out, os.path.getsize(out))
