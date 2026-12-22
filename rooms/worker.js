// The room service of LEGO Racers 2 plus (NETWORKING.md "Playing by room code"): brings the players of a room together and
// passes on what they need to connect to each other. The game itself goes between the players and never through here.
//
// One Room object for each code, one WebSocket for each player, hibernating while nobody says anything. Messages are text: a
// line of words, then for some a payload.
//
//   to the service      signal TO ...\nPAYLOAD   for that player, as it is
//                       leader ID | kick ID      from the leader only
//                       result ID direct|relayed|failed   what became of a pair: only counted (in the log)
//                       bye                      leaves for good; without it the place is kept for 45 s
//                       ping                     answered "pong" without waking the room
//   from the service    welcome ID KEY LEADER CODE\nSTUN AND TURN SERVERS, one a line: "URL [USER PASSWORD]"
//                       member ID | gone ID | leader ID | signal FROM ...\nPAYLOAD
//                       no REASON                the end: room, full, slow, version, removed, replaced, closed
//
//   /v1/new             opens a room       /v1/room/CODE   joins it       /v1/room/CODE?id=ID&key=KEY   after a lost connection
//
// It keeps the ids of the players, a random key for each and who leads: no names, no addresses, no list of rooms.
import { DurableObject } from "cloudflare:workers";

const LETTERS = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // none that is taken for another: no I, L, O, 0, 1
const LENGTH = 6;
const MOST = 10; // eight players and two who wait
const OLDEST = 24 * 3600e3;
const MESSAGE = 4096; // characters
const BUSY = 400; // messages in ten seconds from one player: more is no game of ours

const number = (value, otherwise) => (Number(value) > 0 ? Number(value) : otherwise);
const live = (ws) => ws.readyState === 1;

function draw(length, letters) {
  let out = "";
  while (out.length < length) {
    for (const byte of crypto.getRandomValues(new Uint8Array(32))) {
      if (byte < 256 - (256 % letters.length) && out.length < length) out += letters[byte % letters.length];
    }
  }
  return out;
}

// Who asks, for the limit alone. Somebody with IPv6 has a whole /64 of addresses.
function who(request) {
  const address = request.headers.get("CF-Connecting-IP") || "local";
  if (!address.includes(":")) return address;
  const [front, back] = address.split("::");
  const head = front ? front.split(":") : [];
  const tail = back ? back.split(":") : [];
  while (address.includes("::") && head.length + tail.length < 8) head.push("0");
  return [...head, ...tail].slice(0, 4).map((part) => parseInt(part, 16).toString(16)).join(":");
}

// A browser cannot read why a WebSocket was refused: open it, say so, close it.
function refuse(reason) {
  const [client, server] = Object.values(new WebSocketPair());
  server.accept();
  server.send(`no ${reason}`);
  server.close(1000, reason);
  return new Response(null, { status: 101, webSocket: client });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const path = url.pathname.split("/").slice(1);
    if (url.pathname === "/") return new Response("LEGO Racers 2 plus: rooms, version 1\n");
    if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket") return new Response("not found\n", { status: 404 });
    if (path[0] !== "v1") return refuse("version");
    const limit = env.LIMITS.get(env.LIMITS.idFromName(who(request)));
    if (!(await limit.attempt())) return refuse("slow");
    if (path[1] === "new" && path.length === 2) {
      for (let i = 0; i < 5; i++) {
        const code = draw(LENGTH, LETTERS);
        const room = env.ROOMS.get(env.ROOMS.idFromName(code));
        if (await room.claim(code)) return room.fetch(request);
      }
      return refuse("closed");
    }
    const code = path[2] ?? "";
    if (path[1] !== "room" || path.length !== 3 || code.length !== LENGTH || [...code].some((c) => !LETTERS.includes(c))) {
      return refuse("room");
    }
    const room = env.ROOMS.get(env.ROOMS.idFromName(code));
    if (!(await room.exists())) {
      await limit.miss(); // a guess: these are few
      return refuse("room");
    }
    return room.fetch(request);
  },
};

export class Room extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.rates = new Map();
    this.grace = number(env.GRACE, 45) * 1e3; // a player whose connection broke keeps the place so long
    this.room = null; // {code, leader, next, born, members: {id: {key, away}}}
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
    ctx.blockConcurrencyWhile(async () => {
      this.room = (await ctx.storage.get("room")) ?? null;
    });
  }

  async claim(code) {
    if (this.room) return false;
    this.room = { code, leader: 0, next: 1, born: Date.now(), members: {} };
    await this.save();
    return true;
  }

  exists() {
    return this.room !== null;
  }

  async fetch(request) {
    const query = new URL(request.url).searchParams;
    if (!this.room) return refuse("room");
    let id = Number(query.get("id"));
    const again = this.room.members[id];
    if (query.has("id")) {
      if (!again || again.key !== query.get("key")) return refuse("removed");
      for (const old of this.ctx.getWebSockets(String(id))) this.end(old, "replaced");
      again.away = 0;
    } else {
      if (Object.keys(this.room.members).length >= MOST || this.room.next > 60000) return refuse("full");
      id = this.room.next++;
      this.room.members[id] = { key: draw(24, "0123456789abcdef"), away: 0 };
      if (!this.room.leader) this.room.leader = id;
    }
    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server, [String(id)]);
    server.serializeAttachment({ id });
    const servers = String(this.env.SERVERS ?? "").split(/\s*[\n,]\s*/).filter(Boolean).join("\n");
    server.send(`welcome ${id} ${this.room.members[id].key} ${this.room.leader} ${this.room.code}\n${servers}`);
    for (const other of Object.keys(this.room.members)) {
      if (Number(other) !== id) server.send(`member ${other}`);
    }
    if (!again) this.tell(`member ${id}`, id);
    await this.save();
    return new Response(null, { status: 101, webSocket: client });
  }

  async webSocketMessage(ws, message) {
    const { id } = ws.deserializeAttachment();
    if (!this.room?.members[id] || !live(ws)) return;
    const now = Date.now();
    const rate = this.rates.get(id) ?? { since: now, count: 0 };
    if (now - rate.since > 10e3) Object.assign(rate, { since: now, count: 0 });
    rate.count++;
    this.rates.set(id, rate);
    if (typeof message !== "string" || message.length > MESSAGE || rate.count > BUSY) return this.remove(id, "removed");

    const space = message.indexOf(" ");
    const verb = space < 0 ? message : message.slice(0, space);
    const [first, ...rest] = message.slice(space + 1).split(" ");
    const other = Number(first);
    const known = Number.isInteger(other) && Object.hasOwn(this.room.members, other) && other !== id;
    if (verb === "signal" && known) {
      this.send(other, `signal ${id} ${rest.join(" ")}`);
    } else if (verb === "leader" && known && id === this.room.leader) {
      this.room.leader = other;
      this.tell(`leader ${other}`);
      await this.save();
    } else if (verb === "kick" && known && id === this.room.leader) {
      await this.remove(other, "removed");
    } else if (verb === "result" && ["direct", "relayed", "failed"].includes(rest[0])) {
      console.log(JSON.stringify({ pair: rest[0] }));
    } else if (verb === "bye") {
      await this.remove(id, "closed");
    }
  }

  async webSocketClose(ws) {
    await this.lost(ws);
  }

  async webSocketError(ws) {
    await this.lost(ws);
  }

  async lost(ws) {
    const { id } = ws.deserializeAttachment();
    const member = this.room?.members[id];
    if (member && !this.ctx.getWebSockets(String(id)).some((other) => other !== ws && live(other))) {
      member.away = Date.now();
      await this.save();
    }
  }

  async alarm() {
    if (!this.room) return;
    const now = Date.now();
    if (now - this.room.born >= OLDEST) {
      for (const ws of this.ctx.getWebSockets()) this.end(ws, "closed");
      return this.forget();
    }
    for (const [id, member] of Object.entries(this.room.members)) {
      if (member.away && now - member.away >= this.grace) await this.remove(Number(id), "closed");
    }
    if (this.room) await this.save();
  }

  async remove(id, reason) {
    delete this.room.members[id];
    this.rates.delete(id);
    for (const ws of this.ctx.getWebSockets(String(id))) this.end(ws, reason);
    const left = Object.keys(this.room.members).map(Number);
    if (!left.length) return this.forget();
    this.tell(`gone ${id}`);
    if (this.room.leader === id) {
      this.room.leader = Math.min(...left);
      this.tell(`leader ${this.room.leader}`);
    }
    await this.save();
  }

  // The room as it is, and when to look again: at the first place that runs out, or at the end of the room's days.
  async save() {
    const until = Object.values(this.room.members).filter((m) => m.away).map((m) => m.away + this.grace);
    await this.ctx.storage.put("room", this.room);
    await this.ctx.storage.setAlarm(Math.min(...until, this.room.born + OLDEST));
  }

  async forget() {
    this.room = null;
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
  }

  send(id, text) {
    for (const ws of this.ctx.getWebSockets(String(id))) if (live(ws)) ws.send(text);
  }

  tell(text, but = 0) {
    for (const id of Object.keys(this.room.members)) if (Number(id) !== but) this.send(id, text);
  }

  end(ws, reason) {
    if (!live(ws)) return;
    ws.send(`no ${reason}`);
    ws.close(1000, reason);
  }
}

// How often one address may ask: one object for each, gone after ten quiet minutes.
export class Limit extends DurableObject {
  async count(name, most, span) {
    const now = Date.now();
    let seen = (await this.ctx.storage.get(name)) ?? { since: now, count: 0 };
    if (now - seen.since >= span) seen = { since: now, count: 0 };
    if (seen.count >= most) return false;
    seen.count++;
    await this.ctx.storage.put(name, seen);
    await this.ctx.storage.setAlarm(now + 600e3);
    return true;
  }

  async attempt() {
    const seen = await this.ctx.storage.get("misses");
    if (seen && Date.now() - seen.since < 600e3 && seen.count >= number(this.env.MISSES, 10)) return false;
    return this.count("attempts", number(this.env.ATTEMPTS, 30), 60e3);
  }

  async miss() {
    await this.count("misses", Infinity, 600e3);
  }

  async alarm() {
    await this.ctx.storage.deleteAll();
  }
}
