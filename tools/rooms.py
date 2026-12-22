#!/usr/bin/env python3
"""The room service (rooms/worker.js) on this computer, in Cloudflare's workerd: no account, nothing leaves the machine.

  python3 tools/rooms.py serve [--port 8787] [--servers "stun:..."]   for the game: /roomserver ws://127.0.0.1:8787
  python3 tools/rooms.py test                    the service's own test: rooms, messages, leader, removal, lost connections, limits

The program: python3 -I tools/fetch_portable_toolchain.py --rooms   (Linux)
How to put it on Cloudflare: rooms/README.md."""
import argparse
import asyncio
import base64
import concurrent.futures
import contextlib
import os
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc


def command(port, store):
    if not tc.installed("workerd"):
        sys.exit("rooms: python3 -I tools/fetch_portable_toolchain.py --rooms")
    return [str(tc.DEST / "workerd/bin/workerd"), "serve", str(ROOT / "rooms/local.capnp"), f"--socket-addr=http=127.0.0.1:{port}",
            f"--directory-path=store={store}"]


def start(port, servers="", attempts=100000, misses=100000, grace=45, log=subprocess.DEVNULL, store=None):
    """Runs it until .kill(); returns when it answers. store: of an earlier one, whose rooms it then has."""
    env = {"PATH": os.environ["PATH"], "SERVERS": servers, "ATTEMPTS": str(attempts), "MISSES": str(misses), "GRACE": str(grace)}
    store = store or tempfile.TemporaryDirectory(prefix="lr2rooms")  # goes with this program
    p = subprocess.Popen(command(port, store.name), env=env, stdout=log, stderr=subprocess.STDOUT)
    for _ in range(100):
        with contextlib.suppress(OSError):
            socket.create_connection(("127.0.0.1", port), 1).close()
            p.store = store
            return p
        if p.poll() is not None:
            break
        time.sleep(0.1)
    p.kill()
    sys.exit("rooms: workerd does not start")


class Player:
    """A WebSocket client, just enough for the test."""

    async def open(self, port, path):
        self.r, self.w = await asyncio.open_connection("127.0.0.1", port)
        key = base64.b64encode(os.urandom(16)).decode()
        self.w.write(f"GET {path} HTTP/1.1\r\nHost: localhost\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                     f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
        head = await self.r.readuntil(b"\r\n\r\n")
        assert b" 101 " in head.split(b"\r\n")[0], head
        return self

    def frame(self, op, data):
        mask = os.urandom(4)
        n = len(data)
        size = bytes([0x80 | n]) if n < 126 else b"\xfe" + struct.pack(">H", n)
        self.w.write(bytes([0x80 | op]) + size + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def say(self, text):
        self.frame(1, text.encode())

    async def hear(self, seconds=3):
        """The next text; None: closed, or nothing in that time"""
        try:
            async with asyncio.timeout(seconds):
                while True:
                    op, n = await self.r.readexactly(2)
                    n &= 127
                    if n == 126:
                        n, = struct.unpack(">H", await self.r.readexactly(2))
                    data = await self.r.readexactly(n)
                    if op & 15 == 1:
                        return data.decode()
                    if op & 15 == 8:
                        self.frame(8, data)
                        return None
        except (asyncio.IncompleteReadError, ConnectionError, TimeoutError):
            return None

    def cut(self):
        self.w.transport.abort()

    async def enter(self, port, path):
        await self.open(port, path)
        first = await self.hear()
        words = first.split("\n")[0].split(" ")
        assert words[0] == "welcome", first
        self.id, self.key, self.leader, self.code = int(words[1]), words[2], int(words[3]), words[4]
        self.servers = first.split("\n")[1:]
        return self


async def tests(port):
    enter = lambda path: Player().enter(port, path)

    async def refused(path):
        p = await Player().open(port, path)
        return await p.hear()

    a = await enter("/v1/new")
    assert a.id == a.leader == 1 and len(a.code) == 6 and a.servers == ["stun:127.0.0.1:9"], vars(a)
    room = f"/v1/room/{a.code}"
    b = await enter(room)
    assert (b.id, b.leader, b.code) == (2, 1, a.code)
    assert await b.hear() == "member 1" and await a.hear() == "member 2"
    print("a room, a second player: ok")

    a.say("signal 2 0 offer\nv=0\r\nline two")
    assert await b.hear() == "signal 1 0 offer\nv=0\r\nline two"
    b.say("signal 9 x\nnobody")
    b.say("signal 2 x\nhimself")
    b.say("leader 2")
    b.say("kick 1")
    b.say("nonsense")
    b.say("ping")
    assert await b.hear() == "pong"
    b.say("signal 1 still\nhere")
    assert await a.hear() == "signal 2 still\nhere"
    print("messages reach the one they are for; who does not lead cannot change the room: ok")

    c = await enter(room)
    assert sorted([await c.hear(), await c.hear()]) == ["member 1", "member 2"]
    assert await a.hear() == await b.hear() == "member 3"
    a.say("leader 2")
    assert {await p.hear() for p in (a, b, c)} == {"leader 2"}
    b.say("kick 3")
    assert await c.hear() == "no removed" and await c.hear() is None
    assert await a.hear() == await b.hear() == "gone 3"
    assert await refused(room + f"?id=3&key={c.key}") == "no removed"
    print("a new leader, a removed player: ok")

    a.cut()
    a2 = await enter(room + f"?id=1&key={a.key}")
    assert a2.id == 1 and a2.leader == 2 and await a2.hear() == "member 2"
    b.say("signal 1 again\n")
    assert await a2.hear() == "signal 2 again\n"
    assert await refused(room + "?id=1&key=wrong") == "no removed"
    print("back after a lost connection: ok")

    b.say("bye")
    assert await a2.hear() == "gone 2" and await a2.hear() == "leader 1"
    others = [await enter(room) for _ in range(9)]
    assert await refused(room) == "no full"
    others[0].say("x" * 5000)
    assert "no removed" in [await others[0].hear() for _ in range(20)]
    for _ in range(500):
        others[1].say("nonsense")
    assert "no removed" in [await others[1].hear() for _ in range(20)]
    print("the leader leaves; full; too long and too many messages: ok")

    for p in [a2, *others[2:]]:
        p.say("bye")
    await asyncio.sleep(0.5)
    assert await refused(room) == "no room" and await refused("/v1/room/abc") == "no room" and await refused("/v2/new") == "no version"
    print("an empty room is gone: ok")


async def lost(port):
    a = await Player().enter(port, "/v1/new")
    b = await Player().enter(port, f"/v1/room/{a.code}")
    assert await a.hear() == "member 2"
    begin = time.time()
    b.cut()
    assert await a.hear(15) == "gone 2" and time.time() - begin > 2.5, time.time() - begin
    print(f"a lost player is gone after {time.time() - begin:.0f} s (3 here, 45 in use): ok")


async def asleep(port):
    a = await Player().enter(port, "/v1/new")
    await asyncio.sleep(14)  # workerd takes an idle object out of memory after ten seconds
    b = await Player().enter(port, f"/v1/room/{a.code}")
    assert (b.id, b.leader, await a.hear()) == (2, 1, "member 2")
    await asyncio.sleep(14)
    a.say("signal 2 still\nhere")
    assert await b.hear() == "member 1" and await b.hear() == "signal 1 still\nhere"
    print("a room that has slept, twice: ok")


async def many(port):
    got = [(await (await Player().open(port, "/v1/new")).hear()).split(" ")[0] for _ in range(6)]
    assert got == ["welcome"] * 4 + ["no"] * 2, got
    print("four rooms in a minute, then no more: ok")


async def limits(port):
    async def reason(path):
        p = await Player().open(port, path)
        return (await p.hear()).split("\n")[0].split(" ")

    a = (await reason("/v1/new"))[4]
    got = [" ".join(await reason("/v1/room/AAAAAA")) for _ in range(5)]
    assert got == ["no room"] * 3 + ["no slow"] * 2, got
    assert await reason(f"/v1/room/{a}") == ["no", "slow"]
    print("three wrong codes, then no more: ok")


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def one(part, settings):
    port = free_port()
    p = start(port, "stun:127.0.0.1:9", **settings)
    try:
        asyncio.run(part(port))
    finally:
        p.kill()  # it would wait for open connections
        p.wait()


def test():
    parts = [(tests, {}), (lost, {"grace": 3}), (limits, {"misses": 3}), (asleep, {}), (many, {"attempts": 4})]
    with concurrent.futures.ThreadPoolExecutor() as pool:  # a service of its own for each
        for f in [pool.submit(one, *part) for part in parts]:
            f.result()
    print("PASS")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=["serve", "test"])
    p.add_argument("--port", type=int, default=8787)
    p.add_argument("--servers", default="")
    a = p.parse_args()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))  # so that workerd is ended too
    if a.command == "test":
        return test()
    server = start(a.port, a.servers, log=None)
    print(f"ws://127.0.0.1:{a.port}   (Ctrl+C ends)", flush=True)
    try:
        server.wait()
    except KeyboardInterrupt:
        pass
    finally:
        server.kill()


if __name__ == "__main__":
    sys.exit(main())
