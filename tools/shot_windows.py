"""Captura a la vez las ventanas de varios procesos (scripts/online-test.ps1): python shot_windows.py salida pid pid…  -> salida.png
Usa PrintWindow: no hace falta que estén delante."""
import ctypes
import ctypes.wintypes as wt
import os
import sys

from PIL import Image

user32, gdi32 = ctypes.windll.user32, ctypes.windll.gdi32
user32.SetProcessDPIAware()
for f in (user32.GetWindowDC, gdi32.CreateCompatibleDC, gdi32.CreateCompatibleBitmap, gdi32.SelectObject):
    f.restype = ctypes.c_void_p


def windows(pid):
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def each(h, _):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(h, ctypes.byref(p))
        r = wt.RECT()
        user32.GetWindowRect(h, ctypes.byref(r))
        if p.value == pid and user32.IsWindowVisible(h) and r.right - r.left > 300:
            found.append((h, r.right - r.left, r.bottom - r.top))
        return True
    user32.EnumWindows(each, 0)
    return found


def grab(h, w, hgt):
    dc = ctypes.c_void_p(user32.GetWindowDC(wt.HWND(h)))
    mem = ctypes.c_void_p(gdi32.CreateCompatibleDC(dc))
    bmp = ctypes.c_void_p(gdi32.CreateCompatibleBitmap(dc, w, hgt))
    gdi32.SelectObject(mem, bmp)
    user32.PrintWindow(wt.HWND(h), mem, 2)
    buf = ctypes.create_string_buffer(w * hgt * 4)
    head = (ctypes.c_uint32 * 10)(40, w, 0xFFFFFFFF & -hgt, 1 | 32 << 16, 0, 0, 0, 0, 0, 0)
    gdi32.GetDIBits(mem, bmp, 0, hgt, buf, head, 0)
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mem)
    user32.ReleaseDC(wt.HWND(h), dc)
    return Image.frombuffer("RGB", (w, hgt), buf, "raw", "BGRX", 0, 1).copy()


shots = [grab(*max(ws, key=lambda w: w[1] * w[2])) for ws in (windows(int(p)) for p in sys.argv[2:]) if ws]
if shots:
    sheet = Image.new("RGB", (sum(s.width for s in shots), max(s.height for s in shots)))
    x = 0
    for s in shots:
        sheet.paste(s, (x, 0))
        x += s.width
    sheet.thumbnail((1900, 1900))
    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[1])), exist_ok=True)
    sheet.save(sys.argv[1] + ".png")
