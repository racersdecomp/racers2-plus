// PLUS: netplay_room.h.
#include "netplay_room.h"
#include "netplay_screen.h"
#include "rating.h"

#include <stdarg.h>
#include <stdio.h>

namespace Room
{
unsigned int g_noteUntil;

namespace
{
enum {
	c_magic = 0x4c52,
	c_every = 200,         // ms between two states
	c_silence = 30000,     // the lobby: a builder's loading stops the main loop
	c_loading = 60000,     // the same for who comes to watch: he loads the race
	c_linkTime = 15000,    // two members have this long to reach each other
	c_serviceTime = 15000, // by code: the room service has this long to answer
	c_enterTime = 40000,   // ... and all together have this long until this player is in the room
	c_banned = 64
};

sSetup s_setup;
sEvents s_events;
Net::cTransport* s_link;
FILE* s_log;

sMember s_members[c_players];
int s_me = -1, s_leader = -1;
unsigned int s_room;   // everybody's datagrams carry it: who does not know it is not in the room
unsigned int s_serial; // of the roster: a new leader's goes on from the old one's
int s_newLeader;       // ... or not quite, if somebody came or went just then: his first one counts whatever it says
unsigned int s_key[2]; // this program's, for the leader: a player who was put out stays out
unsigned int s_keys[c_players][2];
unsigned int s_bannedKeys[c_banned][2];
int s_numBanned;

int s_called = -1;      // the peer we ask to let us in
int s_final;            // it said no for good
unsigned int s_lastSent, s_lastRoster;
unsigned int s_revision = 1; // of the own loadout
Lobby::sLoadout s_sent;
int s_emotes, s_emote;
unsigned int s_outAt[Net::c_maxPeers];
int s_goodbye = -1;     // the slot that is being removed because it said so
int s_inside;           // once in a room, until out of it: the service may go away meanwhile
unsigned int s_since;   // on the way in
unsigned int s_ran;     // the last frame

unsigned int Now() { return (unsigned int) NetSystem::Ms(); }

void Clear(sMember& p_member)
{
	memset(&p_member, 0, sizeof(p_member));
	p_member.peer = p_member.leader = p_member.emotes = -1;
}

void Fill(cOut& p_out, int p_type)
{
	sHeader header = {c_magic, (unsigned char) p_type, (unsigned char) (s_me < 0 ? 0xff : s_me), s_room};
	memcpy(p_out.data, &header, sizeof(header));
}

void SendPeer(int p_peer, int p_type, cOut& p_out)
{
	if (p_peer < 0 || p_out.size > Net::c_maxSize) {
		return;
	}
	Fill(p_out, p_type);
	s_link->Send(p_peer, p_out.data, p_out.size);
}

void Refuse(int p_peer, eReason p_why)
{
	cOut out;
	out.Byte(p_why);
	unsigned char contact[Net::c_contactSize] = {0};
	if (p_why == eAskLeader && s_leader >= 0) {
		s_link->Contact(s_members[s_leader].peer, contact);
	}
	out.Bytes(contact, sizeof(contact));
	if (s_link->State(p_peer) == Net::ePeerCalling) {
		Fill(out, eRefuse);
		s_link->Refuse(p_peer, out.data, out.size);
	}
	else {
		SendPeer(p_peer, eRefuse, out);
	}
}

int Slot(int p_peer)
{
	for (int i = 0; i < c_players; i++) {
		if (s_members[i].present && i != s_me && s_members[i].peer == p_peer) {
			return i;
		}
	}
	return -1;
}

void Heard(int p_slot)
{
	sMember& member = s_members[p_slot];
	member.heard = Now();
	if (!member.linked) {
		member.linked = 1;
		Log("connected with player %d (%s)", p_slot + 1, s_link->Name(member.peer));
	}
}

void Add(int p_slot, unsigned int p_id, int p_peer)
{
	sMember& member = s_members[p_slot];
	Clear(member);
	member.present = 1;
	member.id = p_id;
	member.peer = p_peer;
	member.since = member.heard = Now();
	Lobby::Come(p_slot);
	Log("player %d is in the room", p_slot + 1);
}

void Follow(int p_slot)
{
	s_leader = p_slot;
	s_newLeader = 1;
	s_lastRoster = Now();
	Log("player %d leads now", p_slot + 1);
}

// Without a word to him. A new leader is the lowest slot that is left, of those who drive if a race runs: all find the same one.
void Remove(int p_slot)
{
	sMember& member = s_members[p_slot];
	if (!member.present || p_slot == s_me) {
		return;
	}
	if (member.peer >= 0) {
		s_link->Drop(member.peer);
	}
	Clear(member);
	Lobby::Go(p_slot);
	Log("player %d is gone", p_slot + 1);
	if (p_slot == s_leader) {
		int next = -1;
		for (int i = c_players - 1; i >= 0; i--) {
			if (s_members[i].present && (next < 0 || s_events.mayLead(i) || !s_events.mayLead(next))) {
				next = i;
			}
		}
		s_serial++;
		Follow(next < 0 ? 0 : next);
	}
	s_events.left(p_slot);
}

void Lost(const char* p_why, int p_final)
{
	Log("out of the room: %s", p_why);
	s_events.lost();
	Leave();
	s_final = p_final;
	Note(p_why, p_final ? 0 : 8000);
}

// --- what comes

void OnHello(int p_peer, cIn& p_in)
{
	unsigned int version = p_in.Long(), data[2], key[2];
	p_in.Bytes(data, sizeof(data));
	p_in.Bytes(key, sizeof(key));
	int calling = s_link->State(p_peer) == Net::ePeerCalling;
	if (!p_in.Done() || s_me < 0) {
		return;
	}
	int slot = Slot(p_peer);
	if (slot >= 0) {
		if (s_leader != s_me || memcmp(key, s_keys[slot], sizeof(key))) {
			return;
		}
	}
	else {
		if (!calling) {
			return;
		}
		int i;
		eReason why = eReasonCount;
		for (i = 0; i < s_numBanned; i++) {
			if (!memcmp(key, s_bannedKeys[i], sizeof(key))) {
				why = eKicked;
			}
		}
		for (i = 0; i < c_players && s_members[i].present; i++) {
		}
		if (version != s_setup.version) {
			why = eNotSameBuild;
			Log("refused: version %08x, ours %08x", version, s_setup.version);
			if (s_me == s_leader && Count() == 1) { // nobody else would lose the room
				s_link->OtherBuild(1);
			}
		}
		else if (memcmp(data, s_setup.data, sizeof(data))) {
			why = eOtherData;
			Log("refused: game data %08x%08x, ours %08x%08x", data[0], data[1], s_setup.data[0], s_setup.data[1]);
		}
		else if (why == eReasonCount && s_leader != s_me) {
			why = eAskLeader;
		}
		else if (why == eReasonCount && !s_events.open()) {
			why = eBusy;
		}
		else if (why == eReasonCount && i == c_players) {
			why = eFull;
		}
		if (why != eReasonCount) {
			Refuse(p_peer, why);
			return;
		}
		slot = i;
		s_link->Accept(p_peer);
		unsigned int id;
		NetSystem::Random(&id, sizeof(id));
		Add(slot, id, p_peer);
		memcpy(s_keys[slot], key, sizeof(key));
		s_serial++;
		s_lastRoster = 0;
		Heard(slot);
	}
	cOut out;
	out.Byte(slot);
	SendPeer(p_peer, eWelcome, out);
}

void OnWelcome(int p_peer, int p_from, unsigned int p_room, cIn& p_in)
{
	int slot = p_in.Byte();
	if (!p_in.Done() || s_me >= 0 || p_peer != s_called || slot >= c_players || p_from >= c_players || slot == p_from) {
		return;
	}
	s_me = slot;
	s_room = p_room;
	s_leader = p_from;
	s_serial = 0;
	s_newLeader = 0;
	Lobby::Move(slot);
	Clear(s_members[slot]);
	s_members[slot].present = 1;
	s_members[slot].linked = 1;
	Add(p_from, 0, p_peer);
	Heard(p_from);
	s_lastRoster = Now();
	Note(0, 0);
	Log("in the room as player %d", slot + 1);
}

void OnRefuse(int p_peer, int p_from, unsigned int p_room, cIn& p_in)
{
	int why = p_in.Byte();
	unsigned char contact[Net::c_contactSize];
	p_in.Bytes(contact, sizeof(contact));
	if (!p_in.Done() || why >= eReasonCount) {
		return;
	}
	static const char* const c_texts[eReasonCount] = {"THE TWO GAMES ARE NOT THE SAME BUILD", "YOUR GAME FILES ARE NOT THE SAME AS THEIRS",
		"THE ROOM IS FULL", "A RACE IS STARTING: PLEASE WAIT", "THE LEADER HAS REMOVED YOU", 0, "LOST THE CONNECTION"};
	if (s_me >= 0) {
		int slot = Slot(p_peer);
		if (slot < 0 || slot != p_from || p_room != s_room || (why != eOut && why != eKicked)) {
			return;
		}
		if (slot == s_leader) {
			Lost(c_texts[why], why == eKicked);
		}
		else if (s_me == s_leader) {
			Remove(slot); // he follows somebody else
		}
		return;
	}
	if (p_peer != s_called || s_final) {
		return;
	}
	if (why == eAskLeader) {
		int peer = s_link->Call(contact);
		if (peer >= 0 && peer != s_called) {
			if (!s_link->ByCode()) { // there he stays a way to the others
				s_link->Drop(s_called);
			}
			s_called = peer;
			Log("asking the leader at %s", s_link->Name(peer));
		}
	}
	else if (why == eBusy || (why == eFull && !s_link->ByCode())) {
		Note(c_texts[why], 1500);
		if (why == eBusy) {
			s_since = Now(); // it goes on when they have loaded
		}
	}
	else {
		s_final = 1;
		Note(c_texts[why], 0);
		if (why == eNotSameBuild) {
			s_link->OtherBuild(0);
		}
	}
}

void OnRoster(int p_from, cIn& p_in)
{
	unsigned int serial = p_in.Long(), present = p_in.Byte();
	unsigned int ids[c_players];
	unsigned char contacts[c_players][Net::c_contactSize];
	p_in.Bytes(ids, sizeof(ids));
	p_in.Bytes(contacts, sizeof(contacts));
	if (!p_in.Done() || p_from != s_leader || (!s_newLeader && (int) (serial - s_serial) < 0)) {
		return;
	}
	s_newLeader = 0;
	s_serial = serial;
	s_lastRoster = Now();
	if (!(present >> s_me & 1) || (s_members[s_me].id && s_members[s_me].id != ids[s_me])) {
		Lost("LOST THE CONNECTION", 0);
		return;
	}
	s_members[s_me].id = ids[s_me];
	for (int i = 0; i < c_players; i++) {
		sMember& member = s_members[i];
		int there = present >> i & 1;
		if (i == s_me) {
			continue;
		}
		if (i == s_leader) {
			member.id = ids[i];
			continue;
		}
		if (member.present && (!there || member.id != ids[i])) {
			Remove(i);
		}
		if (there && !member.present) {
			Add(i, ids[i], s_link->Call(contacts[i]));
		}
	}
}

void OnKnock(int p_peer, int p_from, unsigned int p_room, cIn& p_in)
{
	unsigned int id = p_in.Long();
	if (!p_in.Done() || s_me < 0 || p_room != s_room || p_from >= c_players || p_from == s_me) {
		return;
	}
	sMember& member = s_members[p_from];
	if (!member.present || !member.id || member.id != id) {
		return; // the roster may not be here yet; he knocks again
	}
	if (member.peer != p_peer) { // he comes from another address than the leader saw
		if (member.linked) {
			return;
		}
		if (member.peer >= 0) {
			s_link->Drop(member.peer);
		}
		s_link->Accept(p_peer);
		member.peer = p_peer;
	}
	Heard(p_from);
}

void OnState(int p_from, cIn& p_in)
{
	sMember& member = s_members[p_from];
	Lobby::sPlayer& player = Lobby::State().players[p_from];
	unsigned int sendMs = p_in.Long(), echoMs = p_in.Long(), echoHeld = p_in.Short();
	unsigned int serial = p_in.Long();
	int leader = p_in.Byte();
	unsigned int links = p_in.Byte();
	int ready = p_in.Byte(), round = p_in.Byte();
	int rating = Rating::Clamp((int) p_in.Short());
	int cards[tTourCardCount];
	for (int i = 0; i < tTourCardCount; i++) {
		cards[i] = p_in.Byte();
	}
	unsigned int revision = p_in.Long(), ack = p_in.Long(), starting = p_in.Long();
	int emotes = p_in.Byte(), emote = p_in.Byte();
	Lobby::sSeries series;
	int hasSeries = p_in.Byte();
	if (hasSeries) {
		p_in.Bytes(&series, sizeof(series));
	}
	if (!p_in.Done() || leader >= c_players || ready > 1 || round > Lobby::c_maxRaces || !Lobby::ValidCards(cards)) {
		return;
	}
	if (member.sendAt && (int) (sendMs - member.sendMs) < 0) {
		return; // overtaken by a later one
	}
	unsigned int now = Now();
	member.sendMs = sendMs;
	member.sendAt = now;
	int rtt = (int) (now - echoMs - echoHeld);
	if (echoMs && rtt >= 0 && rtt < 5000) {
		member.rtt = member.rtt ? (member.rtt * 7 + rtt) / 8 : rtt + 1;
	}
	member.links = links;
	member.ack = ack;
	member.starting = starting;
	member.leader = leader;
	ReadEmote(p_from, emotes, emote);
	player.ready = ready;
	player.round = round;
	player.rating = rating;
	player.away = 0;
	memcpy(player.cards, cards, sizeof(player.cards));
	if (revision != member.revision) {
		player.known = 0; // his car is another one by now
	}
	if (!s_events.inLobby()) {
		return;
	}
	if (p_from != s_leader) {
		// Two who think they lead (each had lost the leader before): the lower one does.
		if (s_leader == s_me && leader == p_from && p_from < s_me) {
			s_leader = p_from;
			s_serial = serial;
			s_lastRoster = now;
			Log("player %d leads now", p_from + 1);
		}
		return;
	}
	if (leader != p_from) {
		// The leader has made somebody else the leader: only he can.
		if ((int) (serial - s_serial) > 0 && s_members[leader].present) {
			s_leader = leader;
			s_serial = serial;
			s_lastRoster = leader == s_me ? 0 : now;
			Log("player %d leads now", leader + 1);
			if (leader == s_me) {
				Note("YOU ARE THE LEADER NOW", 5000);
			}
		}
		return;
	}
	if (hasSeries && Lobby::ValidSeries(series)) {
		Lobby::TakeSeries(series);
	}
}

void OnHere(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long();
	int leader = p_in.Byte(), state = p_in.Byte(), emotes = p_in.Byte(), emote = p_in.Byte();
	if (!p_in.Done() || leader >= c_players) {
		return;
	}
	ReadEmote(p_from, emotes, emote);
	// Who does not drive follows whom the drivers have found.
	if ((state & eCanJoin) && leader == p_from && p_from != s_leader && !s_events.mayLead(s_me)) {
		Follow(p_from);
	}
	s_events.here(p_from, race, state);
}

void OnLoadout(int p_from, cIn& p_in)
{
	static Lobby::sLoadout loadout; // its types have constructors
	unsigned int revision = p_in.Long();
	p_in.Bytes(&loadout, sizeof(loadout));
	if (!p_in.Done() || !s_events.inLobby() || !Lobby::FrontEnd()) {
		return;
	}
	PlayerName::Clean(loadout.name, loadout.name, sizeof(loadout.name));
	if (!Lobby::Valid(loadout)) {
		if (s_members[p_from].revision != revision) {
			Log("player %d's car or driver does not pass the check", p_from + 1);
		}
		return;
	}
	Lobby::sPlayer& player = Lobby::State().players[p_from];
	memcpy((void*) &player.loadout, (const void*) &loadout, sizeof(loadout));
	player.known = 1;
	s_members[p_from].revision = revision;
}
} // namespace

// --- log and note

void OpenLog(const char* p_path)
{
	s_log = fopen(p_path, "w");
}

void Log(const char* p_format, ...)
{
	if (!s_log) {
		return;
	}
	va_list args;
	va_start(args, p_format);
	fprintf(s_log, "%8u ", Now());
	vfprintf(s_log, p_format, args);
	fputc('\n', s_log);
	fflush(s_log);
	va_end(args);
}

void LogRaw(const char* p_text)
{
	if (s_log) {
		fputs(p_text, s_log);
	}
}

const char* Readout()
{
	return s_link ? s_link->Readout() : "";
}

void Note(const char* p_text, unsigned int p_ms)
{
	static char s_note[64];
	if (p_text && strcmp(s_note, p_text)) {
		Log("note: %s", p_text);
	}
	snprintf(s_note, sizeof(s_note), "%s", p_text ? p_text : "");
	Lobby::State().note = p_text ? s_note : 0;
	Lobby::State().detail = 0;
	g_noteUntil = p_text && p_ms ? Now() + p_ms : 0;
}

// --- the room

int Me() { return s_me; }
int Leader() { return s_leader; }
sMember& Member(int p_slot) { return s_members[p_slot]; }
Net::cTransport* Link() { return s_link; }
int Failed() { return s_final && (s_me < 0 || s_setup.host); }
int Inside() { return s_inside; }
int SaidBye(int p_slot) { return p_slot == s_goodbye; }

int Count()
{
	int count = 0;
	for (int i = 0; i < c_players; i++) {
		count += s_members[i].present;
	}
	return count;
}

static int Dial()
{
	return s_setup.host ? s_link->Host(s_setup.where) : s_link->Join(s_setup.where, s_setup.bind);
}

// Nobody else is here: a room of one's own, or none.
static void Alone()
{
	for (int i = 0; i < c_players; i++) {
		if (s_members[i].present && i != Lobby::State().me) { // s_me is -1 when this is another room than before
			s_link->Drop(s_members[i].peer);
			Lobby::Go(i);
		}
		Clear(s_members[i]);
	}
	Lobby::Move(0);
	Lobby::Reset();
	s_serial = 1;
	s_newLeader = 0;
	s_lastRoster = 0;
	s_me = s_leader = -1;
	s_room = 0;
	s_inside = 0;
	s_since = Now();
	s_ran = 0;
	Lobby::State().connected = 0;
	if (s_setup.host) {
		s_me = s_leader = 0;
		s_members[0].present = s_members[0].linked = 1;
		NetSystem::Random(&s_members[0].id, sizeof(s_members[0].id));
		NetSystem::Random(&s_room, sizeof(s_room));
		s_numBanned = 0;
	}
	else if (s_called < 0 && !s_link->ByCode()) {
		s_called = 0; // Join made it
	}
}

int Open(const sSetup& p_setup, const sEvents& p_events)
{
	s_setup = p_setup;
	s_events = p_events;
	s_link = p_setup.byCode ? Net::RtcTransport() : Net::UdpTransport();
	if (!s_key[0] && !s_key[1]) {
		NetSystem::Random(s_key, sizeof(s_key)); // one for as long as the program runs
	}
	s_final = 0;
	s_called = -1;
	s_me = s_leader = -1;
	Note(0, 0);
	if (!Dial()) {
		s_link = 0;
		return 0;
	}
	Alone();
	return 1;
}

void Close(int p_say)
{
	if (!s_link) {
		return;
	}
	if (p_say) {
		s_link->Simulate(0, 0, 0);
		cOut out;
		for (int k = 0; k < 3; k++) {
			SendAll(eBye, out);
		}
	}
	s_link->Close();
	s_link = 0;
	s_me = s_leader = -1;
	s_inside = 0;
}

void Leave()
{
	Alone();
	if (s_link->ByCode()) { // out of that room for the service too: in again by the same code, or a new room
		s_link->Close();
		s_called = -1;
		Dial();
	}
	else if (!s_setup.host && s_link->State(s_called) != Net::ePeerOpen) {
		s_link->Close();
		s_called = Dial() ? 0 : -1;
	}
}

void Send(int p_slot, int p_type, cOut& p_out)
{
	if (p_slot >= 0 && p_slot != s_me && s_members[p_slot].present) {
		SendPeer(s_members[p_slot].peer, p_type, p_out);
	}
}

void SendAll(int p_type, cOut& p_out)
{
	for (int i = 0; i < c_players; i++) {
		Send(i, p_type, p_out);
	}
}

void Drop(int p_slot, eReason p_why)
{
	sMember& member = s_members[p_slot];
	if (!member.present || p_slot == s_me) {
		return;
	}
	if (p_why == eKicked && s_numBanned < c_banned) {
		memcpy(s_bannedKeys[s_numBanned++], s_keys[p_slot], sizeof(s_keys[0]));
	}
	for (int i = 0; i < 3 && member.peer >= 0; i++) {
		Refuse(member.peer, p_why);
	}
	s_link->Pump();
	if (s_leader == s_me) {
		s_link->Evict(member.peer);
	}
	Remove(p_slot);
	s_serial++;
	s_lastRoster = 0;
}

void Gone(int p_slot)
{
	Remove(p_slot);
}

void Resume()
{
	for (int i = 0; i < c_players; i++) {
		s_members[i].heard = s_members[i].since = Now();
	}
	s_lastRoster = Now();
}

int AllLinked()
{
	unsigned int all = 0;
	for (int i = 0; i < c_players; i++) {
		all |= s_members[i].present << i;
	}
	for (int k = 0; k < c_players; k++) {
		if (s_members[k].present && k != s_me && (!s_members[k].linked || (s_members[k].links | 1u << k) != all)) {
			return 0;
		}
	}
	return 1;
}

void Emote(int p_emote)
{
	s_emote = p_emote;
	s_emotes = (s_emotes + 1) & 0x7f;
	Screen::ShowEmote(s_me < 0 ? 0 : s_me, p_emote);
}

void WriteEmote(cOut& p_out)
{
	p_out.Byte(s_emotes);
	p_out.Byte(s_emote);
}

void ReadEmote(int p_slot, int p_count, int p_emote)
{
	sMember& member = s_members[p_slot];
	if (member.emotes >= 0 && p_count != member.emotes) {
		Screen::ShowEmote(p_slot, p_emote);
	}
	member.emotes = p_count;
}

void Receive()
{
	static unsigned char data[Net::c_maxSize + 1];
	int size, peer;
	if (!s_link) {
		return;
	}
	s_link->Pump();
	while (s_link && (size = s_link->Receive(peer, data, sizeof(data))) > 0) {
		sHeader header;
		if (size < (int) sizeof(header) || size > Net::c_maxSize) {
			continue;
		}
		memcpy(&header, data, sizeof(header));
		if (header.magic != c_magic || header.type >= eMessageCount) {
			continue;
		}
		cIn in(data + sizeof(header), size - (int) sizeof(header));
		switch (header.type) {
		case eHello:
			OnHello(peer, in);
			continue;
		case eKnock:
			OnKnock(peer, header.from, header.room, in);
			continue;
		case eWelcome:
			OnWelcome(peer, header.from, header.room, in);
			continue;
		case eRefuse:
			OnRefuse(peer, header.from, header.room, in);
			continue;
		}
		if (s_me < 0 || header.room != s_room) {
			continue;
		}
		if (s_link->State(peer) == Net::ePeerCalling) {
			// He thinks he is in this room, and is not any more.
			unsigned int now = Now();
			if (now - s_outAt[peer] > 300) {
				s_outAt[peer] = now;
				Refuse(peer, eOut);
			}
			continue;
		}
		int from = Slot(peer);
		if (from < 0 || from != header.from) {
			continue;
		}
		Heard(from);
		switch (header.type) {
		case eRoster:
			OnRoster(from, in);
			break;
		case eState:
			OnState(from, in);
			break;
		case eLoadout:
			OnLoadout(from, in);
			break;
		case eStart:
			s_events.start(from, in);
			break;
		case eAccept:
			s_events.accept(from, in);
			break;
		case eLaunch:
			s_events.launch(from, in);
			break;
		case eInput:
			s_events.input(from, in);
			break;
		case eHere:
			OnHere(from, in);
			break;
		case eWatch:
			s_events.watch(from, in);
			break;
		case eBrief:
			s_events.brief(from, in);
			break;
		case eHistory:
			s_events.history(from, in);
			break;
		case eBye:
			if (in.Done()) {
				Lobby::State().players[from].left = 1;
				s_goodbye = from;
				Remove(from);
				s_goodbye = -1;
			}
			break;
		}
	}
}

// The leader's list of who is here, and the knocking of two who do not hear each other yet. -> 1: they do
static int Introduce(int p_to)
{
	const sMember& member = s_members[p_to];
	int i;
	if (s_leader == s_me) {
		unsigned int present = 0;
		cOut roster;
		for (i = 0; i < c_players; i++) {
			present |= (unsigned int) s_members[i].present << i;
		}
		roster.Long(s_serial);
		roster.Byte(present);
		for (i = 0; i < c_players; i++) {
			roster.Long(s_members[i].id);
		}
		for (i = 0; i < c_players; i++) {
			unsigned char contact[Net::c_contactSize] = {0};
			if (s_members[i].present && i != s_me) {
				s_link->Contact(s_members[i].peer, contact);
			}
			roster.Bytes(contact, sizeof(contact));
		}
		Send(p_to, eRoster, roster);
	}
	if (!member.linked && s_members[s_me].id) {
		cOut knock;
		knock.Long(s_members[s_me].id);
		Send(p_to, eKnock, knock);
	}
	return member.linked;
}

void RaceFrame(unsigned int p_now, unsigned int p_racers)
{
	static unsigned int s_introduced;
	if (!s_link || s_me < 0) {
		return;
	}
	if (s_link->ByCode()) {
		s_link->Lead(s_leader == s_me ? -1 : s_members[s_leader].peer);
	}
	int i, others = 0;
	for (i = 0; i < c_players; i++) {
		const sMember& member = s_members[i];
		if (!member.present || i == s_me || (p_racers >> i & 1)) {
			continue;
		}
		int silent = (int) (p_now - member.heard);
		if (s_leader == s_me ? silent > c_loading : i == s_leader && silent > 10000) {
			if (s_leader == s_me) {
				Drop(i, eOut);
			}
			else {
				Remove(i);
			}
			continue;
		}
		others = 1;
	}
	if (p_now - s_lastSent < c_every) {
		return;
	}
	s_lastSent = p_now;
	// The racers need the list too: who comes in calls them, and they him.
	int introduce = others || p_now - s_introduced > 1000;
	if (introduce) {
		s_introduced = p_now;
	}
	for (i = 0; i < c_players; i++) {
		if (!s_members[i].present || i == s_me || s_members[i].peer < 0) {
			continue;
		}
		if ((!introduce || Introduce(i)) && !(p_racers >> i & 1)) {
			cOut here;
			here.Long(s_events.starting());
			here.Byte(s_leader);
			here.Byte(s_events.state());
			WriteEmote(here);
			Send(i, eHere, here);
		}
	}
}

void SendStates(unsigned int p_now, int p_force)
{
	Lobby::sState& lobby = Lobby::State();
	if (memcmp((const void*) &s_sent, (const void*) &lobby.players[s_me].loadout, sizeof(s_sent))) {
		memcpy((void*) &s_sent, (const void*) &lobby.players[s_me].loadout, sizeof(s_sent));
		s_revision++;
	}
	if (!p_force && p_now - s_lastSent < c_every) {
		return;
	}
	s_lastSent = p_now;
	const Lobby::sPlayer& me = lobby.players[s_me];
	unsigned int links = 0;
	int i;
	for (i = 0; i < c_players; i++) {
		links |= (unsigned int) (s_members[i].present && s_members[i].linked) << i;
	}
	for (int to = 0; to < c_players; to++) {
		sMember& member = s_members[to];
		if (!member.present || to == s_me || member.peer < 0) {
			continue;
		}
		if (!Introduce(to)) {
			continue;
		}
		cOut state;
		state.Long(p_now);
		state.Long(member.sendMs);
		state.Short(member.sendAt ? p_now - member.sendAt : 0);
		state.Long(s_serial);
		state.Byte(s_leader);
		state.Byte(links);
		state.Byte(me.ready);
		state.Byte(me.round);
		state.Short(me.rating);
		for (i = 0; i < tTourCardCount; i++) {
			state.Byte(me.cards[i]);
		}
		state.Long(s_revision);
		state.Long(lobby.players[to].known ? member.revision : 0);
		state.Long(s_events.starting());
		WriteEmote(state);
		state.Byte(s_leader == s_me);
		if (s_leader == s_me) {
			state.Bytes(&lobby.series, sizeof(lobby.series));
		}
		Send(to, eState, state);
		if (member.ack != s_revision) {
			cOut loadout;
			loadout.Long(s_revision);
			loadout.Bytes(&s_sent, sizeof(s_sent));
			Send(to, eLoadout, loadout);
		}
	}
}

void Frame(unsigned int p_now)
{
	Lobby::sState& lobby = Lobby::State();
	if (g_noteUntil && p_now > g_noteUntil) {
		Note(0, 0);
	}
	if (s_link->ByCode()) {
		// Time in which this program stood still (a computer that slept, a page the browser stopped) is nobody's silence;
		// nor that in which a player reads what the page asks.
		if (s_ran && (s_link->Pending(1) || p_now - s_ran > 2000)) {
			s_since += p_now - s_ran;
		}
		s_ran = p_now;
		int final;
		const char* trouble = s_link->Trouble(final);
		if (trouble && (s_me < 0 || Count() < 2) && !s_final) {
			s_final = final;
			Note(trouble, final ? 0 : 1500);
			Lobby::State().detail = Readout();
		}
		lobby.room = s_link->Code();
		if (!s_inside && !s_final) {
			// No waiting without end.
			unsigned int since = p_now - s_since;
			if ((int) since > (s_link->Known() ? c_enterTime : c_serviceTime)) {
				s_final = 1;
				Note(s_link->Known() ? "CANNOT CONNECT TO THIS ROOM" : "THE ROOM SERVER DOES NOT ANSWER", 0);
			}
		}
		if (s_me >= 0) {
			s_link->Lead(s_leader == s_me ? -1 : s_members[s_leader].peer);
		}
		else {
			// Whoever we reached first may be on the way in like us and never answer: the leader before all others then.
			static int s_asked;
			static unsigned int s_askedAt;
			if (s_called < 0 || s_link->State(s_called) != Net::ePeerOpen || (s_called == s_asked && p_now - s_askedAt > 1000)) {
				s_called = s_link->Leader();
				s_askedAt = p_now;
			}
			if (s_called != s_asked) {
				s_asked = s_called;
				s_askedAt = p_now;
			}
		}
	}
	lobby.me = s_me < 0 ? 0 : s_me;
	lobby.leader = s_leader;
	s_inside = s_me >= 0 && (s_inside || !s_link->ByCode() || s_link->Known());
	lobby.connected = s_inside;
	if (s_me < 0) {
		if (!s_final && s_called >= 0 && p_now - s_lastSent > c_every) {
			s_lastSent = p_now;
			cOut out;
			out.Long(s_setup.version);
			out.Bytes(s_setup.data, sizeof(s_setup.data));
			out.Bytes(s_key, sizeof(s_key));
			SendPeer(s_called, eHello, out);
		}
		return;
	}
	if (lobby.promote >= 0) {
		if (s_leader == s_me && lobby.promote < c_players && lobby.promote != s_me && s_members[lobby.promote].linked) {
			s_leader = lobby.promote;
			s_serial++;
			s_lastRoster = p_now;
			Log("player %d leads now", s_leader + 1);
		}
		lobby.promote = -1;
	}
	if (lobby.kick >= 0) {
		if (s_leader == s_me && lobby.kick < c_players) {
			Drop(lobby.kick, eKicked);
		}
		lobby.kick = -1;
	}
	int i;
	for (i = 0; i < c_players; i++) {
		sMember& member = s_members[i];
		lobby.players[i].linked = member.present && member.linked;
		lobby.players[i].rtt = member.rtt;
		if (!member.present || i == s_me) {
			continue;
		}
		if (p_now - member.heard > c_silence && (int) (p_now - member.heard) > 0) {
			if (s_leader == s_me) {
				Drop(i, eOut);
			}
			else if (i == s_leader) {
				Remove(i);
			}
		}
		else if (!member.linked && p_now - member.since > c_linkTime && i < s_me && s_leader != s_me) {
			// Both of a pair notice; the one who came last goes. (Slots are given from the lowest: the higher one, mostly.)
			char text[64];
			snprintf(text, sizeof(text), "CANNOT CONNECT TO PLAYER %d", i + 1);
			cOut out;
			SendAll(eBye, out);
			Lost(text, 1);
			return;
		}
	}
	if (s_leader != s_me && p_now - s_lastRoster > c_silence + 5000 && (int) (p_now - s_lastRoster) > 0) {
		Lost("LOST THE CONNECTION", 0);
		return;
	}
	if (!s_setup.host && Count() == 1 && !s_link->ByCode()) { // everybody has gone: call again; a code stays good
		Lost("THE OTHERS HAVE LEFT", 0);
		return;
	}
	SendStates(p_now, 0);
}
} // namespace Room
