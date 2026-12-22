#!/usr/bin/env python3
"""A hostile other player for netplay (port/netplay.cpp), on this computer only.

  python tools/netplay_fuzz.py lobby     our host: junk, empty and oversized datagrams, another build and other game data
                                         before the real player; that player leaves; seven come, the ninth is refused; all leave;
                                         the next one must still get in
  python tools/netplay_fuzz.py race      our host races a peer whose datagrams are damaged, cut, random or absurd, under a
                                         flood from strangers
  python tools/netplay_fuzz.py silent    the peer goes on sending, but no controls: the host must give up on it
  python tools/netplay_fuzz.py host      our joiner meets a host whose welcome, lists, states and starts are absurd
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

MAGIC = 0x4C52
HELLO, WELCOME, REFUSE, ROSTER, KNOCK, STATE, LOADOUT, START, ACCEPT, LAUNCH, INPUT, HERE, WATCH, BRIEF, HISTORY, BYE = range(16)
NOT_SAME_BUILD, OTHER_DATA, FULL, BUSY, KICKED, ASK_LEADER, OUT = range(7)
SERIES = 156  # sizeof(Lobby::sSeries)
CARDS = 7


def u32(*values):
    return struct.pack(f"<{len(values)}I", *(v & 0xFFFFFFFF for v in values))


class Peer:
    def __init__(self, port=0):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.bind(("127.0.0.1", port))
        self.s.setblocking(False)
        self.to = ("127.0.0.1", nt.PORT)
        self.room, self.slot, self.key, self.start = 0, 0xFF, random.randbytes(8), time.time()

    def ms(self):
        return int((time.time() - self.start) * 1000) + 1

    def packet(self, kind, body=b"", room=None):
        return struct.pack("<HBBI", MAGIC, kind, self.slot, self.room if room is None else room) + body

    def hello(self, version, data):
        return self.packet(HELLO, u32(version, *data) + self.key)

    def enter(self, hello, seconds):
        """Into the room: takes the slot and the room's number from the welcome. -> 1 or None"""
        body = self.ask(hello, WELCOME, seconds)
        if body is None or len(body) != 1:
            return None
        self.slot, self.room = body[0], self.last_room
        return 1

    def state(self, ready, revision, ack, leader=0):
        return self.packet(STATE, u32(self.ms(), 0) + b"\0\0" + u32(1) + bytes([leader, 3, ready, 0]) + bytes(CARDS)
                           + u32(revision, ack, 0) + bytes(3))

    def get_ready(self, seconds):
        """Sends the host's own car and driver back as ours, and ready, until the start comes. -> the start's body or None"""
        end, loadout, revision = time.time() + seconds, None, 0
        while time.time() < end:
            for kind, body in self.read():
                if kind == LOADOUT:
                    loadout, revision = body, struct.unpack_from("<I", body)[0]
                if kind == START:
                    self.race, = struct.unpack_from("<I", body)
                    self.send(self.packet(ACCEPT, u32(self.race)))
                    return body
            self.send(self.state(1 if loadout else 0, revision, revision))
            if loadout:
                self.send(self.packet(LOADOUT, loadout))
            time.sleep(0.05)
        return None

    def controls(self, tick, confirmed, has, first, inputs, count=None, racer=1, gone=0, ends=0):
        """An eInput of a race of two, we being racer 2."""
        return self.packet(INPUT, u32(self.race, self.ms(), 0) + b"\0\0\0" + u32(tick) + bytes(has) + u32(confirmed)
                           + bytes([gone, ends]) + (u32(tick) * bin(ends & 3).count("1")) + b"\0" + u32(0) + bytes(8) + b"\0\0"
                           + bytes([racer, (len(inputs) if count is None else count) & 0xFF]) + u32(first, *inputs))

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
                self.last_room, = struct.unpack_from("<I", data, 4)
                out.append((data[2], data[8:]))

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


def damaged(rng, peer, good):
    kind = rng.randrange(6)
    if kind == 0:
        return good[:rng.randrange(len(good))]
    if kind == 1:
        return rng.randbytes(rng.randrange(400))
    if kind == 2:
        return peer.packet(rng.choice([rng.randrange(BYE), rng.randrange(256)]), rng.randbytes(rng.randrange(700)))
    if kind == 3:
        huge = [0, 1, 63, 64, 65, 512, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)]
        n = rng.choice([0, 1, 64])
        return peer.controls(rng.choice(huge), rng.choice(huge), rng.randbytes(2), rng.choice(huge), [rng.getrandbits(32)] * n,
                             rng.choice([n, rng.randrange(256)]), rng.randrange(256), rng.randrange(256), rng.randrange(256))
    if kind == 4:
        return good + bytes(rng.randrange(1, 1000))
    out = bytearray(good)
    out[rng.choice([*range(2, 12), *range(16, 36)]) % len(out)] ^= 1 << rng.randrange(8)  # not our clock and not the hash: a wrong one is a desync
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
    tick = ack = seen = 1
    history = {}
    stranger = Peer()
    while time.time() < end:
        for kind, body in peer.read():
            if kind == INPUT and len(body) >= 40:
                t, has0, has1, confirmed = struct.unpack_from("<IBBI", body, 15)
                tick, ack = max(tick, t), max(ack, confirmed + has1)
                gone, ends = body[25], body[26]
                at = 27 + 4 * bin(ends).count("1") + 1 + 4 + 8 + 2
                racer, count, first = struct.unpack_from("<BBI", body, at)
                seen = max(seen, first + count - 1)
        if still:
            peer.send(peer.controls(tick, 2, (0, 0), 3, []))
        else:
            inputs = [history.setdefault(i, rng.getrandbits(32)) for i in range(ack + 1, min(tick - 2, ack + 65))]
            confirmed = min(seen, ack)
            good = peer.controls(tick, confirmed, (min(seen - confirmed, 255), min(ack - confirmed, 255)), ack + 1, inputs)
            peer.send(good)
            for _ in range(junk):
                bad = damaged(rng, peer, good)
                # a real "bye" is not damage, nor are controls that merely differ
                if len(bad) != 8 or bad[2] != BYE:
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
                              unlike=0, speed=1, seed=0, mode=0, races=0, keys=None, timeout=0, port=a.port, cut=0, steer="sandybay.txt", each=[],
                              sides=[a.side] * 2, name=a.name.lower(), menu=False, code=None, late=0)
    side = 1 if a.test == "host" else 0
    peer = Peer(nt.PORT if side else 0)
    game.timeout = 60 + a.seconds
    run = nt.start(side, game, rt, [])
    log, bad = run.d / "netplay.log", []
    try:
        m = wait_log(log, r"version ([0-9a-f]{8})", 20)
        d = wait_log(log, r"game data ([0-9a-f]{8})([0-9a-f]{8})", 1)
        if not m or not d:
            raise SystemExit("the game did not start")
        version, data = int(m[1], 16), (int(d[1], 16), int(d[2], 16))
        hello = peer.hello(version, data)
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
            peer.slot, peer.room = 0, 77
            for size in (0, 2, 32):
                peer.send(peer.packet(WELCOME, bytes(size)))
            for slot in (0, 8, 255):  # the leader's own, and none
                peer.send(peer.packet(WELCOME, bytes([slot])))
            time.sleep(1)
            if "in the room" in log.read_text():
                bad.append("an absurd welcome was taken")
            if peer.ask(peer.packet(WELCOME, bytes([1])), STATE, 5) is None:
                bad.append("the joiner sent no state")
            else:
                ids, contacts = [5, 6] + [0] * 6, bytes(64)
                peer.send(peer.packet(ROSTER, u32(1) + b"\3" + u32(*ids) + contacts))
                for i in range(2000):
                    good = bytearray(peer.state(1, 1, 1)[8:-1] + b"\1" + bytes(SERIES))
                    for _ in range(rng.randrange(1, 40)):
                        good[rng.randrange(len(good))] = rng.getrandbits(8)
                    peer.send(peer.packet(STATE, bytes(good) if i % 4 else rng.randbytes(len(good))))
                    peer.send(peer.packet(LOADOUT, rng.randbytes(rng.randrange(1000))))
                    peer.send(peer.packet(START, u32(1, 2) + bytes([2, 1, 30, 2]) + rng.randbytes(2 * (6 + CARDS) + SERIES)))
                    peer.send(peer.packet(rng.choice([ACCEPT, LAUNCH, INPUT]), rng.randbytes(rng.choice([4, 60, 300]))))
                    if i % 50 == 0:
                        peer.send(peer.packet(ROSTER, u32(i) + bytes([3 | rng.getrandbits(8)]) + u32(5, 6) + rng.randbytes(24) + rng.randbytes(64)))
                        time.sleep(0.05)
                        peer.read()
            time.sleep(1)
            if re.search(r"^.* race \d", log.read_text(), re.M):
                bad.append("an absurd start was taken")
            peer.send(peer.packet(REFUSE, bytes([KICKED]) + bytes(8)))
            if not wait_log(log, r"THE LEADER HAS REMOVED YOU", 3):
                bad.append("the removal was not shown")
            time.sleep(2)
        else:
            stranger = Peer()
            for _ in range(300):
                stranger.send(rng.randbytes(rng.randrange(1400)))
                stranger.send(b"")
                stranger.send(stranger.packet(rng.randrange(1, 14), rng.randbytes(rng.randrange(64))))
            for what, wrong, why in (("build", stranger.hello(1, data), NOT_SAME_BUILD),
                                     ("game data", stranger.hello(version, (data[0], data[1] ^ 1)), OTHER_DATA)):
                answer = stranger.ask(wrong, REFUSE, 3)
                if answer is None or answer[0] != why:
                    bad.append(f"another {what} got no refusal, or a wrong one: {answer}")
                time.sleep(0.3)
                stranger.read()
            if a.test == "lobby":
                first = Peer()
                if first.enter(first.hello(version, data), 3) is None:
                    bad.append("a player after a wrong build got no welcome")
                first.send(first.packet(BYE))
                time.sleep(0.5)
                crowd = [Peer() for _ in range(8)]
                came = [c.enter(c.hello(version, data), 3) for c in crowd[:7]]
                if came != [1] * 7:
                    bad.append(f"seven players: {came}")
                answer = crowd[7].ask(crowd[7].hello(version, data), REFUSE, 3)
                if answer is None or answer[0] != FULL:
                    bad.append(f"the ninth player: {answer}")
                for c in crowd[:7]:
                    c.send(c.packet(BYE))
                time.sleep(0.5)
            if peer.enter(hello, 3) is None:
                bad.append("the player got no welcome")
            elif peer.get_ready(8) is None:
                bad.append("the race did not start")
            elif not wait_log(log, r"loaded: ", 30):
                bad.append("the race did not load")
            elif a.test == "silent":
                play(peer, rng, 14, 0, still=True)
                if "stands still" not in log.read_text():
                    bad.append("the host still waits for a peer that sends no controls")
            elif a.test == "race":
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
