#!/usr/bin/env python3
"""Servidor del online de Herri Kirolak: salas con código, matchmaking, reloj común y orden de las jugadas.

No simula el partido. En cada momento manda UNA consola (la dueña del jugador al que le toca, el «turno»); el servidor solo
acepta jugadas suyas, las numera y las reparte a todos en el mismo orden. Diseño: docs/ONLINE.md.

    python server.py [--host 127.0.0.1] [--port 8765]
Pruebas (red mala simulada, ms y s):
    python server.py --lag 80 --jitter 30 --stall 20:1.5 --drop 45 --check
"""
import argparse
import asyncio
import collections
import logging
import random
import secrets
import struct
import time

from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

PROTO = 1
TICKS = 240             # pasos de la pelota por segundo (SUBSTEP de ball.cpp)
UNIT = 10000            # el reloj va en décimas de ms
MAX_MSG = 2048
MAX_CLIENTS = 400
MSGS_PER_S = 200        # por consola
JOIN_TRIES = 8          # códigos fallados por minuto y consola

QUIET = 0.6             # s sin noticias de una consola: se para el partido
FREEZE_LEAD = 0.25      # s: se para un poco después, a la vez en todas las pantallas
GRACE = 15.0            # s de espera antes de que la CPU ocupe su sitio
LOAD_GRACE = 40.0       # …mientras carga el partido
PAUSE_BUDGET = 60.0     # s de espera en total por consola y partido; después, solo GRACE_SHORT
GRACE_SHORT = 3.0
EMPTY_ROOM = 60.0       # s sin nadie conectado: se borra

# Consola -> servidor
C_HELLO, C_CREATE, C_JOIN, C_QUEUE, C_LEAVE, C_SLOT, C_CONFIG, C_START, C_PING, C_EVENT, C_RELAY, C_DIGEST = range(1, 13)
# Servidor -> consola
S_ERROR, S_ROOM, S_START, S_PONG, S_EVENT, S_RELAY, S_CLOCK, S_OWNER, S_SYNCED, S_QUEUE, S_GIVE, S_WELCOME = range(65, 77)
E_VERSION, E_NO_ROOM, E_FULL, E_BUSY, E_TRIES = range(1, 6)

# Jugada (struct Event de src/game/online.h, big-endian)
EVENT = struct.Struct(">BBHIBBBB3f3fffffffbBBB2BBBHH4B4B")
EV_SERVE, EV_BALL, EV_POINT, EV_CLAIM, EV_OWNER = range(1, 6)
POINTS = (10, 15, 22)
NOBODY = 255

log = logging.getLogger("herri")


def wall():
    return int(time.monotonic() * UNIT) & 0xFFFFFFFF


class Client:
    def __init__(self, ws, ident, players):
        self.ws, self.ident, self.players = ws, ident, players
        self.room = None
        self.cid = 0
        self.slots = [NOBODY] * len(players)
        self.heard = time.monotonic()
        self.ready = False
        self.paused_total = 0.0
        self.queue = None           # (doubles, desde)
        self.out = asyncio.Queue()
        self.tries = collections.deque()

    @property
    def online(self):
        return self.ws is not None

    def send(self, data):
        if self.ws is not None:
            self.out.put_nowait(data)


class Match:
    def __init__(self, room):
        self.id = random.randrange(1, 2**32)
        self.room = room
        self.born = time.monotonic()
        self.doubles, self.rounds, self.level = room.doubles, room.rounds, room.level
        self.n_slots = 4 if self.doubles else 2
        self.owner = [NOBODY] * 4       # quién lo lleva ahora
        self.home = [NOBODY] * 4        # de quién es (NOBODY = CPU)
        self.blob = [b""] * 4
        for c in room.clients:
            for k, s in enumerate(c.slots):
                if s < self.n_slots:
                    self.owner[s] = self.home[s] = c.cid
                    self.blob[s] = c.players[k]
            c.ready = False
            c.paused_total = 0.0
        for s in range(self.n_slots):
            if self.owner[s] == NOBODY:
                self.owner[s] = room.host.cid
        # Reloj del partido: M = min(cap, max(floor, pared - base)). Empieza parado en 0 hasta que carguen todos
        self.base, self.floor, self.cap = 0, 0, 0
        self.frozen = True
        self.frozen_at = time.monotonic()
        self.loading = True
        self.why = 0
        self.log = []                   # jugadas desde el último tanto: (cid, contador, bytes)
        self.n = 0
        self.token = 0                  # hueco al que le toca
        self.last_ball = None           # (n, cid) de la última pelota, para poder corregirla
        self.ended = None
        self.check = Check() if ARGS.check else None

    def now(self):
        m = (wall() - self.base) & 0xFFFFFFFF
        if m > 0x7FFFFFFF:
            m = 0
        m = max(self.floor, m)
        return min(self.cap, m) if self.frozen else m

    def clock_msg(self):
        cap = self.cap if self.frozen else 0xFFFFFFFF
        left = 0
        if self.frozen and self.why:
            left = max(0, int(self.grace_left() + 0.99))
        return struct.pack(">BIIIBB", S_CLOCK, self.base, self.floor, cap, self.why, min(left, 255))

    def waiting_for(self):
        now = time.monotonic()
        # Solo cuenta quien aún lleva a alguien: si ya le sustituye la CPU, el partido sigue sin él
        return [c for c in self.room.clients
                if c.cid in self.owner and (not c.online or not c.ready or now - c.heard > QUIET)]

    def grace_left(self):
        full = LOAD_GRACE if self.loading else GRACE
        spent = time.monotonic() - self.frozen_at
        late = [c for c in self.waiting_for()]
        if late and not self.loading and max(c.paused_total for c in late) > PAUSE_BUDGET:
            full = GRACE_SHORT
        return full - spent

    def start_msg(self, c, resume):
        d = struct.pack(">BIBBBBBB", S_START, self.id, resume, self.doubles, self.rounds, self.level, c.cid, self.n_slots)
        for s in range(4):
            b = self.blob[s]
            d += struct.pack(">BBB", self.owner[s], self.home[s], len(b)) + b
        return d

    def send_all(self, c, resume):
        """Todo lo que necesita una consola para reconstruir el partido desde el último tanto."""
        c.send(self.start_msg(c, resume))
        c.send(self.clock_msg())
        for cid, count, ev in self.log:
            c.send(struct.pack(">BBH", S_EVENT, cid, count) + ev)
        c.send(bytes([S_SYNCED]))

    def broadcast(self, data):
        for c in self.room.clients:
            c.send(data)

    def event(self, c, count, raw):
        ev = EVENT.unpack(raw)
        kind, rev, n, player, nxt = ev[0], ev[1], ev[2], ev[4], ev[5]
        if self.ended or not all(abs(v) < 1e4 for v in ev[8:20]):  # (también descarta NaN)
            return self.reject(c)
        if kind == EV_OWNER:
            # Devolver un jugador a su consola: lo hace quien lo lleva ahora, entre tantos
            if player >= self.n_slots or self.owner[player] != c.cid or self.home[player] in (NOBODY, c.cid):
                return                  # ya devuelto: el aviso se ha cruzado
            self.give(player, self.home[player])
            return
        again = kind == EV_BALL and self.last_ball == (n, c.cid) and n == self.n
        mine = self.owner[self.token] == c.cid and n == self.n + 1
        if not (again or mine) or nxt >= self.n_slots or player >= self.n_slots or kind not in (EV_SERVE, EV_BALL, EV_POINT, EV_CLAIM):
            return self.reject(c)
        self.n, self.token = n, nxt
        self.last_ball = (n, c.cid) if kind == EV_BALL else None
        if kind == EV_POINT or again:
            if kind == EV_POINT:
                self.log = []           # cada tanto lleva el marcador entero: lo anterior sobra
            else:
                self.log = [e for e in self.log if not (struct.unpack_from(">H", e[2], 2)[0] == n and e[2][0] == EV_BALL)]
        self.log.append((c.cid, count, raw))
        self.broadcast(struct.pack(">BBH", S_EVENT, c.cid, count) + raw)
        if self.check:
            self.check.event(c.cid, ev, self.now())
        if kind == EV_POINT:
            score = ev[24:26]
            if max(score) >= (ARGS.points or POINTS[self.rounds - 1]):
                self.ended = time.monotonic()
                log.info("partido %08x acabado %d-%d", self.id, *score)

    def reject(self, c):
        log.warning("partido %08x: jugada fuera de turno de la consola %d", self.id, c.cid)
        if self.check:
            self.check.rejected += 1
        self.send_all(c, 2)

    def give(self, slot, cid):
        self.owner[slot] = cid
        log.info("partido %08x: el hueco %d lo lleva la consola %d%s", self.id, slot, cid, "" if cid == self.home[slot] else " (CPU)")
        self.broadcast(struct.pack(">BBB", S_OWNER, slot, cid))

    def tick(self):
        """Cada 50 ms: parar, seguir o poner a la CPU."""
        if self.ended:
            return
        now = time.monotonic()
        if self.check and now - self.check.told > 10:
            self.check.report()
        late = self.waiting_for()
        if not self.frozen:
            if late:
                self.why = late[0].cid
                self.cap = self.now() + int(FREEZE_LEAD * UNIT)
                self.frozen, self.frozen_at = True, now
                log.info("partido %08x parado: falta la consola %s", self.id, [c.cid for c in late])
                self.broadcast(self.clock_msg())
        else:
            for c in late:
                c.paused_total += 0.05
            if late and self.grace_left() <= 0:
                here = [c for c in self.room.clients if c not in late]
                if not here:
                    return              # no queda nadie: la sala caduca sola
                for s in range(self.n_slots):
                    if any(self.owner[s] == c.cid for c in late):
                        self.give(s, here[0].cid)
                log.info("partido %08x: la CPU sustituye a %s", self.id, [c.cid for c in late])
                late = []
            if not late:
                # Todos a la vez desde el mismo instante, con un momento para colocarse si la espera ha sido larga
                pause = 1.5 if now - self.frozen_at > 2 and not self.loading else 0.5
                self.floor = self.cap
                self.base = (wall() + int(pause * UNIT) - self.floor) & 0xFFFFFFFF
                self.frozen = self.loading = False
                self.why = 0
                self.broadcast(self.clock_msg())
            elif int(now * 20) % 10 == 0:
                self.why = late[0].cid
                self.broadcast(self.clock_msg())
        # Ha vuelto alguien sustituido: se le pide a quien lleva a los suyos que se los devuelva
        for s in range(self.n_slots):
            if self.owner[s] != self.home[s] != NOBODY and int(now * 20) % 10 == 0:
                back = next((c for c in self.room.clients if c.cid == self.home[s]), None)
                if back and back.online and back.ready and now - back.heard < QUIET:
                    holder = next((c for c in self.room.clients if c.cid == self.owner[s]), None)
                    if holder:
                        holder.send(struct.pack(">BB", S_GIVE, s))


class Check:
    """--check: compara lo que ve cada consola (posición exacta de la pelota en los mismos instantes)."""

    def __init__(self):
        self.seen = {}
        self.claims = 0
        self.same = self.diff = self.rejected = self.judge_ok = self.judge_bad = 0
        self.points = {}
        self.judged = []
        self.late = []
        self.slip = {}                  # consola -> [mínimo, máximo] de cuánto va su pantalla por detrás del reloj (s)
        self.score, self.score_at = (0, 0), 0.0
        self.score_ok = self.score_bad = 0
        self.told = time.monotonic()

    def event(self, cid, ev, now):
        if ev[0] == EV_BALL:
            self.late.append(now / UNIT - ev[3] / TICKS)
        if ev[0] == EV_CLAIM:
            self.claims += 1
        if ev[0] == EV_POINT:
            self.points[ev[2]] = (ev[7], ev[23])
            self.score, self.score_at = tuple(ev[24:26]), max(now / UNIT, ev[3] / TICKS)

    def digest(self, cid, raw, now):
        kind, rev, n, tick = struct.unpack_from(">BBHI", raw)
        if kind == 2:                   # por qué instante va su pantalla, y con qué marcador
            slip = now / UNIT - tick / TICKS
            low, high = self.slip.get(cid, (slip, slip))
            self.slip[cid] = min(low, slip), max(high, slip)
            if abs(slip) > 0.7:
                log.error("¡DESFASE! la consola %d va %+.1f s", cid, -slip)
            if now / UNIT - self.score_at > 1:
                if (rev, n) == self.score:
                    self.score_ok += 1
                else:
                    self.score_bad += 1
                    log.error("¡MARCADOR DISTINTO! consola %d: %s / %s", cid, (rev, n), self.score)
            return
        if kind == 1:                   # cómo habría juzgado la jugada una consola que no manda
            self.judged.append((n + 1, rev, raw[8]))
            return
        key, val = (n, rev, tick), raw[8:32]
        if key in self.seen and self.seen[key][0] != cid:
            if self.seen[key][1] == val:
                self.same += 1
            else:
                self.diff += 1
                log.error("¡DISTINTO! jugada %d paso %d: %s / %s", n, tick, struct.unpack(">6f", self.seen[key][1]), struct.unpack(">6f", val))
        self.seen[key] = (cid, val)

    def report(self):
        self.told = time.monotonic()
        ok = bad = 0
        for n, why, loser in self.judged:
            if n in self.points:
                if self.points[n] == (why, loser):
                    ok += 1
                else:
                    bad += 1
                    log.error("¡TANTO DISTINTO! jugada %d: %s / %s", n, (why, loser), self.points[n])
        late = sorted(self.late)
        mid = late[len(late) // 2] * 1000 if late else 0
        log.info("COMPROBACION pelota igual=%d distinta=%d | tantos juzgados igual=%d distinto=%d | aviso del golpe al servidor: mediana %+.0f ms, peor %+.0f ms | marcador igual=%d distinto=%d | retraso de cada pantalla (ms): %s | nirea=%d | rechazadas=%d",
                 self.same, self.diff, ok, bad, mid, late[-1] * 1000 if late else 0, self.score_ok, self.score_bad,
                 ", ".join("%d: %.0f a %.0f" % (c, a * 1000, b * 1000) for c, (a, b) in sorted(self.slip.items())), self.claims, self.rejected)


class Room:
    def __init__(self, server, code, public=False):
        self.server, self.code, self.public = server, code, public
        self.clients = []
        self.next_cid = 1
        self.doubles, self.rounds, self.level = 0, 1, 1
        self.match = None
        self.empty_since = None

    @property
    def host(self):
        return next((c for c in self.clients if c.online), self.clients[0])

    def n_slots(self):
        return 4 if self.doubles else 2

    def people(self):
        return sum(len(c.players) for c in self.clients)

    def add(self, c):
        if self.people() + len(c.players) > 4 or len(self.clients) >= 4:
            return False
        c.room, c.cid = self, self.next_cid
        self.next_cid = self.next_cid % 250 + 1
        c.queue = None
        c.slots = [NOBODY] * len(c.players)
        self.clients.append(c)
        if self.people() > 2:
            self.doubles = 1
        self.fix_slots()
        return True

    def fix_slots(self):
        """Cada persona en un hueco. Una consola entera, en el mismo equipo si cabe."""
        taken = set()
        for c in self.clients:
            for k, s in enumerate(c.slots):
                if s >= self.n_slots() or s in taken:
                    c.slots[k] = NOBODY
                else:
                    taken.add(s)
        for c in self.clients:
            for k in range(len(c.slots)):
                if c.slots[k] != NOBODY:
                    continue
                free = [s for s in range(self.n_slots()) if s not in taken]
                if self.doubles:
                    teams = [0, 0]
                    for o in self.clients:
                        for s in o.slots:
                            if s != NOBODY:
                                teams[s // 2] += 1
                    mine = [s // 2 for s in c.slots if s != NOBODY]
                    free.sort(key=lambda s: (0 if s // 2 in mine else 1, teams[s // 2] if not mine else 0, s))
                c.slots[k] = free[0]
                taken.add(free[0])

    def announce(self):
        for c in self.clients:
            d = struct.pack(">BHBBBBBBB", S_ROOM, 0 if self.public else self.code, 1 if self.match else 0, self.doubles,
                            self.rounds, self.level, self.host.cid, c.cid, self.people())
            for o in self.clients:
                for k, blob in enumerate(o.players):
                    d += struct.pack(">BBBB", o.cid, k, o.slots[k], len(blob)) + blob
            c.send(d)

    def start(self):
        if self.match or len([c for c in self.clients if c.online]) < 2:
            return
        for c in list(self.clients):
            if not c.online:
                self.clients.remove(c)
        self.fix_slots()
        self.match = Match(self)
        log.info("partido %08x: %s, huecos %s", self.match.id, "binaka" if self.doubles else "banaka", self.match.owner[:self.match.n_slots])
        for c in self.clients:
            self.match.send_all(c, 0)

    def leave(self, c):
        if c not in self.clients:
            return
        m = self.match
        self.clients.remove(c)
        c.room = None
        if m and not m.ended and self.clients:
            # Se va a propósito: la CPU, al momento
            heir = self.host.cid
            for s in range(m.n_slots):
                if m.home[s] == c.cid:
                    m.home[s] = NOBODY
                if m.owner[s] == c.cid:
                    m.give(s, heir)
        if self.clients and not m:
            self.fix_slots()
            self.announce()

    def tick(self):
        now = time.monotonic()
        if self.match:
            self.match.tick()
            if self.match.ended and now - self.match.ended > 3:
                if self.match.check:
                    self.match.check.report()
                self.match = None
                for c in list(self.clients):
                    if not c.online:
                        self.clients.remove(c)
                        c.room = None
                if self.clients:
                    self.announce()
        elif any(not c.online and now - c.heard > 10 for c in self.clients):
            for c in [c for c in self.clients if not c.online]:
                self.leave(c)
        if any(c.online for c in self.clients):
            self.empty_since = None
        elif self.empty_since is None:
            self.empty_since = now


class Server:
    def __init__(self):
        self.rooms = {}
        self.clients = {}

    def new_room(self, public=False):
        free = [k for k in range(1000, 10000) if k not in self.rooms]
        code = ARGS.code if ARGS.code in free and not public else random.SystemRandom().choice(free)
        self.rooms[code] = r = Room(self, code, public)
        return r

    def matchmake(self):
        """Junta grupos (consolas con 1-3 personas) hasta sumar 2 en banaka o 4 en binaka; el que más espera, primero."""
        for doubles in (0, 1):
            want = 4 if doubles else 2
            wait = sorted((c for c in self.clients.values() if c.queue and c.queue[0] == doubles and c.online), key=lambda c: c.queue[1])
            while wait:
                group = self.pick(wait, want)
                if not group:
                    break
                r = self.new_room(public=True)
                r.doubles = doubles
                for c in sorted(group, key=lambda c: -len(c.players)):   # los grupos grandes eligen hueco antes: juntos
                    r.add(c)
                    wait.remove(c)
                r.announce()
                r.start()

    @staticmethod
    def pick(wait, want):
        def go(k, left):
            if left == 0:
                return []
            for j in range(k, len(wait)):
                if len(wait[j].players) <= left:
                    rest = go(j + 1, left - len(wait[j].players))
                    if rest is not None:
                        return [wait[j]] + rest
            return None
        for first in range(len(wait)):      # si el primero no encaja con nadie, que no bloquee a los demás
            if len(wait[first].players) < want:
                rest = go(first + 1, want - len(wait[first].players))
                if rest:
                    return [wait[first]] + rest
        return None

    async def loop(self):
        while True:
            await asyncio.sleep(0.05)
            try:
                now = time.monotonic()
                for code, r in list(self.rooms.items()):
                    r.tick()
                    if not r.clients or (r.empty_since and now - r.empty_since > EMPTY_ROOM):
                        if r.match and r.match.check:
                            r.match.check.report()
                        for c in r.clients:
                            c.room = None
                        del self.rooms[code]
                for ident, c in list(self.clients.items()):
                    if not c.online and not c.room:
                        del self.clients[ident]
                self.matchmake()
            except Exception:
                log.exception("fallo en el bucle")

    # --- una conexión ---
    async def handle(self, ws):
        c = None
        link = Link()
        sender = None
        try:
            raw = await asyncio.wait_for(ws.recv(), 10)
            if away(self.clients.get(raw[3:11])):
                return
            c = self.hello(ws, raw)
            if c is None:
                await ws.send(bytes([S_ERROR, E_VERSION]))
                return
            sender = asyncio.create_task(self.sender(ws, c, c.out, link))
            budget, stamp = MSGS_PER_S, time.monotonic()
            inbox = asyncio.Queue()

            async def reader():
                try:
                    async for raw in ws:
                        inbox.put_nowait((link.when(0), raw))
                finally:
                    inbox.put_nowait((0, None))
            task = asyncio.create_task(reader())
            try:
                while True:
                    at, raw = await inbox.get()
                    if raw is None or c.ws is not ws:
                        break
                    if at > time.monotonic():
                        await asyncio.sleep(at - time.monotonic())
                    now = time.monotonic()
                    budget = min(MSGS_PER_S, budget + (now - stamp) * MSGS_PER_S) - 1
                    stamp = now
                    if budget < 0 or not isinstance(raw, bytes) or not raw:
                        log.warning("consola cortada por exceso de mensajes o mensaje raro")
                        break
                    if away(c):
                        log.info("(prueba) la consola %d se queda sin red", c.cid)
                        break
                    if link.cut():
                        log.info("(prueba) corte de conexión")
                        break
                    c.heard = now
                    try:
                        self.message(c, raw)
                    except (struct.error, IndexError, ValueError) as e:
                        log.warning("mensaje mal hecho: %r", e)
                        break
            finally:
                task.cancel()
        except (ConnectionClosed, asyncio.TimeoutError, struct.error, IndexError):
            pass
        finally:
            if sender:
                sender.cancel()
            if c and c.ws is ws:
                c.ws, c.ready, c.queue = None, False, None
            await ws.close()

    async def sender(self, ws, c, out, link):
        hold = asyncio.Queue()

        async def stamp():
            while True:
                d = await out.get()
                hold.put_nowait((link.when(1), d))
        t = asyncio.create_task(stamp())
        try:
            while True:
                at, d = await hold.get()
                if at > time.monotonic():
                    await asyncio.sleep(at - time.monotonic())
                await ws.send(d)
        except ConnectionClosed:
            pass
        finally:
            t.cancel()

    def hello(self, ws, raw):
        if not isinstance(raw, bytes) or raw[0] != C_HELLO:
            return None
        proto, ident, match_id, n = struct.unpack_from(">H8sIB", raw, 1)
        if proto != PROTO or not 1 <= n <= 3 or len(self.clients) >= MAX_CLIENTS:
            return None
        players, at = [], 16
        for _ in range(n):
            size = raw[at]
            players.append(raw[at + 1:at + 1 + size])
            at += 1 + size
        if at != len(raw):
            return None
        old = self.clients.get(ident)
        if old and old.room and old.room.match and old.room.match.id == match_id and match_id:
            # Vuelve a un partido en marcha: la conexión anterior, si sigue abierta, ya no vale
            old.ws, old.out, old.heard, old.ready = ws, asyncio.Queue(), time.monotonic(), False
            log.info("vuelve la consola %d al partido %08x", old.cid, match_id)
            old.send(bytes([S_WELCOME]) + old.ident)
            old.room.match.send_all(old, 1)
            return old
        if old:
            old.ws = None
            if old.room:
                old.room.leave(old)
        # La identidad la reparte el servidor, al azar: con ella se vuelve a un partido, así que nadie debe poder adivinarla
        ident = secrets.token_bytes(8)
        c = Client(ws, ident, players)
        self.clients[ident] = c
        c.send(bytes([S_WELCOME]) + ident)
        if match_id:
            c.send(bytes([S_ERROR, E_NO_ROOM]))
        return c

    def message(self, c, raw):
        t, room = raw[0], c.room
        match = room.match if room else None
        if t == C_PING:
            stamp, ready = struct.unpack_from(">IB", raw, 1)
            c.ready = bool(ready)
            c.send(struct.pack(">BII", S_PONG, stamp, wall()))
        elif t == C_EVENT and match:
            count, = struct.unpack_from(">H", raw, 1)
            if len(raw) != 3 + EVENT.size:
                raise ValueError("jugada")
            match.event(c, count, raw[3:])
        elif t == C_RELAY and match and len(raw) <= 128:
            d = bytes([S_RELAY, c.cid]) + raw[1:]
            for o in room.clients:
                if o is not c:
                    o.send(d)
        elif t == C_DIGEST and match and match.check:
            match.check.digest(c.cid, raw[1:], match.now())
        elif t == C_CREATE and not room:
            self.new_room().add(c)
            c.room.announce()
        elif t == C_JOIN and not room:
            now = time.monotonic()
            while c.tries and now - c.tries[0] > 60:
                c.tries.popleft()
            if len(c.tries) >= JOIN_TRIES:
                return c.send(bytes([S_ERROR, E_TRIES]))
            r = self.rooms.get(struct.unpack_from(">H", raw, 1)[0])
            if not r or r.public:
                c.tries.append(now)
                return c.send(bytes([S_ERROR, E_NO_ROOM]))
            if r.match:
                return c.send(bytes([S_ERROR, E_BUSY]))
            if not r.add(c):
                return c.send(bytes([S_ERROR, E_FULL]))
            r.announce()
        elif t == C_QUEUE and not room:
            c.queue = (1 if raw[1] or len(c.players) > 1 else 0, time.monotonic())
            c.send(bytes([S_QUEUE, c.queue[0]]))
        elif t == C_LEAVE:
            c.queue = None
            if room:
                room.leave(c)
            c.send(bytes([S_WELCOME]) + c.ident)  # desde aquí, lo que le llegue ya no es de esa sala
        elif t == C_SLOT and room and not match:
            k, s = raw[1], raw[2]
            if k < len(c.slots) and s < room.n_slots() and s != c.slots[k]:
                for o in room.clients:      # ocupado: se cambian el sitio
                    for j, os in enumerate(o.slots):
                        if os == s:
                            o.slots[j] = c.slots[k]
                c.slots[k] = s
                room.announce()
        elif t == C_CONFIG and room and not match and c is room.host:
            room.doubles = 1 if raw[1] or room.people() > 2 else 0
            room.rounds = min(3, max(1, raw[2]))
            room.level = min(2, raw[3])
            room.fix_slots()
            room.announce()
        elif t == C_START and room and not match and c is room.host:
            room.start()


def away(c):
    """--away desde:duración: la segunda consola se queda sin red ese rato (s desde que empezó el partido)."""
    if not ARGS.away or not c or c.cid != 2 or not c.room or not c.room.match:
        return False
    t = time.monotonic() - c.room.match.born
    return ARGS.away[0] <= t < sum(ARGS.away)


class Link:
    """Red de mentira para las pruebas: retraso, variación, atascos y cortes. Sin opciones no hace nada."""

    def __init__(self):
        self.last = [0.0, 0.0]
        self.born = time.monotonic()
        self.shift = random.random()
        self.life = ARGS.drop * random.uniform(0.6, 1.4) if ARGS.drop else 0

    def when(self, way):
        now = time.monotonic()
        t = now + (ARGS.lag / 2 + random.random() * ARGS.jitter) / 1000
        if ARGS.stall:
            every, size = ARGS.stall
            phase = (now / every + self.shift) % 1 * every
            if phase < size:
                t = max(t, now + size - phase)
        self.last[way] = t = max(t, self.last[way])   # como TCP: llegan en orden
        return t

    def cut(self):
        return self.life and time.monotonic() - self.born > self.life


async def main():
    srv = Server()
    async with serve(srv.handle, ARGS.host, ARGS.port, max_size=MAX_MSG, compression=None, ping_interval=None):
        log.info("escuchando en %s:%d", ARGS.host, ARGS.port)
        await srv.loop()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=8765)
    p.add_argument("--lag", type=float, default=0, help="prueba: ms de ida y vuelta")
    p.add_argument("--jitter", type=float, default=0, help="prueba: ms de variación por mensaje")
    p.add_argument("--stall", type=lambda s: tuple(float(x) for x in s.split(":")), default=None, help="prueba: cada:duración en s")
    p.add_argument("--away", type=lambda s: tuple(float(x) for x in s.split(":")), default=None, help="prueba: desde:duración en s sin red, la 2.ª consola")
    p.add_argument("--drop", type=float, default=0, help="prueba: corta la conexión cada tantos s")
    p.add_argument("--code", type=int, default=0, help="prueba: código de la sala")
    p.add_argument("--points", type=int, default=0, help="prueba: partidos a tantos tantos")
    p.add_argument("--check", action="store_true", help="compara lo que ve cada consola")
    ARGS = p.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
