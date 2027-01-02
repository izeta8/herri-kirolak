"""¿Se llega al servidor del online, y cómo de bien? Ida y vuelta, picos y cortes: python tools/online_ping.py ws://dominio/ [segundos]
Habla como una consola que ha entrado y no juega."""
import asyncio
import struct
import sys
import time

from websockets.asyncio.client import connect


async def main(url, seconds):
    async with connect(url, compression=None, open_timeout=10, user_agent_header="herri-kirolak", proxy=None) as ws:
        await ws.send(struct.pack(">BH8sIB", 1, 1, bytes(8), 0, 1) + b"\x01\x00")
        hi = await asyncio.wait_for(ws.recv(), 10)
        assert hi[0] == 76, f"contesta otra cosa: {hi[:20]!r}"
        print("Conectado. Midiendo", seconds, "s…")
        times, end = [], time.monotonic() + seconds
        while time.monotonic() < end:
            t = time.perf_counter()
            await ws.send(struct.pack(">BIB", 9, 1, 0))
            while (await asyncio.wait_for(ws.recv(), 10))[0] != 68:
                pass
            times.append((time.perf_counter() - t) * 1000)
            await asyncio.sleep(0.15)     # como en un partido
        s = sorted(times)
        print(f"{len(s)} ecos: mediana {s[len(s) // 2]:.0f} ms, 95 % {s[int(len(s) * 0.95)]:.0f} ms, peor {s[-1]:.0f} ms; "
              f"atascos de más de medio segundo: {sum(x > 500 for x in s)}")

asyncio.run(main(sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 60))
