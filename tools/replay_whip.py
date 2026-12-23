"""Réplica del detector de latigazo (stepWhip de input.cpp) sobre lecturas grabadas.

Cuenta cuántos golpes fuertes (picos de MIN_PEAK g o más) dan un evento cerca de su pico y cuántos eventos salen en total.
Sirve para que echar la mano atrás no se coma el golpe de verdad. Mientras no haya latigazos de pala grabados, los
hachazos de tuning-data/ valen de aproximación (gesto amplio, con preparación).

Con --lado, además, si el lado del que viene cada golpe (whipSide) coincide con el de verdad: la pelota
(notas "# pala ... bola=") o la etiqueta de la grabación guiada (S/F derecha, B revés). Hacen falta grabaciones de pala.

Uso: python tools/replay_whip.py [--variantes] [--lado] [fichero.csv ...]
"""
import glob
import math
import re
import sys

MIN_PEAK = 5.0          # g: a partir de aquí es un golpe de verdad
NEAR_MS = (-30, 90)     # el evento tiene que salir en este margen desde que llega arriba (90 % del pico)
T = {k: float(v) for k, v in re.findall(r"constexpr float (\w+) = ([-\d.]+)f?;", open("src/engine/tuning.h", encoding="utf-8").read())}

N = int(re.search(r"int WHIP_SIDE_N = (\d+)", open("src/engine/tuning.h", encoding="utf-8").read())[1])


def load(path):
    """Lecturas (ms, ax, ay, az) del mando 0, una lista por conexión."""
    sessions, rows = [], []
    for line in open(path, encoding="utf-8"):
        if line.startswith("# conexion"):
            if rows:
                sessions.append(rows)
            rows = []
        p = line.strip().split(",")
        if line.startswith("#") or len(p) not in (11, 12) or p[0] != "0":
            continue
        try:
            r = (int(p[1]), float(p[2]), float(p[3]), float(p[4]))
        except ValueError:
            continue
        if not rows or r[0] >= rows[-1][0]:
            rows.append(r)
    if rows:
        sessions.append(rows)
    return sessions


def whips(rows, cooldown, rearm_g, plateau):
    state, timer, peak, still, top, last, out = 0, 0.0, 0.0, 0.0, 0.0, None, []
    for t, x, y, z, *_ in rows:
        m = (x * x + y * y + z * z) ** 0.5
        dt = 0.01 if last is None else min(0.05, (t - last) / 1000)
        last = t
        if state == 0:
            if m > T["WHIP_START_G"]:
                state, timer, peak, top, still = 1, 0.0, m, m, 0.0
        elif state == 1:
            timer += dt
            peak = max(peak, m)
            still += dt
            if m > top + T.get("WHIP_RISE_G", 0.3):
                top, still = m, 0.0
            if (peak >= T["WHIP_MIN_G"] and (m < T["PEAK_DROP"] * peak or still >= plateau)) or m < T["SWING_END_G"] or timer > T["SWING_MAX_TIME"]:
                if peak >= T["WHIP_MIN_G"]:
                    out.append((t, peak))
                state, timer = 2, cooldown
        else:
            timer -= dt
            if timer <= 0 and m < rearm_g:
                state = 0
    return out


def peaks(rows):
    """Momentos en que cada golpe llega arriba. Sin las lecturas congeladas (mando desconectado: el mismo valor seguido)."""
    ms = [(r[0], (r[1] ** 2 + r[2] ** 2 + r[3] ** 2) ** 0.5) for r in rows]
    live = [i for i in range(5, len(ms)) if len({r[1:] for r in rows[i - 5 : i + 1]}) > 2]
    found = []
    for i in sorted(live, key=lambda i: -ms[i][1]):
        t, m = ms[i]
        if m < MIN_PEAK:
            break
        if all(abs(t - q) > 500 for q, _ in found):
            found.append((t, next(a for a, v in ms if t - 200 <= a and v >= 0.9 * m)))
    return [top for _, top in found]


def sides(path):
    """(bien, mal, en duda) del lado: golpes de partida ("# pala ... bola=", el signo dice a qué lado estaba la pelota) y
    grabación guiada (etiquetas S/F de derecha, B de revés; un golpe por gesto)."""
    rows, truth, prev = [], [], ""
    for line in open(path, encoding="utf-8"):
        m = re.match(r"# pala .*bola=(\S+)", line)
        if m and abs(float(m[1])) > T["SIDE_NEUTRAL"]:
            truth.append((len(rows), 1 if float(m[1]) > 0 else -1))
        p = line.strip().split(",")
        if line.startswith("#") or len(p) not in (11, 12) or p[0] != "0":
            continue
        label = p[11] if len(p) == 12 else ""
        if prev in ("S", "F", "B") and label != prev:
            truth.append((len(rows), -1 if prev == "B" else 1))
        prev = label
        rows.append((int(p[1]), float(p[2]), float(p[3]), float(p[4])))
    grav, push, mags = 0.0, [], []
    for i, (t, x, y, z) in enumerate(rows):
        dt = 0.01 if i == 0 else max(0.001, min(0.05, (t - rows[i - 1][0]) / 1000))
        m = math.sqrt(x * x + y * y + z * z)
        push.append(x - grav)
        mags.append(m)
        if abs(m - 1) < 0.3:
            grav = x + (grav - x) * math.exp(-10 * dt)
    ok = bad = unsure = 0
    for end, side in truth:
        near = range(max(0, end - 60), end)
        first = top = max(near, key=lambda i: mags[i]) if near else 0
        if not near or mags[first] < T["WHIP_MIN_G"]:
            continue
        while first > 0 and mags[first - 1] > T["WHIP_START_G"]:
            first -= 1
        mean = sum(push[first : first + N]) / N
        if mean < 0 and max(push[first : top + 1]) > T["WHIP_SIDE_BACK_G"]:
            mean = 0  # la mano echándose atrás: no está claro
        total = mean * side
        ok, bad, unsure = ok + (total >= T["WHIP_SIDE_G"]), bad + (total <= -T["WHIP_SIDE_G"]), unsure + (abs(total) < T["WHIP_SIDE_G"])
    return ok, bad, unsure


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    files = args or sorted(glob.glob("tuning-data/*.csv"))
    variants = {"tuning.h": (T["WHIP_COOLDOWN"], T.get("WHIP_REARM_G", T["SWING_END_G"]), T.get("WHIP_PLATEAU", 9.0))}
    if "--variantes" in sys.argv:
        for cd in (0.08, 0.12):
            for g in (1.4, 2.2):
                for flat in (9.0, 0.03, 0.04, 0.05):
                    variants[f"cd {cd} g {g} plano {flat}"] = (cd, g, flat)
    for name, v in variants.items():
        total = hit = events = 0
        parts, lags = [], []
        for f in files:
            n = h = 0
            for rows in load(f):
                w, p = whips(rows, *v), peaks(rows)
                n += len(p)
                events += len(w)
                for t in p:
                    near = [a - t for a, _ in w if NEAR_MS[0] <= a - t <= NEAR_MS[1]]
                    h += bool(near)
                    lags += [min((a - t for a, _ in w if -60 <= a - t <= 250), key=abs, default=None)]
            parts.append(f"{h}/{n}")
            total += n
            hit += h
        lags = sorted(x for x in lags if x is not None)
        print(f"{name:24} golpes {hit}/{total}  eventos {events}  retraso medio {sum(lags) / len(lags):.0f} ms  por fichero {' '.join(parts)}")


main()
if "--lado" in sys.argv:
    for f in [a for a in sys.argv[1:] if not a.startswith("--")] or sorted(glob.glob("tuning-data/pala/*.csv")):
        print(f"{f}: lado bien {sides(f)[0]}, mal {sides(f)[1]}, en duda {sides(f)[2]}")
