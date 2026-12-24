// PLUS: netplay's transport over WebRTC data channels, by room code (NETWORKING.md "Playing by room code"). The room service
// (rooms/worker.js) says who is in the room and passes on what two players need to connect; one channel goes to each of them.
// Two who cannot connect reach each other through a third who has both; netplay does not notice.
//
//   /netroom host | CODE   open a room with a code, or join one (port/netplay.cpp)
//   /roomserver URL          the room service, ws:// or wss://
//   /netblock n            testing: no direct connection with the player who has this number in the room service
//   environment: LR2_ROOMS as /roomserver (then the launcher's address in plus.cfg, then online/server.h's); LR2_RELAY one more STUN or TURN server, "URL USER PASSWORD"
//
// Every message on a channel starts with a byte that says what it is (eKind). Nothing here is from new: that is the game's heap.
#include "netplay_transport.h"
#include "online/online.h"
#include "online/server.h"
#include "platform/Replay.h"
#include "Game Code/Game Control/Plus Settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int HasCommandLineSwitch(const char* p_switch);
int GetCommandLineSwitchInt(const char* p_switch);
int GetCommandLineSwitchString(const char* p_switch, char* p_buffer, int p_size);

namespace Room
{
void Log(const char* p_format, ...);
}

namespace Net
{
namespace
{
using Room::Log;

enum eKind {
	eData,   // netplay's, from the player at the other end
	ePassOn, // for player (16 bits)
	ePassed, // from player (16 bits)
	eLinks   // whom I have a channel with, and how far each is
};

enum {
	c_ids = 16,         // links in one message
	c_tellEvery = 1000, // ms between two eLinks
	c_quiet = 3000,     // a channel this long without a word is no longer relied on, if there is another way
	c_direct = 5000,    // a pair has this long before it goes round by somebody else
	c_retry = 12000,    // and this long before it starts afresh
	c_giveUp = 25000,   // a player who wants in and reaches nobody
	c_idle = 30000,     // the leader: a caller who does not ask for anything
	c_tell = 10000,     // the leader hears so long of somebody who cannot connect
	c_hidden = 8000,    // two on one network who hide their addresses: then this player is asked to show it
	c_waits = 5000,     // ms between two "wait"
	c_last = 400,       // a channel stays this long after the last words
	c_budget = 1024     // events between two Polls
};

unsigned int Now() { return (unsigned int) NetSystem::Ms(); }

void Put16(unsigned char* p_out, unsigned int p_value)
{
	p_out[0] = (unsigned char) p_value;
	p_out[1] = (unsigned char) (p_value >> 8);
}

unsigned int Get16(const unsigned char* p_in) { return p_in[0] | p_in[1] << 8; }

void Put32(unsigned char* p_out, unsigned int p_value)
{
	Put16(p_out, p_value);
	Put16(p_out + 2, p_value >> 16);
}

unsigned int Get32(const unsigned char* p_in) { return Get16(p_in) | Get16(p_in + 2) << 16; }

class cRtc : public cTransport {
public:
	cRtc() : m_api(0), m_on(0) { Clear(); }

	int Host(const char* p_where) { return Begin("", 0); }
	int Join(const char* p_where, const char* p_from) { return Begin(p_where, p_from); }

	void Close()
	{
		if (m_on) {
			m_api->SocketSend("bye");
			m_api->Shutdown();
			m_on = 0;
		}
		Clear();
	}

	ePeer State(int p_peer) const
	{
		if (p_peer < 0 || p_peer >= c_maxPeers || !m_peers[p_peer].id || !Reaches(m_peers[p_peer])) {
			return ePeerNone;
		}
		return m_peers[p_peer].accepted ? ePeerOpen : ePeerCalling;
	}

	const char* Name(int p_peer) const
	{
		static char s_name[48];
		const sPeer& peer = m_peers[p_peer];
		if (Direct(peer) || peer.via < 0) {
			snprintf(s_name, sizeof(s_name), "number %d", peer.id);
		}
		else {
			snprintf(s_name, sizeof(s_name), "number %d through number %d", peer.id, m_peers[peer.via].id);
		}
		return s_name;
	}

	void Accept(int p_peer) { m_peers[p_peer].accepted = 1; }

	void Refuse(int p_peer, const void* p_data, int p_size)
	{
		// He may ask again: the channel stays, unlike UDP's place.
		if (p_size) {
			Carry(p_peer, p_data, p_size);
		}
	}

	void Forget(int p_peer)
	{
		if (p_peer < 0 || p_peer >= c_maxPeers || !m_peers[p_peer].id) {
			return;
		}
		sPeer& peer = m_peers[p_peer];
		m_forgotten[m_numForgotten++ % c_forgotten] = peer.id;
		if (peer.connection) {
			for (int i = 0; i < c_maxPeers; i++) {
				if (!m_ending[i].connection || i == c_maxPeers - 1) {
					if (m_ending[i].connection) {
						m_api->Disconnect(m_ending[i].connection);
					}
					m_ending[i].connection = peer.connection;
					m_ending[i].at = Now() + c_last;
					break;
				}
			}
			peer.connection = 0;
		}
		Free(p_peer);
	}

	void Contact(int p_peer, unsigned char* p_out) const
	{
		memset(p_out, 0, c_contactSize);
		if (p_peer >= 0 && p_peer < c_maxPeers) {
			Put32(p_out, m_peers[p_peer].id);
		}
	}

	int Call(const unsigned char* p_contact)
	{
		// The leader may know of him before the service has told us: his place waits for him.
		int id = (int) Get32(p_contact);
		if (id <= 0 || id > 0xffff || id == m_id) {
			return -1;
		}
		for (int i = 0; i < c_forgotten; i++) {
			if (m_forgotten[i] == id) {
				m_forgotten[i] = 0;
			}
		}
		int peer = Come(id);
		if (peer >= 0) {
			m_peers[peer].accepted = 1;
		}
		return peer;
	}

	int Receive(int& p_peer, void* p_data, int p_size)
	{
		static unsigned char s_data[Online::c_maxText + 1];
		Online::sEvent event;
		for (; m_on && m_budget > 0; m_budget--) {
			if (!m_api->Poll(event, s_data, sizeof(s_data))) {
				return 0;
			}
			if (!event.connection) {
				OnSocket(event.type, (char*) s_data);
				continue;
			}
			int at = 0;
			while (at < c_maxPeers && m_peers[at].connection != event.connection) {
				at++;
			}
			if (at == c_maxPeers) {
				continue;
			}
			if (event.type != Online::eMessage) {
				OnConnection(at, event.type, (char*) s_data);
				continue;
			}
			int from = at, size = event.size;
			const unsigned char* data = Unpack(from, s_data, size);
			if (data && size > 0 && size <= p_size) {
				p_peer = from;
				memcpy(p_data, data, size);
				m_peers[from].asked = Now();
				m_budget--;
				return size;
			}
		}
		return 0;
	}

	void Transmit(int p_peer, const void* p_data, int p_size)
	{
		if (State(p_peer) == ePeerOpen) {
			Carry(p_peer, p_data, p_size);
		}
	}

	void Poll()
	{
		m_budget = c_budget;
		if (!m_on) {
			return;
		}
		int pending = Pending(0); // an answer starts the clocks anew: before they are read
		unsigned int now = Now();
		int i;
		if (m_asking && now - m_saidWait >= c_waits) {
			m_saidWait = now;
			for (i = 0; i < c_maxPeers; i++) {
				if (m_peers[i].id && !Reaches(m_peers[i])) {
					Signal(m_peers[i], "wait", "");
				}
			}
		}
		if (m_polled && (pending || now - m_polled > 2000)) {
			// This program stood still, not the others, or one of the players reads: what waits for them gets the time back.
			unsigned int gap = now - m_polled;
			m_seen += m_seen ? gap : 0;
			for (i = 0; i < c_maxPeers; i++) {
				m_peers[i].since += gap;
				m_peers[i].met += gap > 2000 ? gap : 0; // a question here does not keep the other one from being asked
				m_peers[i].begun += gap;
				m_peers[i].asked += gap;
			}
		}
		m_polled = now;
		for (i = 0; i < c_maxPeers; i++) {
			if (m_ending[i].connection && (int) (now - m_ending[i].at) >= 0) {
				m_api->Disconnect(m_ending[i].connection);
				m_ending[i].connection = 0;
			}
		}
		if (!m_socket && m_retryAt && (int) (now - m_retryAt) >= 0) {
			OpenSocket();
		}
		if (m_welcome && now - m_pinged > 20000) {
			// The room answers these without waking. A connection that has died without a word shows by the missing answer.
			if (m_socket && m_unanswered >= 2) {
				Log("room service: no answer");
				m_api->SocketClose();
				LostSocket();
			}
			else if (m_socket) {
				m_api->SocketSend("ping");
				m_unanswered++;
			}
			m_pinged = now;
		}
		if (now - m_told >= c_tellEvery) {
			m_told = now;
			TellLinks(now);
			for (i = 0; i < c_maxPeers; i++) {
				if (m_peers[i].id) {
					Tend(i, now);
				}
			}
		}
	}

	int ByCode() const { return 1; }
	const char* Code() const { return m_code; }
	int Known() const { return m_welcome; }

	int Leader()
	{
		int best = -1;
		for (int i = 0; i < c_maxPeers; i++) {
			const sPeer& peer = m_peers[i];
			if (peer.id && Reaches(peer) && (best < 0 || peer.id == m_leader || (m_peers[best].id != m_leader && peer.id < m_peers[best].id))) {
				best = i;
			}
		}
		if (best >= 0) {
			m_peers[best].accepted = 1; // we call him
		}
		return best;
	}

	void Lead(int p_peer)
	{
		if (p_peer >= 0 && m_leader == m_id && m_peers[p_peer].id && m_peers[p_peer].id != m_handed) {
			m_handed = m_peers[p_peer].id;
			Say("leader %d", m_handed);
		}
	}

	void Evict(int p_peer)
	{
		if (p_peer >= 0 && m_leader == m_id && m_peers[p_peer].id) {
			Say("kick %d", m_peers[p_peer].id);
		}
	}

	const char* Trouble(int& p_final)
	{
		p_final = m_final;
		if (m_trouble) {
			return m_trouble;
		}
		if (m_failed && Now() - m_failed < c_tell) {
			return "A PLAYER CANNOT CONNECT";
		}
		if (m_welcome && m_join && m_seen && !m_reached && Now() - m_seen > c_giveUp) {
			p_final = 1;
			return "CANNOT CONNECT TO THIS ROOM";
		}
		return 0;
	}

	int Pending(int p_mayAsk)
	{
		unsigned int now = Now();
		int i, waits = 0;
#ifdef __EMSCRIPTEN__
		if (m_asking) {
			// He may have come back with another number, while the service still holds the old one: one of this network who came later will do. With nobody there
			// the window stays: the answer serves the next one.
			int answer = Online::Answer(), settled = 0;
			for (i = 0; i < c_maxPeers; i++) {
				const sPeer& peer = m_peers[i];
				settled |= peer.id && Reaches(peer) && (peer.id == m_asking || (Same(peer) && (int) (peer.met - m_askedAt) > 0));
			}
			if (answer != Online::eAskOpen) {
				m_asking = 0;
				Log("asked to show the address: %s", answer == Online::eAskYes ? "yes" : "no");
				if (answer == Online::eAskYes) {
					Afresh(now);
				}
			}
			else if (settled) {
				m_asking = 0;
				Online::AskNoMore();
			}
		}
		else if (p_mayAsk && !m_asked) {
			for (i = 0; i < c_maxPeers && !m_asking; i++) {
				if (Hidden(m_peers[i], now) && Online::Ask()) {
					m_asking = m_peers[i].id;
					m_asked = 1; // once a room
					m_askedAt = now;
					m_saidWait = now - c_waits;
				}
			}
		}
#endif
		for (i = 0; i < c_maxPeers; i++) {
			waits |= m_peers[i].id && m_peers[i].waits && !Reaches(m_peers[i]) && now - m_peers[i].waits < 2 * c_waits;
		}
		return m_asking || waits;
	}

	void OtherBuild(int p_leads)
	{
#ifdef __EMSCRIPTEN__
		Online::OtherBuild(m_code, p_leads);
#endif
	}

	// Of the pair with the leader, else of the first that has no way to each other.
	const char* Readout()
	{
		int at = Place(m_leader);
		for (int i = 0; i < c_maxPeers && (at < 0 || !m_leader || Reaches(m_peers[at])); i++) {
			if (m_peers[i].id && !Reaches(m_peers[i])) {
				at = i;
			}
		}
		if (!m_on || at < 0 || !m_leader || !m_peers[at].id) {
			return "";
		}
		return Describe(m_peers[at]);
	}

private:
	enum { c_forgotten = 64, c_codeSize = 6 };

	enum eStage { eNoAnswer, eNotTaken, eNoPath, eNoKey, eNoChannel, eNoReply };
	enum { eName = 1, eLocal = 2, ePublic = 4, eRelay = 8 };
	struct sOffers {
		int kinds;       // eName ...
		char seen[46]; // the public address, only to compare it with the other's: never shown or logged
	};

	struct sPeer {
		int id;         // in the room service; 0: the place is free
		int accepted;   // he belongs to the room, not only wants to
		int connection; // Online's, 0: none
		int attempt;    // of the connection: what comes for another one is late
		int open;       // the channel is there
		int via;        // the place of the one who passes on, -1: nobody
		int counted;    // what became of us two has been reported
		int rtt;
		unsigned int since;   // he is known
		unsigned int met;     // the same, for c_hidden
		unsigned int begun;   // the attempt
		unsigned int heard;   // on the channel
		unsigned int asked;   // his last datagram for netplay
		unsigned int sendMs, sendAt; // the echo for his clock
		int stage;           // the farthest that any attempt came: eStage
		sOffers mine, his;   // what the two could be reached by
		char name;           // 'f': his hidden name was found, 'n': not, 0: not known
		char told;           // the same of mine, from him
		unsigned int waits;  // he said "wait": his player is being asked
		int numLinks;
		struct {
			int id, rtt;
		} links[c_ids]; // his
	};
	struct sEnding {
		int connection;
		unsigned int at;
	};

	void Clear()
	{
		memset(m_peers, 0, sizeof(m_peers));
		memset(m_ending, 0, sizeof(m_ending));
		memset(m_forgotten, 0, sizeof(m_forgotten));
		m_numForgotten = m_id = m_leader = m_handed = m_socket = m_welcome = m_final = m_join = m_reached = m_tries = m_unanswered = m_asking = m_asked = 0;
		m_retryAt = m_pinged = m_told = m_seen = m_polled = m_failed = m_askedAt = m_saidWait = 0;
		m_budget = 0;
		m_trouble = 0;
		m_code[0] = m_key[0] = m_servers[0] = m_address[0] = 0;
	}

	int Begin(const char* p_code, const char* p_address)
	{
		Close();
		m_api = Online::Get();
		if (!m_api) {
			Log("the library for online play is not there");
			return 0;
		}
		if (!*RoomService()) {
			Log("no room service is set");
			return 0;
		}
		if (!MayAskRooms()) {
			Log("a script's run does not ask %s", RoomService());
			return 0;
		}
		m_join = *p_code != 0;
		snprintf(m_code, sizeof(m_code), "%s", p_code);
		// Testing: "/netbind 127.0.0.1", for the opener too.
		if (!GetCommandLineSwitchString("/netbind", m_address, sizeof(m_address))) {
			m_address[0] = 0;
		}
		m_block = HasCommandLineSwitch("/netblock") ? GetCommandLineSwitchInt("/netblock") : 0;
		m_on = 1;
		OpenSocket();
		return 1;
	}

	void OpenSocket()
	{
		static char s_authorities[1024];
		char url[512];
		if (m_welcome) {
			snprintf(url, sizeof(url), "%s/v1/room/%s?id=%d&key=%s", RoomService(), m_code, m_id, m_key);
		}
		else if (m_join) {
			snprintf(url, sizeof(url), "%s/v1/room/%s", RoomService(), m_code);
		}
		else {
			snprintf(url, sizeof(url), "%s/v1/new", RoomService());
		}
		NetSystem::BesideProgram(s_authorities, sizeof(s_authorities), "cacert.pem");
		m_socket = 1;
		m_unanswered = 0;
		m_retryAt = 0;
		m_api->Socket(url, s_authorities);
	}

	void LostSocket()
	{
		m_socket = 0;
		static const unsigned int c_waits[] = {1000, 3000, 6000, 15000, 30000};
		m_retryAt = Now() + c_waits[m_tries < 4 ? m_tries : 4];
		m_retryAt += !m_retryAt;
		m_tries++;
		if (!m_welcome) {
			m_final = m_tries > 2; // some four seconds
			m_trouble = m_final ? "CANNOT REACH THE ROOM SERVER" : "NO CONNECTION YET: TRYING AGAIN";
		}
	}

	void Say(const char* p_format, int p_value)
	{
		char text[64];
		snprintf(text, sizeof(text), p_format, p_value);
		m_api->SocketSend(text);
	}

	// What the other side of a connection needs: "signal TO ATTEMPT WHAT\n..."
	void Signal(const sPeer& p_peer, const char* p_what, const char* p_text)
	{
		static char s_text[Online::c_maxText];
		snprintf(s_text, sizeof(s_text), "signal %d %d %s\n%s", p_peer.id, p_peer.attempt, p_what, p_text);
		m_api->SocketSend(s_text);
	}

	int Place(int p_id) const
	{
		int i = 0;
		while (i < c_maxPeers && m_peers[i].id != p_id) {
			i++;
		}
		return i < c_maxPeers ? i : -1;
	}

	// His place; a new one for a new player. -1: there is none, or he has been put out.
	int Come(int p_id)
	{
		int at = Place(p_id);
		if (at >= 0) {
			return at;
		}
		for (int i = 0; i < c_forgotten; i++) {
			if (m_forgotten[i] == p_id) {
				return -1;
			}
		}
		at = Place(0);
		if (at < 0) {
			return -1;
		}
		sPeer& peer = m_peers[at];
		memset(&peer, 0, sizeof(peer));
		peer.id = p_id;
		peer.via = -1;
		peer.since = peer.met = peer.asked = Now();
		if (!m_seen) {
			m_seen = peer.since;
		}
		if (m_id < p_id) {
			Start(peer);
		}
		return at;
	}

	void Free(int p_at)
	{
		if (m_peers[p_at].connection) {
			m_api->Disconnect(m_peers[p_at].connection);
		}
		memset(&m_peers[p_at], 0, sizeof(sPeer));
		for (int i = 0; i < c_maxPeers; i++) {
			if (m_peers[i].via == p_at) {
				m_peers[i].via = -1;
			}
		}
	}

	// The one with the lower number makes the connection, and makes it again when it does not come about or breaks.
	void Start(sPeer& p_peer)
	{
		p_peer.begun = Now();
		if (p_peer.id == m_block) {
			return;
		}
		if (p_peer.connection) {
			m_api->Disconnect(p_peer.connection);
		}
		p_peer.open = 0;
		p_peer.attempt++;
		p_peer.connection = m_api->Connect(m_servers, 1, m_address);
	}

	// Nothing gets through, both have the same public address, and he does not find the hidden name that is all he has of this side: an open address
	// may help. If he finds the name it cannot: he knows the address then.
	static int Hidden(const sPeer& p_peer, unsigned int p_now)
	{
		return p_peer.id && !Reaches(p_peer) && p_now - p_peer.met > c_hidden && p_peer.stage == eNoPath && Same(p_peer) &&
			(p_peer.mine.kinds & (eName | eLocal)) == eName && p_peer.told != 'f';
	}

	static int Same(const sPeer& p_peer) { return *p_peer.mine.seen && !strcmp(p_peer.mine.seen, p_peer.his.seen); }

	// This side's addresses can be seen now: new connections, which gather them anew, with everybody it does not reach.
	void Afresh(unsigned int p_now)
	{
		m_seen = m_seen ? p_now : 0;
		m_polled = p_now;
		for (int i = 0; i < c_maxPeers; i++) {
			sPeer& peer = m_peers[i];
			if (!peer.id || peer.open) {
				continue;
			}
			memset(&peer.mine, 0, sizeof(peer.mine));
			memset(&peer.his, 0, sizeof(peer.his));
			peer.stage = peer.name = peer.told = 0;
			peer.since = peer.asked = p_now;
			if (m_id < peer.id) {
				Start(peer);
			}
			else {
				peer.begun = p_now;
				Signal(peer, "again", "");
			}
		}
	}

	static int Direct(const sPeer& p_peer) { return p_peer.open; }
	static int Reaches(const sPeer& p_peer) { return p_peer.open || p_peer.via >= 0; }

	void OnSocket(int p_type, char* p_text)
	{
		if (p_type == Online::eSocketClosed) {
			if (m_socket) {
				Log("room service: %s", p_text);
				LostSocket();
			}
			return;
		}
		if (p_type != Online::eSocketText) {
			return;
		}
		m_unanswered = 0;
		char* rest = strchr(p_text, '\n');
		if (rest) {
			*rest++ = 0;
		}
		else {
			rest = p_text + strlen(p_text);
		}
		int id = 0, attempt = 0, leader = 0, used = 0;
		char key[32], code[16];
		if (sscanf(p_text, "welcome %d %31s %d %15s", &id, key, &leader, code) == 4) {
			if (id <= 0 || id > 0xffff || (m_welcome && id != m_id) || strlen(code) != c_codeSize) {
				return;
			}
			const char* relay = getenv("LR2_RELAY");
			snprintf(m_servers, sizeof(m_servers), relay ? "%s\n%s" : "%s", rest, relay);
			strcpy(m_key, key);
			strcpy(m_code, code);
			if (!m_welcome) {
				Log("room %s, number %d", m_code, id);
			}
			m_id = id;
			m_leader = leader;
			m_handed = 0;
			m_welcome = 1;
			m_tries = 0;
			m_trouble = 0;
			m_pinged = Now();
		}
		else if (sscanf(p_text, "no %15s", code) == 1) {
			Log("room service: no %s", code);
			m_socket = 0;
			m_api->SocketClose();
			if (m_welcome) {
				m_code[0] = 0; // the races go on without it; nobody can come any more
				m_leader = 0;
				return;
			}
			m_final = 1;
			m_trouble = !strcmp(code, "room") ? "THERE IS NO ROOM WITH THIS CODE" : !strcmp(code, "full") ? "THE ROOM IS FULL" :
				!strcmp(code, "slow") ? "TOO MANY TRIES: PLEASE WAIT" : !strcmp(code, "version") ? "THIS GAME IS TOO OLD FOR THE ROOM SERVER" :
				"THE ROOM IS CLOSED";
		}
		else if (!m_welcome) {
			return;
		}
		else if (sscanf(p_text, "member %d", &id) == 1 && id > 0 && id <= 0xffff && id != m_id) {
			Come(id);
		}
		else if (sscanf(p_text, "leader %d", &id) == 1) {
			m_leader = id;
			m_handed = 0;
		}
		else if (sscanf(p_text, "gone %d", &id) == 1 && id > 0) {
			// Whoever we still hear has only lost the service: netplay finds out the rest by itself.
			int at = Place(id);
			if (at >= 0 && (!m_peers[at].accepted || !Reaches(m_peers[at]))) {
				Free(at);
			}
		}
		else if (sscanf(p_text, "signal %d %d %n", &id, &attempt, &used) == 2 && used && id > 0 && id <= 0xffff && id != m_id && attempt >= 0) {
			OnSignal(id, attempt, p_text + used, rest);
		}
	}

	void OnSignal(int p_id, int p_attempt, const char* p_what, char* p_text)
	{
		int at = Come(p_id);
		if (at < 0 || p_id == m_block) {
			return;
		}
		sPeer& peer = m_peers[at];
		if (!strcmp(p_what, "offer") && p_id < m_id) {
			if (peer.connection) {
				m_api->Disconnect(peer.connection);
			}
			peer.open = 0;
			peer.attempt = p_attempt;
			peer.begun = Now();
			peer.connection = m_api->Connect(m_servers, 0, m_address);
			Reached(peer, eNotTaken);
			m_api->Describe(peer.connection, "offer", p_text);
		}
		else if (!strcmp(p_what, "again") && p_id > m_id) {
			if (!peer.open || p_attempt == peer.attempt) {
				peer.open = 0; // he has lost it
				Start(peer);
			}
		}
		else if (!strcmp(p_what, "wait")) {
			peer.waits = Now();
		}
		else if (!strcmp(p_what, "name")) {
			peer.told = *p_text;
		}
		else if (p_attempt != peer.attempt || !peer.connection) {
			return;
		}
		else if (!strcmp(p_what, "answer") && p_id > m_id) {
			Reached(peer, eNotTaken);
			m_api->Describe(peer.connection, "answer", p_text);
		}
		else if (!strcmp(p_what, "candidate")) {
			char* candidate = strchr(p_text, '\n');
			if (candidate) {
				*candidate++ = 0;
				Note(peer.his, candidate);
				m_api->Candidate(peer.connection, p_text, candidate);
			}
		}
	}

	void OnConnection(int p_at, int p_type, char* p_text)
	{
		sPeer& peer = m_peers[p_at];
		if (p_type == Online::eDescription) {
			char* sdp = strchr(p_text, '\n');
			if (sdp) {
				*sdp++ = 0;
				Signal(peer, p_text, sdp);
			}
		}
		else if (p_type == Online::eCandidate) {
			Note(peer.mine, p_text);
			Signal(peer, "candidate", p_text);
		}
		else if (p_type == Online::eStage) {
			if (*p_text == 'n' || *p_text == 'f') {
				if (peer.name != 'f' && peer.name != *p_text) {
					peer.name = *p_text;
					Signal(peer, "name", p_text);
				}
			}
			else {
				Reached(peer, *p_text == '2' ? eNoChannel : *p_text == '1' ? eNoKey : eNoPath);
			}
		}
		else if (p_type == Online::eOpen) {
			Reached(peer, eNoReply);
			peer.open = m_reached = 1;
			peer.via = -1;
			peer.heard = Now();
			Log("channel to number %d (%s), attempt %d, after %u ms", peer.id, p_text, peer.attempt, Now() - peer.begun);
			Count(peer, "direct");
			m_told = Now() - c_tellEvery; // he may be somebody's way to somebody else
		}
		else if (p_type == Online::eClosed) {
			Log("no channel to number %d (%s)", peer.id, p_text);
			m_api->Disconnect(peer.connection);
			peer.connection = 0;
			if (peer.open) {
				peer.open = 0;
				Route(p_at, Now());
				if (m_id < peer.id) {
					Start(peer);
				}
				else {
					Signal(peer, "again", "");
				}
			}
		}
	}

	static void Reached(sPeer& p_peer, int p_stage)
	{
		p_peer.stage = p_stage > p_peer.stage ? p_stage : p_peer.stage;
	}

	// "...candidate:1 1 UDP 1685987327 ADDRESS PORT typ srflx ...": the kind of it, and the public address to compare
	static void Note(sOffers& p_offers, const char* p_candidate)
	{
		char address[64], kind[16];
		const char* from = strstr(p_candidate, "candidate:");
		if (!from || sscanf(from, "%*s %*s %*s %*s %63s %*s typ %15s", address, kind) != 2) {
			return;
		}
		size_t length = strlen(address);
		if (!strcmp(kind, "host")) {
			p_offers.kinds |= length > 6 && !strcmp(address + length - 6, ".local") ? eName : eLocal;
		}
		else if (!strcmp(kind, "relay")) {
			p_offers.kinds |= eRelay;
		}
		else {
			p_offers.kinds |= ePublic;
			if (!strchr(address, ':')) {
				snprintf(p_offers.seen, sizeof(p_offers.seen), "%s", address);
			}
		}
	}

	static const char* Kinds(const sOffers& p_offers, char* p_out, int p_size)
	{
		static const char* const c_kinds[] = {"NAME", "LOCAL", "PUBLIC", "RELAY"};
		int at = 0;
		p_out[0] = 0;
		for (int i = 0; i < 4; i++) {
			if (p_offers.kinds >> i & 1) {
				at += snprintf(p_out + at, p_size - at, at ? "+%s" : "%s", c_kinds[i]);
			}
		}
		return at ? p_out : "NOTHING";
	}

	static const char* Describe(const sPeer& p_peer)
	{
		static const char* const c_stages[] = {"NO ANSWER", "ANSWER NOT TAKEN", "NO PATH", "NO KEY", "NO CHANNEL", "NO REPLY"};
		static char s_text[128];
		char mine[32], his[32];
		snprintf(s_text, sizeof(s_text), "%s. YOU: %s. OTHER: %s%s%s", c_stages[p_peer.stage], Kinds(p_peer.mine, mine, sizeof(mine)),
			Kinds(p_peer.his, his, sizeof(his)), Same(p_peer) ? ". SAME ADDRESS" : "",
			!(p_peer.his.kinds & eName) || !p_peer.name ? "" : p_peer.name == 'f' ? ". NAME FOUND" : ". NAME NOT FOUND");
		return s_text;
	}

	void Count(sPeer& p_peer, const char* p_what)
	{
		if (!p_peer.counted && m_id < p_peer.id) {
			char text[64];
			snprintf(text, sizeof(text), "result %d %s", p_peer.id, p_what);
			m_api->SocketSend(text);
		}
		p_peer.counted = 1;
	}

	// --- the channels

	int Out(sPeer& p_peer, const void* p_data, int p_size)
	{
		return p_peer.open && m_api->Send(p_peer.connection, p_data, p_size);
	}

	void Carry(int p_at, const void* p_data, int p_size)
	{
		unsigned char data[c_maxSize + 3];
		sPeer& peer = m_peers[p_at];
		if (p_size > c_maxSize) {
			return;
		}
		if (peer.via >= 0) {
			data[0] = ePassOn;
			Put16(data + 1, peer.id);
			memcpy(data + 3, p_data, p_size);
			Out(m_peers[peer.via], data, p_size + 3);
		}
		else {
			data[0] = eData;
			memcpy(data + 1, p_data, p_size);
			Out(peer, data, p_size + 1);
		}
	}

	// What came from p_from. -> netplay's part of it and whose it is, or 0
	const unsigned char* Unpack(int& p_from, unsigned char* p_data, int& p_size)
	{
		sPeer& peer = m_peers[p_from];
		peer.heard = Now();
		if (p_size < 1 || p_size > c_maxSize + 3) {
			return 0;
		}
		if (p_data[0] == eData) {
			p_size--;
			return p_data + 1;
		}
		if (p_data[0] == eLinks) {
			OnLinks(peer, p_data + 1, p_size - 1);
			return 0;
		}
		int other = p_size > 3 ? Place((int) Get16(p_data + 1)) : -1;
		if (other < 0 || other == p_from || !Get16(p_data + 1)) {
			return 0;
		}
		if (p_data[0] == ePassOn && peer.accepted && m_peers[other].accepted) { // nothing for strangers, nor of them
			p_data[0] = ePassed;
			Put16(p_data + 1, peer.id);
			Out(m_peers[other], p_data, p_size);
		}
		else if (p_data[0] == ePassOn) {
			// Somebody who wants in and does not reach the leader: only as far as him.
			if (m_peers[other].id == m_leader || peer.id == m_leader) {
				p_data[0] = ePassed;
				Put16(p_data + 1, peer.id);
				Out(m_peers[other], p_data, p_size);
			}
		}
		else if (p_data[0] == ePassed) {
			if (m_peers[other].via < 0 && !m_peers[other].open) {
				m_peers[other].via = p_from; // he found the way first
			}
			p_from = other;
			p_size -= 3;
			return p_data + 3;
		}
		return 0;
	}

	void TellLinks(unsigned int p_now)
	{
		unsigned char data[12 + 4 * c_maxPeers];
		int i, count = 0;
		for (i = 0; i < c_maxPeers; i++) {
			if (m_peers[i].id && m_peers[i].open && p_now - m_peers[i].heard < c_quiet) {
				Put16(data + 12 + 4 * count, m_peers[i].id);
				Put16(data + 14 + 4 * count, m_peers[i].rtt);
				count++;
			}
		}
		data[0] = eLinks;
		data[11] = (unsigned char) count;
		for (i = 0; i < c_maxPeers; i++) {
			sPeer& peer = m_peers[i];
			if (peer.id && peer.open) {
				Put32(data + 1, p_now);
				Put32(data + 5, peer.sendMs);
				Put16(data + 9, peer.sendAt ? p_now - peer.sendAt : 0);
				Out(peer, data, 12 + 4 * count);
			}
		}
	}

	void OnLinks(sPeer& p_peer, const unsigned char* p_data, int p_size)
	{
		if (p_size < 11 || p_size != 11 + 4 * p_data[10] || p_data[10] > c_ids) {
			return;
		}
		unsigned int now = Now(), echo = Get32(p_data + 4);
		p_peer.sendMs = Get32(p_data);
		p_peer.sendAt = now;
		int rtt = (int) (now - echo - Get16(p_data + 8));
		if (echo && rtt >= 0 && rtt < 5000) {
			p_peer.rtt = p_peer.rtt ? (p_peer.rtt * 3 + rtt) / 4 : rtt + 1;
		}
		p_peer.numLinks = p_data[10];
		for (int i = 0; i < p_peer.numLinks; i++) {
			p_peer.links[i].id = Get16(p_data + 11 + 4 * i);
			p_peer.links[i].rtt = Get16(p_data + 13 + 4 * i);
		}
	}

	// Who passes on what is for this player: the shortest way of two channels.
	void Route(int p_at, unsigned int p_now)
	{
		sPeer& peer = m_peers[p_at];
		int best = -1, length = 0, before = peer.via;
		for (int i = 0; i < c_maxPeers; i++) {
			const sPeer& other = m_peers[i];
			if (i == p_at || !other.id || !other.open || p_now - other.heard >= c_quiet) {
				continue;
			}
			for (int k = 0; k < other.numLinks; k++) {
				int sum = other.rtt + other.links[k].rtt - (i == before ? 20 : 0); // no change for a trifle
				if (other.links[k].id == peer.id && (best < 0 || sum < length)) {
					best = i;
					length = sum;
				}
			}
		}
		peer.via = best;
		if (best != before && best >= 0) {
			m_reached = 1;
			Log("number %d is reached through number %d", peer.id, m_peers[best].id);
			Count(peer, "relayed");
		}
	}

	void Tend(int p_at, unsigned int p_now)
	{
		sPeer& peer = m_peers[p_at];
		if (peer.open && p_now - peer.heard < c_quiet) {
			peer.via = -1;
		}
		else if (peer.open || p_now - peer.since > c_direct) {
			Route(p_at, p_now);
		}
		if (!peer.open && m_socket && m_welcome && p_now - peer.begun > c_retry && peer.id != m_block) {
			if (m_id < peer.id) {
				Start(peer);
			}
			else if (peer.connection || p_now - peer.begun > 2 * c_retry) {
				peer.begun = p_now;
				Signal(peer, "again", "");
			}
		}
		if (!Reaches(peer) && p_now - peer.since > 15000) {
			if (!peer.counted) {
				Log("no way to number %d: %s", peer.id, Describe(peer));
#ifdef __EMSCRIPTEN__
				printf("no connection to number %d: %s\n", peer.id, Describe(peer)); // the page's console: a player has no other log
#endif
				if (m_leader == m_id) {
					m_failed = p_now;
				}
			}
			Count(peer, "failed");
		}
		if (m_leader == m_id && !peer.accepted && p_now - peer.asked > c_idle) {
			Log("number %d does not ask for anything", peer.id);
			Say("kick %d", peer.id);
			Forget(p_at);
		}
	}

	const Online::sApi* m_api;
	int m_on;
	sPeer m_peers[c_maxPeers];
	sEnding m_ending[c_maxPeers];
	int m_forgotten[c_forgotten], m_numForgotten; // the numbers of those netplay has let go: they do not come back
	int m_id, m_leader, m_handed; // numbers in the room service
	int m_socket, m_welcome;      // open or opening; it has let us in once
	int m_join, m_reached;        // by a code; somebody has been reached
	int m_tries, m_unanswered, m_final, m_block, m_budget;
	int m_asking, m_asked;        // this player is asked to show the address, because of the one with this number; has been
	unsigned int m_retryAt, m_pinged, m_told, m_seen, m_polled, m_failed, m_askedAt, m_saidWait;
	const char* m_trouble;
	char m_code[16], m_key[32], m_servers[1024], m_address[64];
};
} // namespace

cTransport* RtcTransport()
{
	static cRtc s_rtc; // not from new: that is the game's heap, which is rolled back
	return &s_rtc;
}

const char* RoomService(eRooms* p_from)
{
	static char s_url[256];
	const char* environment = getenv("LR2_ROOMS");
	eRooms from = eRooms_Switch;
	if (!GetCommandLineSwitchString("/roomserver", s_url, sizeof(s_url))) {
		from = environment && *environment ? eRooms_Environment : *PlusSettings::Rooms() ? eRooms_Player : eRooms_BuiltIn;
		snprintf(s_url, sizeof(s_url), "%s", from == eRooms_Environment ? environment : from == eRooms_Player ? PlusSettings::Rooms() : NETPLAY_ROOMS);
	}
	int length = (int) strlen(s_url);
	while (length && s_url[length - 1] == '/') {
		s_url[--length] = 0;
	}
	if (p_from) {
		*p_from = from;
	}
	return s_url;
}

const char* Invite()
{
	const char* environment = getenv("LR2_INVITE");
	const char* rooms = RoomService();
	return environment ? environment : *rooms && !strcmp(rooms, NETPLAY_ROOMS) ? NETPLAY_INVITE : "";
}

int MayAskRooms()
{
#ifndef __EMSCRIPTEN__ // the page gives it its address, in tests too
	static const char* const c_local[] = {"ws://127.0.0.1", "ws://localhost"};
	if (Replay::Active() || getenv("LR2HOOK_LOG") || getenv("LR2HOOK_DOCS") || HasCommandLineSwitch("/netkeys") ||
		HasCommandLineSwitch("/netauto") || HasCommandLineSwitch("/netbot")) {
		const char* rooms = RoomService();
		for (int i = 0; i < 2; i++) {
			size_t length = strlen(c_local[i]);
			if (!strncmp(rooms, c_local[i], length) && (rooms[length] == ':' || !rooms[length])) {
				return 1;
			}
		}
		return 0;
	}
#endif
	return 1;
}

int CanPlayByCode()
{
	return *RoomService() && Online::Get();
}
} // namespace Net
