// PLUS: netplay's transport over UDP (IPv4), its simulated link, and what netplay asks of the system: Winsock and Windows,
// or a POSIX system. (WIN32 is defined in every build; _WIN32 only by a compiler for Windows.)
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen;
#define RtlGenRandom SystemFunction036
extern "C" BOOLEAN NTAPI RtlGenRandom(PVOID p_out, ULONG p_size); // advapi32
#else
#ifdef __EMSCRIPTEN__
#include <emscripten/em_asm.h>
#else
#include <link.h>
#include <sys/random.h>
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int SOCKET;
typedef socklen_t socklen;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif

#include "netplay_transport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Net
{

// --- the simulated link

cTransport::cTransport() : m_sent(0), m_sentBytes(0), m_lag(0), m_jitter(0), m_loss(0), m_random(0x2545f491)
{
	memset(m_queue, 0, sizeof(m_queue));
}

unsigned int cTransport::Random(unsigned int p_below)
{
	m_random ^= m_random << 13;
	m_random ^= m_random >> 17;
	m_random ^= m_random << 5;
	return p_below ? m_random % p_below : 0;
}

void cTransport::Simulate(int p_lag, int p_jitter, int p_loss)
{
	m_lag = p_lag;
	m_jitter = p_jitter;
	m_loss = p_loss;
	m_random ^= NetSystem::Seed() | 1;
	if (!m_random) {
		m_random = 1;
	}
}

void cTransport::Send(int p_peer, const void* p_data, int p_size)
{
	if (p_size < 1 || p_size > c_maxSize || State(p_peer) != ePeerOpen) {
		return;
	}
	m_sent++;
	m_sentBytes += p_size;
	if ((int) Random(100) < m_loss) {
		return;
	}
	if (!m_lag && !m_jitter) {
		Transmit(p_peer, p_data, p_size);
		return;
	}
	for (int i = 0; i < c_held; i++) {
		if (!m_queue[i].size) {
			m_queue[i].due = (unsigned int) NetSystem::Ms() + m_lag + Random(m_jitter + 1);
			m_queue[i].peer = p_peer;
			m_queue[i].size = p_size;
			memcpy(m_queue[i].data, p_data, p_size);
			return;
		}
	}
}

void cTransport::Drop(int p_peer)
{
	for (int i = 0; i < c_held; i++) {
		if (m_queue[i].size && m_queue[i].peer == p_peer) {
			Transmit(p_peer, m_queue[i].data, m_queue[i].size); // the last words
			m_queue[i].size = 0;
		}
	}
	Forget(p_peer);
}

void cTransport::Pump()
{
	unsigned int now = (unsigned int) NetSystem::Ms();
	for (int i = 0; i < c_held; i++) {
		if (m_queue[i].size && (int) (now - m_queue[i].due) >= 0) {
			Transmit(m_queue[i].peer, m_queue[i].data, m_queue[i].size);
			m_queue[i].size = 0;
		}
	}
	Poll();
}

// --- UDP

namespace
{
enum { c_budget = 1024 }; // datagrams read between two Polls

int LastErrorIsTooBig()
{
#ifdef _WIN32
	return WSAGetLastError() == WSAEMSGSIZE;
#else
	return 0; // the rest is cut off without an error; the size is checked by netplay
#endif
}

// "address:port", "address" or ":port". 0 if the name is unknown.
int Resolve(const char* p_where, sockaddr_in& p_out)
{
	char name[128];
	snprintf(name, sizeof(name), "%s", p_where ? p_where : "");
	memset(&p_out, 0, sizeof(p_out));
	p_out.sin_family = AF_INET;
	p_out.sin_addr.s_addr = htonl(INADDR_ANY);
	char* colon = strrchr(name, ':');
	if (colon) {
		*colon = 0;
		p_out.sin_port = htons((unsigned short) atoi(colon + 1));
	}
	if (name[0]) {
		p_out.sin_addr.s_addr = inet_addr(name);
		if (p_out.sin_addr.s_addr == INADDR_NONE) {
			hostent* entry = gethostbyname(name);
			if (!entry || entry->h_addrtype != AF_INET) {
				return 0;
			}
			memcpy(&p_out.sin_addr, entry->h_addr_list[0], 4);
		}
	}
	return 1;
}

class cUdp : public cTransport {
public:
	cUdp() : m_socket(INVALID_SOCKET), m_budget(0) { memset(m_peers, 0, sizeof(m_peers)); }

	int Host(const char* p_where) { return Open(p_where); }

	int Join(const char* p_where, const char* p_from)
	{
		if (!Open(p_from) || !Resolve(p_where, m_peers[0].address)) {
			return 0;
		}
		m_peers[0].state = ePeerOpen;
		return 1;
	}

	void Close()
	{
		if (m_socket != INVALID_SOCKET) {
			closesocket(m_socket);
			m_socket = INVALID_SOCKET;
#ifdef _WIN32
			WSACleanup();
#endif
		}
		memset(m_peers, 0, sizeof(m_peers));
	}

	ePeer State(int p_peer) const { return p_peer >= 0 && p_peer < c_maxPeers ? m_peers[p_peer].state : ePeerNone; }

	const char* Name(int p_peer) const
	{
		static char name[64];
		const sockaddr_in& address = m_peers[p_peer].address;
		snprintf(name, sizeof(name), "%s:%d", inet_ntoa(address.sin_addr), ntohs(address.sin_port));
		return name;
	}

	void Accept(int p_peer)
	{
		if (State(p_peer) == ePeerCalling) {
			m_peers[p_peer].state = ePeerOpen;
		}
	}

	void Refuse(int p_peer, const void* p_data, int p_size)
	{
		if (State(p_peer) == ePeerCalling) {
			if (p_size) {
				Put(m_peers[p_peer].address, p_data, p_size);
			}
			m_peers[p_peer].state = ePeerNone;
		}
	}

	void Forget(int p_peer)
	{
		if (State(p_peer) != ePeerNone) {
			m_peers[p_peer].state = ePeerNone;
		}
	}

	void Contact(int p_peer, unsigned char* p_out) const
	{
		memset(p_out, 0, c_contactSize);
		if (State(p_peer) != ePeerNone) {
			memcpy(p_out, &m_peers[p_peer].address.sin_addr, 4);
			memcpy(p_out + 4, &m_peers[p_peer].address.sin_port, 2);
		}
	}

	int Call(const unsigned char* p_contact)
	{
		sockaddr_in to;
		memset(&to, 0, sizeof(to));
		to.sin_family = AF_INET;
		memcpy(&to.sin_addr, p_contact, 4);
		memcpy(&to.sin_port, p_contact + 4, 2);
		if (!to.sin_port || !to.sin_addr.s_addr) {
			return -1;
		}
		int peer = Find(to);
		if (peer >= 0) {
			m_peers[peer].state = ePeerOpen;
		}
		return peer;
	}

	int Receive(int& p_peer, void* p_data, int p_size)
	{
		// Anyone can send here: a flood must not keep the game in this loop, and an empty or oversized datagram must not
		// hide the ones behind it.
		for (; m_socket != INVALID_SOCKET && m_budget > 0; m_budget--) {
			sockaddr_in from;
			socklen length = sizeof(from);
			int size = (int) recvfrom(m_socket, (char*) p_data, p_size, 0, (sockaddr*) &from, &length);
			if (size < 0 && !LastErrorIsTooBig()) {
#ifndef _WIN32
				if (errno == ECONNREFUSED || errno == EINTR) {
					continue;
				}
#endif
				return 0;
			}
			if (size <= 0) {
				continue;
			}
			p_peer = Find(from);
			if (p_peer >= 0) {
				m_budget--;
				return size;
			}
		}
		return 0;
	}

	void Transmit(int p_peer, const void* p_data, int p_size)
	{
		if (State(p_peer) == ePeerOpen) {
			Put(m_peers[p_peer].address, p_data, p_size);
		}
	}

	void Poll() { m_budget = c_budget; }

private:
	struct sPeer {
		ePeer state;
		sockaddr_in address;
	};

	int Open(const char* p_bind)
	{
#ifdef _WIN32
		WSADATA data;
		if (WSAStartup(MAKEWORD(2, 2), &data)) {
			return 0;
		}
#endif
		m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		sockaddr_in local;
		if (m_socket == INVALID_SOCKET || !Resolve(p_bind, local) || bind(m_socket, (const sockaddr*) &local, sizeof(local))) {
			Close();
			return 0;
		}
#ifdef _WIN32
		u_long nonblocking = 1;
		ioctlsocket(m_socket, FIONBIO, &nonblocking);
		// Windows reports a closed port at the other end as an error of the next receive; not wanted.
		BOOL report = FALSE;
		DWORD bytes = 0;
		WSAIoctl(m_socket, _WSAIOW(IOC_VENDOR, 12) /* SIO_UDP_CONNRESET */, &report, sizeof(report), 0, 0, &bytes, 0, 0);
#else
		fcntl(m_socket, F_SETFL, fcntl(m_socket, F_GETFL, 0) | O_NONBLOCK);
		fcntl(m_socket, F_SETFD, FD_CLOEXEC);
#endif
		return 1;
	}

	// The sender's place; a stranger gets the one for callers (the first free place, or the last caller's: one at a time),
	// if there is one.
	int Find(const sockaddr_in& p_from)
	{
		int calling = -1;
		for (int i = 0; i < c_maxPeers; i++) {
			sPeer& peer = m_peers[i];
			if (peer.state != ePeerNone && peer.address.sin_addr.s_addr == p_from.sin_addr.s_addr &&
				peer.address.sin_port == p_from.sin_port) {
				return i;
			}
			if (peer.state == ePeerCalling || (peer.state == ePeerNone && calling < 0)) {
				calling = i;
			}
		}
		if (calling < 0) {
			return -1;
		}
		m_peers[calling].state = ePeerCalling;
		m_peers[calling].address = p_from;
		return calling;
	}

	void Put(const sockaddr_in& p_to, const void* p_data, int p_size)
	{
		if (m_socket != INVALID_SOCKET) {
			sendto(m_socket, (const char*) p_data, p_size, 0, (const sockaddr*) &p_to, sizeof(p_to));
		}
	}

	SOCKET m_socket;
	int m_budget;
	sPeer m_peers[c_maxPeers];
};
} // namespace

cTransport* UdpTransport()
{
	// Not from new: that is the game's heap, which is rolled back.
	static cUdp s_udp;
	return &s_udp;
}
} // namespace Net

namespace NetSystem
{
#ifdef _WIN32
double Ms()
{
	static LARGE_INTEGER frequency, start;
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	if (!frequency.QuadPart) {
		QueryPerformanceFrequency(&frequency);
		start = now;
	}
	return (now.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart + 1000.0;
}

unsigned int Seed()
{
	return (unsigned int) GetTickCount() * 2654435761u + GetCurrentProcessId();
}

void Random(void* p_out, int p_size)
{
	RtlGenRandom(p_out, p_size);
}

unsigned char* ImageBase()
{
	return (unsigned char*) GetModuleHandleA(0);
}

void BesideProgram(char* p_path, int p_size, const char* p_name)
{
	wchar_t program[1024];
	BOOL lost = FALSE;
	GetModuleFileNameW(0, program, 1024);
	int length = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, program, -1, p_path, p_size, 0, &lost) - 1;
	if (lost && GetShortPathNameW(program, program, 1024)) { // a folder with letters that fopen cannot name
		length = WideCharToMultiByte(CP_ACP, 0, program, -1, p_path, p_size, 0, 0) - 1;
	}
	while (length > 0 && p_path[length - 1] != '\\') {
		length--;
	}
	snprintf(p_path + length, p_size - length, "%s", p_name);
}

void TempPath(char* p_path, int p_size, const char* p_name)
{
	int length = (int) GetTempPathA(p_size, p_path);
	snprintf(p_path + length, p_size - length, "%s", p_name);
}

void Vanish()
{
	TerminateProcess(GetCurrentProcess(), 0);
}
#else
double Ms()
{
	static timespec start;
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	if (!start.tv_sec && !start.tv_nsec) {
		start = now;
	}
	return (double) (now.tv_sec - start.tv_sec) * 1000.0 + (double) (now.tv_nsec - start.tv_nsec) / 1000000.0 + 1000.0;
}

unsigned int Seed()
{
	timespec now;
	clock_gettime(CLOCK_REALTIME, &now);
	return ((unsigned int) now.tv_sec * 1000u + (unsigned int) (now.tv_nsec / 1000000)) * 2654435761u + (unsigned int) getpid();
}

void Random(void* p_out, int p_size)
{
#ifdef __EMSCRIPTEN__
	if (getentropy(p_out, p_size)) {
#else
	if (getrandom(p_out, p_size, 0) != p_size) {
#endif
		unsigned int seed = Seed();
		memcpy(p_out, &seed, p_size < 4 ? p_size : 4);
	}
}

unsigned char* ImageBase()
{
#ifdef __EMSCRIPTEN__
	return 0; // the addresses are the memory's own
#else
	extern const char start[] __asm__("__executable_start"); // lld's
	return (unsigned char*) start;
#endif
}

void BesideProgram(char* p_path, int p_size, const char* p_name)
{
#ifdef __EMSCRIPTEN__
	int length = snprintf(p_path, p_size, "/"); // shell.html puts it there
#else
	int length = (int) readlink("/proc/self/exe", p_path, p_size - 1);
#endif
	length = length < 0 ? 0 : length;
	while (length && p_path[length - 1] != '/') {
		length--;
	}
	snprintf(p_path + length, p_size - length, "%s", p_name);
}

void TempPath(char* p_path, int p_size, const char* p_name)
{
	const char* dir = getenv("TMPDIR");
	snprintf(p_path, p_size, "%s/%s", dir && *dir ? dir : "/tmp", p_name);
}

void Vanish()
{
#ifdef __EMSCRIPTEN__
	EM_ASM({ location.href = "about:blank"; });
#endif
	_exit(0);
}
#endif
} // namespace NetSystem
