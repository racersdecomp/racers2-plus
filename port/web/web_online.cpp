// PLUS: port/online/online.h in a browser: its own WebSocket and RTCPeerConnection. All of it lives in JavaScript, out of reach of
// a rollback; a C++ wrapper around them (datachannel-wasm) would keep its objects in the game's heap, which is rolled back.
#include "../online/online.h"

#include <emscripten/em_js.h>

// clang-format off
EM_JS(void, OnlineStart, (), {
  if (Module.online) return;
  const o = Module.online = { events: [], connections: new Map(), last: 0, socket: null, text: new TextEncoder() };
  // A hidden page (another tab, a window in front of it) gets no animation frames and its timers once a second: the game would stand
  // still, answer nobody and never open the door to those who have its code. From the first socket to Shutdown a worker's clock, which is not
  // slowed down, stands in for both while the page is hidden.
  const frame = globalThis.requestAnimationFrame, noFrame = globalThis.cancelAnimationFrame;
  const timer = globalThis.setTimeout, noTimer = globalThis.clearTimeout;
  const late = new Map(); // id -> { at, run, frame }
  let clock = null, ids = 0;
  const look = () => {
    const stand = !!o.awake && document.hidden;
    clock?.postMessage(stand);
    if (stand) return;
    for (const [id, w] of [...late]) if (!w.frame && late.delete(id)) timer.call(globalThis, w.run, w.at - performance.now()); // shown again: the browser's own
  };
  const tick = () => {
    if (!document.hidden) return;
    const now = performance.now();
    for (const [id, w] of [...late]) if (w.at <= now && late.delete(id)) { if (w.frame) noFrame.call(globalThis, id); w.run(now); }
  };
  document.addEventListener('visibilitychange', look);
  o.stayAwake = on => {
    o.awake = on;
    if (on && !clock) {
      try {
        const source = 'let t; onmessage = e => { clearInterval(t); if (e.data) t = setInterval(() => postMessage(0), 4); };';
        const url = URL.createObjectURL(new Blob([source], { type: 'text/javascript' }));
        clock = new Worker(url);
        clock.onmessage = tick;
        clock.onerror = () => { clock = null; };
        URL.revokeObjectURL(url);
      } catch (e) {
        clock = null;
      }
    }
    look();
  };
  globalThis.requestAnimationFrame = f => {
    const id = frame.call(globalThis, t => { late.delete(id); f(t); });
    if (o.awake) late.set(id, { at: performance.now() + 16, run: f, frame: true });
    return id;
  };
  globalThis.cancelAnimationFrame = id => { late.delete(id); noFrame.call(globalThis, id); };
  globalThis.setTimeout = (f, ms, ...rest) => {
    if (!o.awake || !clock || !document.hidden || typeof f !== 'function') return timer.call(globalThis, f, ms, ...rest);
    late.set(--ids, { at: performance.now() + (ms || 0), run: () => f(...rest) });
    return ids;
  };
  globalThis.clearTimeout = id => late.delete(id) || noTimer.call(globalThis, id);
  // [type, connection, text or bytes]; the numbers are eEvent's
  o.tell = (type, connection, data) => {
    const bytes = typeof data === 'string' ? o.text.encode(data) : data;
    if (bytes.length < 8192 && (type !== 7 || o.events.length < 4096)) o.events.push([type, connection, bytes]);
  };
  o.watch = (number, c, channel) => {
    c.channel = channel;
    channel.binaryType = 'arraybuffer';
    const open = async () => {
      let how = '?';
      try {
        const stats = await c.peer.getStats();
        const kind = id => stats.get(id)?.candidateType ?? '?';
        for (const s of stats.values()) {
          if (s.type === 'candidate-pair' && s.state === 'succeeded' && (s.nominated || s.selected)) {
            how = kind(s.localCandidateId) + ' ' + kind(s.remoteCandidateId);
          }
        }
      } catch {}
      if (o.connections.get(number) === c && !c.open) { c.open = true; o.tell(6, number, how); }
    };
    if (channel.readyState === 'open') open(); else channel.onopen = open;
    channel.onclose = () => o.connections.get(number) === c && o.tell(8, number, 'channel');
    channel.onmessage = e => o.connections.get(number) === c && e.data instanceof ArrayBuffer && o.tell(7, number, new Uint8Array(e.data));
  };
});

EM_JS(void, OnlineSocketClose, (), {
  const o = Module.online, s = o.socket;
  o.socket = null;
  if (s) s.close(1000);
});

EM_JS(void, OnlineSocket, (const char* p_url), {
  const o = Module.online;
  let s;
  try {
    s = new WebSocket(UTF8ToString(p_url));
  } catch (e) {
    return o.tell(3, 0, String(e));
  }
  o.socket = s;
  o.stayAwake(true);
  s.onopen = () => o.socket === s && o.tell(1, 0, '');
  s.onmessage = e => o.socket === s && typeof e.data === 'string' && o.tell(2, 0, e.data);
  s.onclose = e => o.socket === s && o.tell(3, 0, 'closed ' + e.code);
});

EM_JS(void, OnlineSocketSend, (const char* p_text), {
  const s = Module.online.socket;
  if (s && s.readyState === 1) s.send(UTF8ToString(p_text));
});

EM_JS(int, OnlineConnect, (const char* p_servers, int p_offer), {
  const o = Module.online;
  const iceServers = UTF8ToString(p_servers).split('\n').filter(Boolean).map(line => {
    const [urls, username, credential] = line.split(' ');
    return credential ? { urls, username, credential } : { urls };
  });
  let peer;
  try {
    peer = new RTCPeerConnection({ iceServers });
  } catch (e) {
    console.log('RTCPeerConnection: ' + e);
    return 0;
  }
  const number = ++o.last, c = { peer, channel: null, open: false, work: Promise.resolve() };
  o.connections.set(number, c);
  const mine = () => o.connections.get(number) === c;
  // One step after the other: a candidate may come while the description before it is still being taken in.
  c.then = step => c.work = c.work.then(() => mine() && step()).catch(e => console.log('connection: ' + e));
  peer.onicecandidate = e => mine() && e.candidate && e.candidate.candidate &&
    o.tell(5, number, (e.candidate.sdpMid ?? '0') + '\n' + e.candidate.candidate);
  peer.oniceconnectionstatechange = () => mine() && /^(connected|completed)$/.test(peer.iceConnectionState) && o.tell(9, number, '1');
  peer.onconnectionstatechange = () => {
    if (!mine()) return;
    if (peer.connectionState === 'connected') o.tell(9, number, '2');
    if (peer.connectionState === 'failed') o.tell(8, number, 'connection');
  };
  c.describe = async () => {
    await peer.setLocalDescription();
    if (mine()) o.tell(4, number, peer.localDescription.type + '\n' + peer.localDescription.sdp);
  };
  // A hidden name that was looked up is an address to try: a pair with the other's local candidate is there.
  const probe = async () => {
    if (!mine() || c.open) return;
    try {
      const stats = await peer.getStats();
      let named = false, found = false;
      for (const s of stats.values()) {
        if (s.type === 'candidate-pair' && /^(host|prflx)$/.test(stats.get(s.remoteCandidateId)?.candidateType)) found = true;
        if (s.type === 'candidate-pair') named = true;
      }
      if (mine() && (named || found)) o.tell(9, number, found ? 'f' : 'n');
    } catch {}
    setTimeout(probe, 1500);
  };
  setTimeout(probe, 1500);
  if (p_offer) {
    o.watch(number, c, peer.createDataChannel('lr2', { ordered: false, maxRetransmits: 0 }));
    c.then(c.describe);
  } else {
    peer.ondatachannel = e => mine() && !c.channel && o.watch(number, c, e.channel);
  }
  return number;
});

EM_JS(void, OnlineDescribe, (int p_connection, const char* p_type, const char* p_sdp), {
  const c = Module.online.connections.get(p_connection);
  const type = UTF8ToString(p_type), sdp = UTF8ToString(p_sdp);
  if (c) c.then(async () => {
    await c.peer.setRemoteDescription({ type, sdp });
    Module.online.tell(9, p_connection, '0');
    if (type === 'offer') await c.describe();
  });
});

EM_JS(void, OnlineCandidate, (int p_connection, const char* p_mid, const char* p_candidate), {
  const c = Module.online.connections.get(p_connection);
  const sdpMid = UTF8ToString(p_mid), candidate = UTF8ToString(p_candidate).replace(/^a=/, "");
  if (c) c.then(() => c.peer.addIceCandidate({ sdpMid, candidate }));
});

EM_JS(void, OnlineDisconnect, (int p_connection), {
  const o = Module.online, c = o.connections.get(p_connection);
  if (!c) return;
  o.connections.delete(p_connection);
  o.events = o.events.filter(e => e[1] !== p_connection);
  c.peer.close();
});

EM_JS(int, OnlineSend, (int p_connection, const void* p_data, int p_size), {
  const c = Module.online.connections.get(p_connection);
  // The amount goes down only when the page is idle again: what one frame sends must fit, more than that has not left.
  if (!c || !c.open || c.channel.readyState !== 'open' || c.channel.bufferedAmount > 6000) return 0;
  c.channel.send(HEAPU8.slice(p_data, p_data + p_size));
  return 1;
});

EM_JS(int, OnlinePoll, (int* p_event, void* p_data, int p_size), {
  const e = Module.online.events.shift();
  if (!e) return 0;
  const n = Math.min(e[2].length, p_size - 1);
  HEAPU8.set(e[2].subarray(0, n), p_data);
  HEAPU8[p_data + n] = 0;
  HEAP32[p_event >> 2] = e[0];
  HEAP32[(p_event >> 2) + 1] = e[1];
  HEAP32[(p_event >> 2) + 2] = n;
  return 1;
});

// The page's window. Its promise: true when addresses may be seen now. The numbers are eAnswer's.
EM_JS(int, OnlineAsk, (), {
  const o = Module.online;
  if (!Module.askForAddress) return 0;
  const asking = o.asking = {};
  o.answer = 1;
  Promise.resolve(Module.askForAddress()).catch(() => false).then(yes => { if (o.asking === asking) o.answer = yes ? 2 : 3; });
  return 1;
});

EM_JS(int, OnlineAnswer, (), { return Module.online.answer || 0; });

EM_JS(void, OnlineAskNoMore, (), {
  Module.online.asking = null;
  Module.online.answer = 0;
  Module.askNoMore?.();
});

EM_JS(void, OnlineOtherBuild, (const char* p_code, int p_leads), { Module.otherBuild?.(UTF8ToString(p_code), !!p_leads); });

EM_JS(void, OnlineShutdown, (), {
  const o = Module.online, old = [...o.connections.values()];
  if (o.answer === 1) Module.askNoMore?.();
  o.asking = null;
  o.answer = 0;
  o.stayAwake(false);
  o.connections.clear();
  o.events = [];
  setTimeout(() => old.forEach(c => c.peer.close()), 100); // the last words go out first
});
// clang-format on

namespace
{
using namespace Online;

void Socket(const char* p_url, const char*)
{
	OnlineSocketClose();
	OnlineSocket(p_url);
}

int Connect(const char* p_servers, int p_offer, const char*) { return OnlineConnect(p_servers, p_offer); }
int Poll(sEvent& p_event, void* p_data, int p_size) { return OnlinePoll(&p_event.type, p_data, p_size); }

void Shutdown()
{
	OnlineSocketClose();
	OnlineShutdown();
}

const sApi c_api = {c_version, Socket, OnlineSocketSend, OnlineSocketClose, Connect, OnlineDescribe, OnlineCandidate, OnlineDisconnect,
	OnlineSend, Poll, Shutdown};
} // namespace

int Online::Ask() { return OnlineAsk(); }
int Online::Answer() { return OnlineAnswer(); }
void Online::AskNoMore() { OnlineAskNoMore(); }
void Online::OtherBuild(const char* p_code, int p_leads) { OnlineOtherBuild(p_code, p_leads); }

const Online::sApi* Online::Get()
{
	OnlineStart();
	return &c_api;
}
