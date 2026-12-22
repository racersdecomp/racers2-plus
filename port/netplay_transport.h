// PLUS: how netplay's datagrams (port/netplay.cpp) reach the other players. No game or system header here.
//
// The interface asks only for what a WebRTC data channel with {ordered: false, maxRetransmits: 0} also gives: whole messages
// of up to c_maxSize bytes that may be lost, doubled or come in another order, and a list of peers that come and go. UDP is
// the one implementation today (netplay_socket.cpp); NETWORKING.md "The WebRTC transport" has the plan for the next.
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

	// p_where: the implementation's own (UDP: "address:port"; a room code later). 0 on failure.
	virtual int Host(const char* p_where) = 0; // listen for callers
	virtual int Join(const char* p_where, const char* p_from) = 0; // call somebody who hosts: peer 0. Others may call here too
	virtual void Close() = 0;

	virtual ePeer State(int p_peer) const = 0;
	virtual const char* Name(int p_peer) const = 0; // for the log
	virtual void Accept(int p_peer) = 0;            // the caller becomes a peer
	virtual void Refuse(int p_peer, const void* p_data, int p_size) = 0; // one last datagram to a caller, whose place is free then
	void Drop(int p_peer); // the place is free; what is held for it goes nowhere

	// Everybody talks to everybody. The room's leader sees where a player is (c_contactSize bytes, for the others only) and tells
	// the rest, who call there. A rendezvous server makes both needless: then a peer is there without a call.
	virtual void Contact(int p_peer, unsigned char* p_out) const = 0;
	virtual int Call(const unsigned char* p_contact) = 0; // the peer, open, or -1

	// The next datagram and who sent it (open or calling); 0 when there is none, or none for now: a flood must not hold the
	// game. Never waits.
	virtual int Receive(int& p_peer, void* p_data, int p_size) = 0;
	virtual void Transmit(int p_peer, const void* p_data, int p_size) = 0;
	virtual void Poll() = 0; // once or more a frame
	virtual void Forget(int p_peer) = 0;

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

cTransport* UdpTransport(); // the one there is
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
