// PLUS: port/online/online.h in a browser: its own WebSocket and RTCPeerConnection. All of it lives in JavaScript, out of reach of
// a rollback; a C++ wrapper around them (datachannel-wasm) would keep its objects in the game's heap, which is rolled back.
#include "../online/online.h"

#include <emscripten/em_js.h>

// clang-format off
EM_JS(void, OnlineStart, (), {
  if (Module.online) return;
  const o = Module.online = { events: [], connections: new Map(), last: 0, socket: null, text: new TextEncoder() };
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
  peer.onconnectionstatechange = () => mine() && peer.connectionState === 'failed' && o.tell(8, number, 'connection');
  c.describe = async () => {
    await peer.setLocalDescription();
    if (mine()) o.tell(4, number, peer.localDescription.type + '\n' + peer.localDescription.sdp);
  };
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

EM_JS(void, OnlineShutdown, (), {
  const o = Module.online, old = [...o.connections.values()];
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

const Online::sApi* Online::Get()
{
	OnlineStart();
	return &c_api;
}
