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

Needed: a Cloudflare account (the free plan will do) and Node.js 22 or newer.

1. In this folder (`rooms/`):

   ```
   npx wrangler@4.177.0 login      # opens the browser: allow it
   npx wrangler@4.177.0 deploy
   ```

   The first time it asks for a `workers.dev` name for the account. That name is public: it is in the address below and in
   every copy of the game. It ends with an address such as `https://lr2-rooms.NAME.workers.dev`.
2. Check: `curl https://lr2-rooms.NAME.workers.dev/` answers `LEGO Racers 2 plus: rooms, version 1`.
3. Try it before building anything: start the game with `/roomserver wss://lr2-rooms.NAME.workers.dev`, then MULTIPLAYER >
   ONLINE > OPEN A ROOM, and join from another computer, best on another internet connection (a phone's hotspot).
4. Put the address into `port/online/server.h`:

   ```
   #define NETPLAY_ROOMS "wss://lr2-rooms.NAME.workers.dev"
   ```

   Build and package again (`python3 tools/linux.py package`, `python tools/port.py build`, `python tools/web.py build`) and
   commit it. From then on ONLINE works without a switch.

An address of your own instead, if the domain is on Cloudflare: add to `wrangler.toml`, before `[vars]`, and deploy again.
It can be moved later without a new game, which a `workers.dev` address cannot.

```
routes = [{ pattern = "rooms.example.com", custom_domain = true }]
```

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
