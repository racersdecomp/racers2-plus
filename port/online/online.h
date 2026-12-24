// PLUS: what play by room code needs from the system: a WebSocket to the room service and WebRTC data channels to the other
// players (NETWORKING.md "Playing by room code"). Two implementations:
//   port/online/online.cpp     libdatachannel, in a shared library of its own beside the program (lr2online.dll, liblr2online.so)
//   port/web/web_online.cpp    the browser's own
//
// A library of its own because the program's `operator new` is the game's heap, which a rollback puts back and which is for
// one thread only: libdatachannel's C++ must have another. In the browser everything lives in JavaScript for the same reason.
// Plain C data only, no callbacks: Poll hands over what happened, in the thread that asks.
#ifndef PLUS_ONLINE_H
#define PLUS_ONLINE_H

namespace Online
{
enum { c_version = 2, c_maxText = 8192 }; // no event is larger

enum eEvent {
	eNothing,
	eSocketOpen,
	eSocketText,
	eSocketClosed, // data: why, for the log
	eDescription,  // of a connection of ours, for the other side: "offer" or "answer", a line end, the SDP
	eCandidate,    // the same: the mid, a line end, the candidate
	eOpen,         // the channel is there. data: how, for the log: "host", "srflx", "relay" ...
	eMessage,
	eClosed,       // it failed or the other side ended it; nothing more comes from it
	eStage         // how far it is, one byte: '0' the other side's description is taken in, '1' a network path is found, '2' it is encrypted;
	               // 'n' or 'f': the other's hidden local name was not found (yet), or found. Only a browser tells
};

struct sEvent {
	int type;
	int connection; // Connect's number; 0: the socket
	int size;       // of the data; a 0 follows it
};

struct sApi {
	int version;
	// One socket at a time. p_authorities: a file of root certificates for wss, or 0.
	void (*Socket)(const char* p_url, const char* p_authorities);
	void (*SocketSend)(const char* p_text);
	void (*SocketClose)();
	// p_servers: STUN and TURN servers, one a line, "URL" or "URL USER PASSWORD". p_offer: this side makes the channel. p_address: only
	// from this address, or 0. -> its number, from 1, never used twice; 0: no
	int (*Connect)(const char* p_servers, int p_offer, const char* p_address);
	void (*Describe)(int p_connection, const char* p_type, const char* p_sdp);
	void (*Candidate)(int p_connection, const char* p_mid, const char* p_candidate);
	void (*Disconnect)(int p_connection); // no more events from it
	// 0: not sent, because what was sent before has not left yet. It may get lost, or overtake another one.
	int (*Send)(int p_connection, const void* p_data, int p_size);
	int (*Poll)(sEvent& p_event, void* p_data, int p_size); // 0: nothing happened
	void (*Shutdown)(); // everything ends; what was sent goes out first
};

// Browser only (NETWORKING.md "Two players on one network"): the page explains why this player's address is hidden and offers the permission that shows
// it, with its Module.askForAddress. Ask: 0 if the page has none.
enum eAnswer { eAskNothing, eAskOpen, eAskYes, eAskNo };
int Ask();
int Answer();
void AskNoMore(); // it is settled, or the room is left
// Browser only: two games of different builds met in the room p_code. The page looks for a newer version of itself, with its Module.otherBuild.
void OtherBuild(const char* p_code, int p_leads);

const sApi* Get(); // 0: it is not there (port/netplay_rtc.cpp; port/web/web_online.cpp)
} // namespace Online

#endif
