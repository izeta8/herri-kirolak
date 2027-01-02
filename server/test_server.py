"""Pruebas del servidor con consolas de mentira (sin Dolphin), en unos segundos: python server/test_server.py"""
import argparse
import asyncio
import logging
import os
import struct
import sys

from websockets.asyncio.client import connect

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import server as S  # noqa: E402

PORT = 8799
S.ARGS = argparse.Namespace(host="127.0.0.1", port=PORT, lag=0, jitter=0, stall=None, drop=0, away=None, code=0, points=2, check=False)
S.GRACE = 1.0
logging.basicConfig(level=logging.ERROR)


class Wii:
    async def start(self, people=1, match=0, ident=bytes(8)):
        self.ws = await connect(f"ws://127.0.0.1:{PORT}/", compression=None)
        d = struct.pack(">BH8sIB", S.C_HELLO, S.PROTO, ident, match, people)
        for k in range(people):
            d += bytes([3]) + b"ab%d" % k
        await self.ws.send(d)
        self.ident = (await self.get(S.S_WELCOME))[1:9]
        return self

    async def get(self, kind, timeout=3.0):
        while True:
            m = await asyncio.wait_for(self.ws.recv(), timeout)
            if m[0] == kind:
                return m

    async def nothing(self, kind, wait=0.4):
        try:
            await self.get(kind, wait)
        except asyncio.TimeoutError:
            return True
        return False

    async def say(self, *b):
        await self.ws.send(bytes(b))

    async def ready(self, on=True):
        await self.ws.send(struct.pack(">BIB", S.C_PING, 1, on))

    async def event(self, kind, n, player, nxt, rev=0, score=(0, 0), count=1):
        e = S.EVENT.pack(kind, rev, n, 100, player, nxt, 0, 0, *([0.0] * 12), 1, 0, 0, 0, *score, 0, 0, 0, 0, *([0] * 8))
        await self.ws.send(struct.pack(">BH", S.C_EVENT, count) + e)


def room(m):
    code, playing, doubles, rounds, level, host, me, n = struct.unpack_from(">HBBBBBBB", m, 1)
    who, at = [], 10
    for _ in range(n):
        cid, k, slot, size = struct.unpack_from(">BBBB", m, at)
        who.append((cid, k, slot))
        at += 4 + size
    return code, doubles, host, me, who


async def test_rooms():
    a, b = await Wii().start(2), await Wii().start(1)
    await a.say(S.C_CREATE)
    code, doubles, host, me, who = room(await a.get(S.S_ROOM))
    assert 1000 <= code <= 9999 and host == me and len(who) == 2
    await b.ws.send(struct.pack(">BH", S.C_JOIN, code % 9000 + 1000 if code % 9000 + 1000 != code else 1001))
    assert (await b.get(S.S_ERROR))[1] == S.E_NO_ROOM
    await b.ws.send(struct.pack(">BH", S.C_JOIN, code))
    _, doubles, host, me, who = room(await b.get(S.S_ROOM))
    assert doubles == 1 and me != host, "tres personas: binaka"
    assert sorted(w[2] // 2 for w in who) == [0, 0, 1], who  # los dos de la misma casa, juntos
    await b.say(S.C_CONFIG, 0, 3, 2)
    assert await b.nothing(S.S_ROOM), "solo el anfitrion configura"
    await b.say(S.C_START)
    assert await b.nothing(S.S_START)
    await b.say(S.C_SLOT, 0, 0)     # ocupado: se cambian
    _, _, _, me, who = room(await b.get(S.S_ROOM))
    assert (me, 0, 0) in who and len({w[2] for w in who}) == 3
    c, d = await Wii().start(1), await Wii().start(1)
    await c.ws.send(struct.pack(">BH", S.C_JOIN, code))
    await c.get(S.S_ROOM)
    await d.ws.send(struct.pack(">BH", S.C_JOIN, code))
    assert (await d.get(S.S_ERROR))[1] == S.E_FULL
    await c.ws.close()
    for _ in range(S.JOIN_TRIES + 1):
        await d.ws.send(struct.pack(">BH", S.C_JOIN, 999))
    errors = [(await d.get(S.S_ERROR))[1] for _ in range(S.JOIN_TRIES + 1)]
    assert errors[-1] == S.E_TRIES, "probar codigos a lo loco tiene limite"
    for w in (a, b, d):
        await w.ws.close()


async def pair():
    a, b = await Wii().start(), await Wii().start()
    for w in (a, b):
        await w.say(S.C_QUEUE, 0)
    ma, mb = await a.get(S.S_START), await b.get(S.S_START)
    assert ma[1:5] == mb[1:5]
    return (a, b, ma) if ma[9] == 1 else (b, a, mb)


async def test_turns():
    a, b, start = await pair()
    match = struct.unpack_from(">I", start, 1)[0]
    await a.event(S.EV_SERVE, 1, 0, 0)
    assert (await b.get(S.S_EVENT))[4] == S.EV_SERVE
    await b.event(S.EV_BALL, 2, 1, 0)   # no es su turno
    assert (await b.get(S.S_START))[5] == 2, "fuera de turno: se le manda el partido de verdad"
    await b.get(S.S_SYNCED)
    await a.event(S.EV_BALL, 2, 0, 1)
    await b.get(S.S_EVENT)
    await a.event(S.EV_BALL, 2, 0, 1, rev=1)    # el mismo golpe, mejor
    assert (await b.get(S.S_EVENT))[5] == 1
    await a.event(S.EV_BALL, 3, 0, 1)
    assert (await a.get(S.S_START))[5] == 2, "el turno ya es de la otra"
    # Se va y vuelve: le llega todo desde el ultimo tanto, con el golpe corregido y no el primero
    await b.ws.close()
    b = await Wii().start(1, match, b.ident)
    assert (await b.get(S.S_START))[5] == 1
    got = [(await b.get(S.S_EVENT)) for _ in range(2)]
    assert [(g[4], g[5]) for g in got] == [(S.EV_SERVE, 0), (S.EV_BALL, 1)]
    await b.get(S.S_SYNCED)
    await b.event(S.EV_POINT, 3, 1, 0, score=(0, 2))
    await a.get(S.S_EVENT)
    assert room(await a.get(S.S_ROOM, 6)), "al acabar, otra vez a la sala"
    for w in (a, b):
        await w.ws.close()


async def test_clock():
    a, b, _ = await pair()
    beat = [True, True]

    async def ping(w, k):
        while True:
            if beat[k]:
                await w.ready()
            await asyncio.sleep(0.1)
    tasks = [asyncio.create_task(ping(a, 0)), asyncio.create_task(ping(b, 1))]

    async def clock(running):
        while True:
            m = struct.unpack(">BIIIBB", await a.get(S.S_CLOCK, 5))
            if (m[3] == 0xFFFFFFFF) == running:
                return m
    await clock(True)
    beat[1] = False                 # la segunda se queda muda
    frozen = await clock(False)
    assert frozen[4] == 2
    assert (await a.get(S.S_OWNER, 4))[1:3] == bytes([1, 1]), "la CPU juega desde la primera"
    run = await clock(True)
    assert run[2] == frozen[3], "sigue justo donde se paro"
    beat[1] = True                  # vuelve
    assert (await a.get(S.S_GIVE, 4))[1] == 1
    await a.event(S.EV_OWNER, 0, 1, 0)
    assert (await a.get(S.S_OWNER, 4))[1:3] == bytes([1, 2])
    for t in tasks:
        t.cancel()
    for w in (a, b):
        await w.ws.close()


async def test_garbage():
    for junk in (b"", b"\x01", b"\x01\x00\x63" + bytes(20), b"\xff" * 300, "texto", bytes([1, 0, 1]) + bytes(12) + b"\x03\xff"):
        ws = await connect(f"ws://127.0.0.1:{PORT}/", compression=None)
        await ws.send(junk)
        try:
            await asyncio.wait_for(ws.recv(), 1)
        except Exception:
            pass
        await ws.close()
    for junk in (b"\x0a\x00", b"\x06", b"\x03\x01", bytes([S.C_EVENT]) * 83, bytes([200, 1])):
        w = await Wii().start()
        await w.say(S.C_CREATE)
        await w.ws.send(junk)
        await w.ws.close()
    a, b, _ = await pair()          # y sigue vivo
    nan = float("nan")
    e = S.EVENT.pack(S.EV_BALL, 0, 1, 1, 0, 1, 0, 0, nan, *([0.0] * 11), 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, *([0] * 8))
    await a.ws.send(struct.pack(">BH", S.C_EVENT, 1) + e)
    assert await b.nothing(S.S_EVENT), "un NaN no llega a nadie"
    for w in (a, b):
        await w.ws.close()


async def main():
    srv = asyncio.create_task(S.main())
    await asyncio.sleep(0.3)
    for t in (test_rooms, test_turns, test_clock, test_garbage):
        await asyncio.wait_for(t(), 25)
        print("bien:", t.__name__)
    srv.cancel()

asyncio.run(main())
