// PLUS: netplay's datagrams: one UDP socket, one peer, and a link simulator on the sending side.
#include <winsock2.h>
#include <ws2tcpip.h>

#include "netplay_socket.h"

#include <stdio.h>
#include <string.h>

namespace
{
enum { c_held = 256, c_maxSize = 1200, c_budget = 256 };

struct sHeld {
	DWORD due;
	int size; // 0: free
	unsigned char data[c_maxSize];
};

SOCKET s_socket = INVALID_SOCKET;
sockaddr_in s_peer, s_last;
int s_hasPeer;
int s_budget; // datagrams still read before the next Pump
int s_lag, s_jitter, s_loss;
sHeld s_queue[c_held];
unsigned int s_random = 0x2545f491; // the simulator's own: nothing of the game's

unsigned int Random(unsigned int p_below)
{
	s_random ^= s_random << 13;
	s_random ^= s_random >> 17;
	s_random ^= s_random << 5;
	return p_below ? s_random % p_below : 0;
}

void Transmit(const void* p_data, int p_size)
{
	sendto(s_socket, (const char*) p_data, p_size, 0, (const sockaddr*) &s_peer, sizeof(s_peer));
}
} // namespace

namespace NetSocket
{

int Open(const char* p_bindIp, int p_port)
{
	WSADATA data;
	if (WSAStartup(MAKEWORD(2, 2), &data)) {
		return 0;
	}
	s_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s_socket == INVALID_SOCKET) {
		return 0;
	}
	sockaddr_in local;
	memset(&local, 0, sizeof(local));
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = p_bindIp && *p_bindIp ? inet_addr(p_bindIp) : htonl(INADDR_ANY);
	local.sin_port = htons((unsigned short) p_port);
	if (bind(s_socket, (const sockaddr*) &local, sizeof(local))) {
		Close();
		return 0;
	}
	u_long nonblocking = 1;
	ioctlsocket(s_socket, FIONBIO, &nonblocking);
	// Windows reports a closed port at the other end as an error of the next receive; not wanted.
	BOOL report = FALSE;
	DWORD bytes = 0;
	WSAIoctl(s_socket, _WSAIOW(IOC_VENDOR, 12) /* SIO_UDP_CONNRESET */, &report, sizeof(report), 0, 0, &bytes, 0, 0);
	s_random ^= GetCurrentProcessId() * 2654435761u;
	return 1;
}

void Close()
{
	if (s_socket != INVALID_SOCKET) {
		closesocket(s_socket);
		s_socket = INVALID_SOCKET;
		WSACleanup();
	}
}

int SetPeer(const char* p_host, int p_port)
{
	memset(&s_peer, 0, sizeof(s_peer));
	s_peer.sin_family = AF_INET;
	s_peer.sin_port = htons((unsigned short) p_port);
	s_peer.sin_addr.s_addr = inet_addr(p_host);
	if (s_peer.sin_addr.s_addr == INADDR_NONE) {
		hostent* entry = gethostbyname(p_host);
		if (!entry || entry->h_addrtype != AF_INET) {
			return 0;
		}
		memcpy(&s_peer.sin_addr, entry->h_addr_list[0], 4);
	}
	s_hasPeer = 1;
	return 1;
}

int HasPeer()
{
	return s_hasPeer;
}

void Simulate(int p_lag, int p_jitter, int p_loss)
{
	s_lag = p_lag;
	s_jitter = p_jitter;
	s_loss = p_loss;
}

void Send(const void* p_data, int p_size)
{
	if (s_socket == INVALID_SOCKET || !s_hasPeer || p_size > c_maxSize || (int) Random(100) < s_loss) {
		return;
	}
	if (!s_lag && !s_jitter) {
		Transmit(p_data, p_size);
		return;
	}
	for (int i = 0; i < c_held; i++) {
		if (!s_queue[i].size) {
			s_queue[i].due = GetTickCount() + s_lag + Random(s_jitter + 1);
			s_queue[i].size = p_size;
			memcpy(s_queue[i].data, p_data, p_size);
			return;
		}
	}
}

void Pump()
{
	s_budget = c_budget;
	DWORD now = GetTickCount();
	for (int i = 0; i < c_held; i++) {
		if (s_queue[i].size && (int) (now - s_queue[i].due) >= 0) {
			Transmit(s_queue[i].data, s_queue[i].size);
			s_queue[i].size = 0;
		}
	}
}

int Receive(void* p_data, int p_size)
{
	if (s_socket == INVALID_SOCKET) {
		return 0;
	}
	// Anyone can send here: a flood must not keep the game in this loop, and an empty or oversized datagram must not hide
	// the ones behind it.
	for (; s_budget > 0; s_budget--) {
		int length = sizeof(s_last);
		int size = recvfrom(s_socket, (char*) p_data, p_size, 0, (sockaddr*) &s_last, &length);
		if (size < 0 && WSAGetLastError() != WSAEMSGSIZE) {
			return 0;
		}
		if (size <= 0) {
			continue;
		}
		// Once there is a peer, anyone else is ignored.
		if (!s_hasPeer || (s_last.sin_addr.s_addr == s_peer.sin_addr.s_addr && s_last.sin_port == s_peer.sin_port)) {
			s_budget--;
			return size;
		}
	}
	return 0;
}

void Reply(const void* p_data, int p_size)
{
	if (s_socket != INVALID_SOCKET) {
		sendto(s_socket, (const char*) p_data, p_size, 0, (const sockaddr*) &s_last, sizeof(s_last));
	}
}

void Drop()
{
	s_hasPeer = 0;
}

void Accept()
{
	s_peer = s_last;
	s_hasPeer = 1;
}

const char* PeerName()
{
	static char name[64];
	snprintf(name, sizeof(name), "%s:%d", inet_ntoa(s_peer.sin_addr), ntohs(s_peer.sin_port));
	return name;
}

} // namespace NetSocket
