// PLUS: netplay's datagrams (port/netplay.cpp), apart so that winsock's headers meet no game header.
#ifndef NETPLAY_SOCKET_H
#define NETPLAY_SOCKET_H

namespace NetSocket
{
// Binds p_bindIp (0: any) port p_port (0: any). 0 on failure.
int Open(const char* p_bindIp, int p_port);
void Close();
// The one peer this socket talks to. p_host is a name or a dotted address.
int SetPeer(const char* p_host, int p_port);
int HasPeer();
// Simulated link: every datagram sent is held p_lag ms plus up to p_jitter ms, and p_loss percent are dropped.
void Simulate(int p_lag, int p_jitter, int p_loss);
void Send(const void* p_data, int p_size);
// Sends the held datagrams that are due.
void Pump();
// The next datagram, its size; 0 when none. A host without a peer takes the first sender as its peer (Accept).
int Receive(void* p_data, int p_size);
void Reply(const void* p_data, int p_size); // to the sender of the last received datagram, peer or not
void Drop();   // no peer any more: anyone may be the next one
void Accept(); // the sender of the last received datagram becomes the peer
const char* PeerName();
} // namespace NetSocket

#endif
