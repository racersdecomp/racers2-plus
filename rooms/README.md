# The room service

`worker.js` brings the players of a room together: it draws the code, says who is in the room and passes on what two players
need to connect to each other. The race itself goes between the players, never through here. How it works and what it keeps:
the head of `worker.js`, and [NETWORKING.md](../NETWORKING.md) "Playing by room code".

It runs on Cloudflare (a Worker and Durable Objects). **It has only been run on a developer's computer so far**; the steps
below follow Cloudflare's documentation and were not carried out.

## On this computer

```
python3 -I tools/fetch_portable_toolchain.py --rooms       # Cloudflare's workerd, pinned
python3 tools/rooms.py serve                               # then the game with /roomserver ws://127.0.0.1:8787
python3 tools/rooms.py test                                # the service's own test
python3 tools/netplay_test.py --code --sides linux,linux   # a race through it
```

## Putting it on Cloudflare

It goes up together with the website, at `rooms.goldenbrick.racing`: [site/README.md](../site/README.md), or by itself with
`node site.mjs deploy --only rooms` there. The address is in `wrangler.toml` (`routes`); it can move to another Worker later without a new
game. For an address of your own, change it there. The site's games ask the site for the address (`ROOMS` in `site/wrangler.toml`).

1. Check: `curl https://rooms.goldenbrick.racing/` answers `LEGO Racers 2 plus: rooms, version 1`.
2. Try it before building anything: start the game with `/roomserver wss://rooms.goldenbrick.racing`, then MULTIPLAYER >
   ONLINE > OPEN A ROOM, and join from another computer, best on another internet connection (a phone's hotspot).
3. For the desktop builds put the address into `port/online/server.h`:

   ```
   #define NETPLAY_ROOMS "wss://rooms.goldenbrick.racing"
   ```

   Build and package again (`python3 tools/linux.py package`, `python tools/port.py build`) and commit it. From then on ONLINE works
   without a switch.

## Afterwards

- **How many pairs connect**: `npx wrangler@4.177.0 tail`, or the Worker's Logs page. Each pair is one line, `{"pair":"direct"}`,
  `relayed` (through a third player) or `failed`. Addresses are not logged.
- **A relay (TURN)**, for those who cannot connect: one more line in `SERVERS` in `wrangler.toml`, then deploy. No new game
  is needed. Everybody who opens a room gets that line, password included, so use a server with a limit on it.

  ```
  SERVERS = """
  stun:stun.cloudflare.com:3478
  turn:turn.example.com:3478 USER PASSWORD"""
  ```

  Cloudflare's own TURN wants passwords that expire, made by the Worker for each player: `worker.js` cannot do that yet.
- **Limits** for one address: `ATTEMPTS` (rooms opened or codes tried in a minute) and `MISSES` (wrong codes in ten minutes).
  Players behind one address share them.
- **Cost**: the free plan stops at its daily limits (100,000 requests when this was written) and does not bill. A room of
  eight needs some 25 to fill (calculated).
- **Taking it down**: `npx wrangler@4.177.0 delete`. Races that run go on; no new room can be opened.
