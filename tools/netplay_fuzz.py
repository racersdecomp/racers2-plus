#!/usr/bin/env python3
"""A hostile other player for netplay (port/netplay.cpp), on this computer only.

  python tools/netplay_fuzz.py lobby     our host: junk, empty and oversized datagrams and a wrong build before the real
                                         player; that player leaves; the next one must still get in
  python tools/netplay_fuzz.py race      our host races a peer whose datagrams are damaged, cut, random or absurd, under a
                                         flood from strangers
  python tools/netplay_fuzz.py silent    the peer goes on sending, but no controls: the host must give up on it
  python tools/netplay_fuzz.py host      our joiner meets a host whose welcome and refusal are absurd
      --seconds N (race: 25)   --seed N   --port N

Exit code 0 when the game did not crash and did what is said above. The game runs headless (tools/netplay_test.py)."""
import argparse
import random
import re
import shutil
import socket
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import netplay_test as nt  # noqa: E402

MAGIC = 0x324E524C
HELLO, WELCOME, REJECT, STATE, START, LOADED, GO, INPUT, BYE = range(9)
SERIES = 96  # sizeof(Lobby::sSeries); a state is sizeof(Lobby::sPlayer) and it
CARDS = 28  # sPlayer ends with: int ready, round, cards[7]


def ready_state(peer, seconds):
    """The host's own car and driver sent back as ours, with ready set: a state that passes the checks."""
    body = peer.ask(packet(HELLO, peer.hello), STATE, seconds)
    if body is None:
        return None
    body = bytearray(body)
    struct.pack_into("<ii", body, len(body) - SERIES - CARDS - 8, 1, 0)
    return packet(STATE, bytes(body))


def packet(kind, body=b""):
    return struct.pack("<II", MAGIC, kind) + body


def controls(tick, first, ack, inputs, count=None):
    head = (tick, first, len(inputs) if count is None else count, ack, 1, 0, 0, 0, 0, 0, 0, 0)
    return packet(INPUT, struct.pack(f"<12I{len(inputs)}I", *(x & 0xFFFFFFFF for x in head), *inputs))


class Peer:
    def __init__(self, port=0):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.bind(("127.0.0.1", port))
        self.s.setblocking(False)
        self.to = ("127.0.0.1", nt.PORT)

    def send(self, data):
        try:
            self.s.sendto(data, self.to)
        except OSError:
            pass

    def read(self):
        out = []
        while True:
            try:
                data, self.last = self.s.recvfrom(65536)
            except BlockingIOError:
                return out
            except OSError:
                continue
            if len(data) >= 8:
                out.append((struct.unpack_from("<I", data, 4)[0], data[8:]))

    def ask(self, data, want, seconds):
        """Sends data until an answer of the type `want` comes."""
        end = time.time() + seconds
        while time.time() < end:
            self.send(data)
            time.sleep(0.1)
            for kind, body in self.read():
                if kind == want:
                    return body
        return None


def damaged(rng, good):
    kind = rng.randrange(6)
    if kind == 0:
        return good[:rng.randrange(len(good))]
    if kind == 1:
        return rng.randbytes(rng.randrange(400))
    if kind == 2:
        return packet(rng.choice([rng.randrange(8), rng.getrandbits(32)]), rng.randbytes(rng.randrange(330)))
    if kind == 3:
        huge = [0, 1, 63, 64, 65, 512, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)]
        n = rng.choice([0, 1, 64])
        return controls(rng.choice(huge), rng.choice(huge), rng.choice(huge), [rng.getrandbits(32)] * n,
                        rng.choice([n, rng.choice(huge)]))
    if kind == 4:
        return good + bytes(rng.randrange(1, 1000))
    out = bytearray(good)
    out[rng.randrange(4, 20) % len(out)] ^= 1 << rng.randrange(8)
    return bytes(out)


def wait_log(log, pattern, seconds):
    end = time.time() + seconds
    while time.time() < end:
        m = re.search(pattern, log.read_text(errors="replace")) if log.exists() else None
        if m:
            return m
        time.sleep(0.1)
    return None


def play(peer, rng, seconds, junk, still=False):
    """Races as player 2: right controls (random ones, three ticks late: every tick is rolled back), damaged datagrams in between."""
    end = time.time() + seconds
    tick = ack = seen = 0
    history = {}
    stranger = Peer()
    while time.time() < end:
        for kind, body in peer.read():
            if kind == INPUT and len(body) >= 48:
                t, first, count, a = struct.unpack_from("<4I", body)
                tick, ack = max(tick, t), max(ack, a)
                seen = max(seen, first + count - 1)
        if still:
            peer.send(packet(LOADED))
        else:
            peer.send(packet(LOADED))
            inputs = [history.setdefault(i, rng.getrandbits(32)) for i in range(ack + 1, min(tick - 2, ack + 65))] if ack else []
            good = controls(tick, ack + 1, seen, inputs)
            peer.send(good)
            for _ in range(junk):
                bad = damaged(rng, good)
                # a real "bye" or controls that merely differ are not damage
                if bad[:8] != packet(BYE)[:8]:
                    peer.send(bad)
                stranger.send(rng.randbytes(rng.randrange(1400)))
                stranger.send(b"")
        time.sleep(0.01)
    return tick


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("test", choices=["lobby", "race", "silent", "host"])
    p.add_argument("--seconds", type=int, default=25)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--port", type=int, default=nt.PORT)
    p.add_argument("--side", default="x86", choices=["x86", "linux"], help="which build of ours")
    p.add_argument("--name", default="", help="of the log's folder, for several tests side by side")
    a = p.parse_args()
    nt.PORT = a.port
    rng = random.Random(a.seed)
    import os
    os.environ["LR2_SHARED"] = nt.port.config()["shared"]
    import rt
    game = argparse.Namespace(ticks=1 << 20, lag=0, jitter=0, loss=0, delay=2, map=[0, 1], laps=0, vanish=0, show=False,
                              unlike=0, speed=1, seed=0, mode=0, races=0, keys=None, timeout=0, port=a.port, cut=0, steer="sandybay.txt",
                              sides=[a.side] * 2, name=a.name.lower())
    role = "join" if a.test == "host" else "host"
    peer = Peer(nt.PORT if role == "join" else 0)
    game.timeout = 60 + a.seconds
    run = nt.start(role, game, rt, [])
    log, bad = run.d / "netplay.log", []
    try:
        m = wait_log(log, r"version ([0-9a-f]{8})", 20)
        if not m:
            raise SystemExit("the game did not start")
        peer.hello = struct.pack("<I", int(m[1], 16))
        hello = packet(HELLO, peer.hello)
        wait_log(log, r"lobby", 20)
        time.sleep(0.7)
        if a.test == "host":
            address = None
            end = time.time() + 5
            while not address and time.time() < end:
                peer.read()
                address = getattr(peer, "last", None)
                time.sleep(0.05)
            peer.to = address
            for _ in range(200):
                peer.send(packet(WELCOME, bytes(32)))
            time.sleep(1)
            if "connected" in log.read_text():
                bad.append("a welcome of the wrong size was taken")
            body = peer.ask(packet(WELCOME), STATE, 5)
            if body is None:
                bad.append("the joiner sent no state")
            else:
                for i in range(2000):
                    state = bytearray(body)
                    for _ in range(rng.randrange(1, 40)):
                        state[rng.randrange(len(state))] = rng.getrandbits(8)
                    peer.send(packet(STATE, bytes(state) if i % 4 else rng.randbytes(len(body))))
                    peer.send(packet(START, rng.randbytes(20 + 2 * CARDS + SERIES)))
                    if i % 50 == 0:
                        time.sleep(0.05)
                        peer.read()
            time.sleep(1)
            if re.search(r"^.* race \d", log.read_text(), re.M):
                bad.append("an absurd start was taken")
            text = "".join(rng.choice("^$#%&*@<>{}[]") + rng.choice("ABXYLRUD0123") for _ in range(32))
            peer.send(packet(REJECT, text.encode()))
            if not wait_log(log, r"NOT THE SAME BUILD", 3):
                bad.append("the refusal was not shown")
            time.sleep(2)
        else:
            stranger = Peer()
            for _ in range(300):
                stranger.send(rng.randbytes(rng.randrange(1400)))
                stranger.send(b"")
                stranger.send(packet(rng.randrange(1, 9), rng.randbytes(rng.randrange(64))))
            if stranger.ask(packet(HELLO, struct.pack("<I", 1)), REJECT, 3) is None:
                bad.append("a wrong build got no refusal")
            if a.test == "lobby":
                first = Peer()
                if first.ask(hello, WELCOME, 3) is None:
                    bad.append("a player after a wrong build got no welcome")
                first.send(packet(BYE))
                time.sleep(0.5)
            if peer.ask(hello, WELCOME, 3) is None:
                bad.append("the player got no welcome")
            elif (state := ready_state(peer, 3)) is None or peer.ask(state, START, 8) is None:
                bad.append("the race did not start")
            elif a.test == "silent":
                if not wait_log(log, r"loaded: ", 30):
                    bad.append("the race did not load")
                play(peer, rng, 13, 0, still=True)
                if "LOST THE CONNECTION" not in log.read_text():
                    bad.append("the host still waits for a peer that sends no controls")
            elif a.test == "race":
                wait_log(log, r"loaded: ", 30)
                tick = play(peer, rng, a.seconds, 4)
                print(f"the host is at tick {tick}")
                if tick < a.seconds * 30 * 0.6:
                    bad.append("the race stood still")
        if run.proc.poll() is not None:
            bad.append(f"the game ended by itself: {run.outcome()}")
    finally:
        run.stop()
    print("\n".join(l for l in log.read_text(errors="replace").splitlines()[-12:]))
    time.sleep(0.5)
    shutil.rmtree(run.docs, ignore_errors=True)
    print("\n".join(["FAIL"] + bad) if bad else "PASS")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
