// PLUS: the room of a netplay session: who is in it, who leads it, and what the lobby's pages of eight players hold
// (NETWORKING.md "Plus: rollback netplay"). Everybody is connected with everybody; the leader admits players, hands the list
// of members round, chooses the races and starts them. Slots 0 to 7 stay a player's as long as he is there.
// The race itself is port/netplay.cpp. Nothing here is rolled back.
#ifndef NETPLAY_ROOM_H
#define NETPLAY_ROOM_H

#include "lobby.h"
#include "netplay_transport.h"

#include <string.h>

namespace Room
{
enum { c_players = Lobby::c_players };

enum eMessage {
	eHello,   // a stranger wants in: version, game data, key
	eWelcome, // the leader: your slot
	eRefuse,  // why not (eReason); eAskLeader has the leader's contact
	eRoster,  // the leader: who is in the room and where
	eKnock,   // between two members, until they hear each other
	eState,   // lobby: a member's choice and connection; the leader's has the series
	eLoadout, // a member's car and driver, until the other one has it
	eStart,   // the leader: this race, with these cars
	eAccept,  // ... which are the ones we have too
	eLaunch,  // the leader: all have accepted, load it
	eInput,   // the race
	eHere,    // during a race, between two who do not both drive in it: still there; which race, and whether it can be watched
	eWatch,   // who watches a race: what he has of it
	eBrief,   // ... he gets its start and a racer's car and driver
	eHistory, // ... and the controls of all, from the first tick on
	eBye,
	eMessageCount
};

enum eReason { eNotSameBuild, eOtherData, eFull, eBusy, eKicked, eAskLeader, eOut /* you are no longer in this room */, eReasonCount };

struct sHeader {
	unsigned short magic;
	unsigned char type, from;
	unsigned int room;
};

// Numbers go over the wire in the order of the little end, whatever is around them.
class cOut {
public:
	cOut() : size(sizeof(sHeader)) {}
	void Bytes(const void* p_data, int p_size)
	{
		if (size + p_size <= Net::c_maxSize) {
			memcpy(data + size, p_data, p_size);
		}
		size += p_size;
	}
	void Byte(int p_value) { unsigned char v = (unsigned char) p_value; Bytes(&v, 1); }
	void Short(unsigned int p_value) { unsigned short v = (unsigned short) p_value; Bytes(&v, 2); }
	void Long(unsigned int p_value) { Bytes(&p_value, 4); }

	int size; // more than c_maxSize: it is not sent
	unsigned char data[Net::c_maxSize];
};

// What came. Reading past the end gives zeros and `bad`.
class cIn {
public:
	cIn(const unsigned char* p_data, int p_size) : bad(0), at(p_data), left(p_size) {}
	void Bytes(void* p_out, int p_size)
	{
		if (p_size > left) {
			memset(p_out, 0, p_size);
			bad = 1;
			left = 0;
			return;
		}
		memcpy(p_out, at, p_size);
		at += p_size;
		left -= p_size;
	}
	int Byte() { unsigned char v; Bytes(&v, 1); return v; }
	unsigned int Short() { unsigned short v; Bytes(&v, 2); return v; }
	unsigned int Long() { unsigned int v; Bytes(&v, 4); return v; }
	int Done() const { return !bad && !left; } // all of it read, nothing behind it

	int bad;
	const unsigned char* at;
	int left;
};

struct sMember {
	int present;
	int peer;    // its place in the transport, -1: none yet
	int linked;  // datagrams come from it
	unsigned int id;            // tells a new player from the one before in this slot
	unsigned int since, heard;  // ms
	unsigned int sendMs, sendAt; // its last datagram's clock and ours when it came: the echo
	int rtt;     // ms, 0: not known
	int leader;  // whom it follows
	unsigned int links;   // the slots it is linked with
	unsigned int ack;     // the version of our loadout it has
	unsigned int revision; // the version of its loadout we have
	unsigned int starting; // the race it is about to start, 0: none
	int emotes;  // counts them, -1: not known yet
};

struct sSetup {
	int host;             // /host, else /join
	int byCode;           // through the room service (port/netplay_rtc.cpp), else over UDP
	unsigned int version; // the build
	unsigned int data[2]; // the game files
	const char* where;
	const char* bind;
};

// The race's side (port/netplay.cpp).
struct sEvents {
	int (*open)();  // no race about to start: a stranger may come in
	void (*start)(int p_from, cIn& p_in);
	void (*accept)(int p_from, cIn& p_in);
	void (*launch)(int p_from, cIn& p_in);
	void (*input)(int p_from, cIn& p_in);
	void (*left)(int p_slot);  // a member is gone; Leader() is the next one already
	void (*lost)();            // this player is no longer in the room
	unsigned int (*starting)();
	int (*inLobby)();
	int (*mayLead)(int p_slot); // he drives in the race that runs: such a player leads while there is one
	int (*state)();             // eCanJoin and eAway, of this player
	void (*here)(int p_from, unsigned int p_race, int p_state);
	void (*watch)(int p_from, cIn& p_in);
	void (*brief)(int p_from, cIn& p_in);
	void (*history)(int p_from, cIn& p_in);
};
enum { eCanJoin = 1 /* he drives, and can send the race to who wants to watch */, eAway = 2 /* not in the lobby */ };

int Open(const sSetup& p_setup, const sEvents& p_events); // 0: no
void Close(int p_say); // p_say: tell the others
int Me();              // the own slot, -1: not in a room
int Leader();
inline int Leads() { return Me() >= 0 && Leader() == Me(); }
int Count();
sMember& Member(int p_slot);
Net::cTransport* Link();
int Failed(); // not in a room, and nothing more will come of it: the note says why
int Inside(); // in a room; one opened by code: once it has its code

void Send(int p_slot, int p_type, cOut& p_out);
void SendAll(int p_type, cOut& p_out);
void Receive();
void Frame(unsigned int p_now); // in the lobby: calls, states, who is gone
void SendStates(unsigned int p_now, int p_force);
void RaceFrame(unsigned int p_now, unsigned int p_racers); // during a race; p_racers: slots whom the race itself keeps in touch with

void Drop(int p_slot, eReason p_why); // out of the room, and told so
int SaidBye(int p_slot);              // while sEvents::left is told of him: he left by himself
void Gone(int p_slot);                // the same without a word: the leader said so
void Leave();                         // this player is out of it, for whatever reason: from here on alone
void Resume();                        // back from a race: what was not heard meanwhile does not count
int AllLinked();                      // every member is linked with every other

void Emote(int p_emote);              // the own one
void ReadEmote(int p_slot, int p_count, int p_emote);
void WriteEmote(cOut& p_out);

const char* Readout(); // why the last pair by room code did not connect, in a few words; ""
void Note(const char* p_text, unsigned int p_ms); // the lobby's line about the connection; 0 ms: it stays
void Log(const char* p_format, ...);
extern unsigned int g_noteUntil;
void OpenLog(const char* p_path);
void LogRaw(const char* p_text);
} // namespace Room

#endif
