// PLUS: how netplay's datagrams (port/netplay.cpp) reach the other players. No game or system header here.
//
// The interface asks only for what a WebRTC data channel with {ordered: false, maxRetransmits: 0} also gives: whole messages
// of up to c_maxSize bytes that may be lost, doubled or come in another order, and a list of peers that come and go. Two
// implementations: UDP, by address (netplay_socket.cpp), and WebRTC, by room code (netplay_rtc.cpp).
#ifndef NETPLAY_TRANSPORT_H
#define NETPLAY_TRANSPORT_H

namespace Net
{
enum { c_maxSize = 1100, c_maxPeers = 9 }; // the seven others, and room for callers
enum { c_contactSize = 8 };

enum ePeer {
	ePeerNone,    // the place is free
	ePeerCalling, // somebody asks to get in: Accept or Refuse
	ePeerOpen     // datagrams go both ways
};

class cTransport {
public:
	virtual ~cTransport() {}

	// p_where: the implementation's own (UDP: "address:port"; WebRTC: a room code). 0 on failure.
	virtual int Host(const char* p_where) = 0; // listen for callers
	virtual int Join(const char* p_where, const char* p_from) = 0; // call somebody who hosts: peer 0. Others may call here too
	virtual void Close() = 0;

	virtual ePeer State(int p_peer) const = 0;
	virtual const char* Name(int p_peer) const = 0; // for the log
	virtual void Accept(int p_peer) = 0;            // the caller becomes a peer
	virtual void Refuse(int p_peer, const void* p_data, int p_size) = 0; // one last datagram to a caller, whose place is free then
	void Drop(int p_peer); // the place is free; what is held for it goes nowhere

	// Everybody talks to everybody. The room's leader sees where a player is (c_contactSize bytes, for the others only) and tells
	// the rest, who call there. By room code the contact is the player's number in the room service, and the call only says
	// that he belongs here: the connection is made without it.
	virtual void Contact(int p_peer, unsigned char* p_out) const = 0;
	virtual int Call(const unsigned char* p_contact) = 0; // the peer, open, or -1

	// The next datagram and who sent it (open or calling); 0 when there is none, or none for now: a flood must not hold the
	// game. Never waits.
	virtual int Receive(int& p_peer, void* p_data, int p_size) = 0;
	virtual void Transmit(int p_peer, const void* p_data, int p_size) = 0;
	virtual void Poll() = 0; // once or more a frame
	virtual void Forget(int p_peer) = 0;

	// By room code only: what the room service and this player's room have to tell each other.
	virtual int ByCode() const { return 0; }
	virtual const char* Code() const { return ""; }  // the room's, once there is one
	virtual int Known() const { return 1; }          // the service has let this player in
	virtual int Leader() { return -1; }              // whom a stranger should ask: open, or -1: nobody yet
	virtual void Lead(int p_peer) {}                 // who leads now; -1: this player. As often as you like
	virtual void Evict(int p_peer) {}                // he is out of the room: the service lets go of him too
	virtual const char* Trouble(int& p_final) { return 0; } // what went wrong, for the player; final: it will not get better
	virtual int Pending(int p_mayAsk) { return 0; }  // a player, here or there, is asked for a permission that may help: no time runs out. p_mayAsk: here too
	virtual void OtherBuild(int p_leads) {}          // the other one's game is of another build. A browser's page may have the new one
	virtual const char* Readout() { return ""; }     // of the last pair that did not connect: how far it came, what each side had. No addresses

	unsigned int m_sent, m_sentBytes; // what the game sent, before the simulated loss

	// --- What every implementation shares: the simulated link, on the sending side. Each datagram is held p_lag ms plus up to
	// p_jitter ms, and p_loss percent are dropped.
	cTransport();
	void Simulate(int p_lag, int p_jitter, int p_loss);
	void Send(int p_peer, const void* p_data, int p_size);
	void Pump(); // sends the held datagrams that are due, and Poll

private:
	enum { c_held = 2048 };
	struct sHeld {
		unsigned int due;
		int peer, size; // size 0: free
		unsigned char data[c_maxSize];
	};
	unsigned int Random(unsigned int p_below);

	int m_lag, m_jitter, m_loss;
	unsigned int m_random; // the simulator's own: nothing of the game's
	sHeld m_queue[c_held];
};

cTransport* UdpTransport();
cTransport* RtcTransport();
int CanPlayByCode(); // the library is there and a room service is known
} // namespace Net

namespace Net
{
// The room service's address, without a slash at its end; "" if there is none. In this order.
enum eRooms { eRooms_Switch, eRooms_Environment, eRooms_Player /* the launcher, plus.cfg */, eRooms_BuiltIn };
const char* RoomService(eRooms* p_from = 0);
const char* Invite(); // the page that opens a room of this service, the code goes behind it; "" if there is none
// 0: this is a script's run (a replay, the test harness, "/netkeys", "/netauto", "/netbot") and the room service is not on this
// computer. Tests must never reach the real one, whatever they press.
int MayAskRooms();
} // namespace Net

// What netplay asks of the system besides.
namespace NetSystem
{
double Ms(); // the real clock (the test harness replaces Platform's), from about 1000 on
unsigned int Seed(); // another number in each run
void Random(void* p_out, int p_size); // that nobody can guess
unsigned char* ImageBase(); // where the program was loaded: netplay_ranges.txt counts from there
void BesideProgram(char* p_path, int p_size, const char* p_name);
void TempPath(char* p_path, int p_size, const char* p_name);
void Vanish(); // ends the process at once, without a word to anybody
} // namespace NetSystem

#endif
