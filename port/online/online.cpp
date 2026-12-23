// PLUS: online.h with libdatachannel. Compiled into a shared library that exports lr2_online alone.
#include "online.h"

#include <rtc/rtc.hpp>

#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace
{
using namespace Online;

struct sHappened {
	int type, connection;
	std::string data;
};

struct sConnection {
	std::shared_ptr<rtc::PeerConnection> peer;
	std::shared_ptr<rtc::DataChannel> channel;
	bool open = false;
};

enum { c_waiting = 4096 }; // events; a flood of datagrams beyond that is lost, as datagrams are

// The library's threads touch these, under the lock; never the lock and a call into the library at once.
std::mutex g_lock;
std::deque<sHappened> g_events;
std::map<int, std::shared_ptr<sConnection>> g_connections;
std::shared_ptr<rtc::WebSocket> g_socket;
int g_socketNumber, g_last;

void Happened(int p_type, int p_connection, std::string p_data)
{
	std::lock_guard<std::mutex> lock(g_lock);
	if ((p_connection && !g_connections.count(p_connection)) || (p_type == eMessage && g_events.size() >= c_waiting) ||
		p_data.size() >= c_maxText) {
		return;
	}
	g_events.push_back({p_type, p_connection, std::move(p_data)});
}

std::shared_ptr<sConnection> Find(int p_connection)
{
	std::lock_guard<std::mutex> lock(g_lock);
	auto found = g_connections.find(p_connection);
	return found == g_connections.end() ? nullptr : found->second;
}

const char* Kind(rtc::Candidate::Type p_type)
{
	switch (p_type) {
	case rtc::Candidate::Type::Host:
		return "host";
	case rtc::Candidate::Type::ServerReflexive:
		return "srflx";
	case rtc::Candidate::Type::PeerReflexive:
		return "prflx";
	case rtc::Candidate::Type::Relayed:
		return "relay";
	default:
		return "?";
	}
}

void Watch(int p_connection, std::shared_ptr<rtc::DataChannel> p_channel, std::weak_ptr<rtc::PeerConnection> p_peer)
{
	p_channel->onOpen([p_connection, p_peer] {
		std::string how = "?";
		rtc::Candidate local, remote;
		if (auto peer = p_peer.lock(); peer && peer->getSelectedCandidatePair(&local, &remote)) {
			how = std::string(Kind(local.type())) + " " + Kind(remote.type());
		}
		{
			std::lock_guard<std::mutex> lock(g_lock);
			auto found = g_connections.find(p_connection);
			if (found == g_connections.end()) {
				return;
			}
			found->second->open = true;
		}
		Happened(eOpen, p_connection, how);
	});
	p_channel->onClosed([p_connection] { Happened(eClosed, p_connection, "channel"); });
	p_channel->onMessage([p_connection](rtc::message_variant p_data) {
		if (auto* bytes = std::get_if<rtc::binary>(&p_data)) {
			Happened(eMessage, p_connection, std::string((const char*) bytes->data(), bytes->size()));
		}
	});
}

void SocketClose()
{
	std::shared_ptr<rtc::WebSocket> socket;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		socket.swap(g_socket);
		g_socketNumber++;
	}
	if (socket) {
		socket->resetCallbacks();
		socket->close();
	}
}

void Socket(const char* p_url, const char* p_authorities)
{
	SocketClose();
	int number;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		number = g_socketNumber;
	}
	auto tell = [number](int p_type, std::string p_data) {
		{
			std::lock_guard<std::mutex> lock(g_lock);
			if (number != g_socketNumber) {
				return;
			}
		}
		Happened(p_type, 0, std::move(p_data));
	};
	try {
		rtc::WebSocketConfiguration configuration;
		if (p_authorities && *p_authorities) {
			configuration.caCertificatePemFile = p_authorities;
		}
		configuration.connectionTimeout = std::chrono::seconds(10);
		configuration.pingInterval = std::chrono::milliseconds(0); // the room answers our own, without waking
		configuration.maxMessageSize = c_maxText;
		auto socket = std::make_shared<rtc::WebSocket>(configuration);
		auto why = std::make_shared<std::string>("closed");
		socket->onOpen([tell] { tell(eSocketOpen, ""); });
		socket->onError([why](std::string p_error) { *why = p_error; });
		socket->onClosed([tell, why] { tell(eSocketClosed, *why); });
		socket->onMessage([tell](rtc::message_variant p_data) {
			if (auto* text = std::get_if<std::string>(&p_data)) {
				tell(eSocketText, *text);
			}
		});
		{
			std::lock_guard<std::mutex> lock(g_lock);
			g_socket = socket;
		}
		socket->open(p_url);
	}
	catch (const std::exception& error) {
		tell(eSocketClosed, error.what());
	}
}

void SocketSend(const char* p_text)
{
	std::shared_ptr<rtc::WebSocket> socket;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		socket = g_socket;
	}
	try {
		if (socket && socket->isOpen()) {
			socket->send(std::string(p_text));
		}
	}
	catch (const std::exception&) {
	}
}

int Connect(const char* p_servers, int p_offer, const char* p_address)
{
	try {
		rtc::Configuration configuration;
		std::string servers = p_servers ? p_servers : "";
		for (size_t at = 0; at < servers.size();) {
			size_t end = std::min(servers.find('\n', at), servers.size());
			std::string line = servers.substr(at, end - at);
			at = end + 1;
			size_t user = line.find(' '), password = user == std::string::npos ? user : line.find(' ', user + 1);
			try {
				rtc::IceServer server(line.substr(0, user));
				if (password != std::string::npos) {
					server.username = line.substr(user + 1, password - user - 1);
					server.password = line.substr(password + 1);
				}
				configuration.iceServers.push_back(server);
			}
			catch (const std::exception&) { // a kind this library does not know
			}
		}
		if (p_address && *p_address) {
			configuration.bindAddress = p_address;
		}
		auto connection = std::make_shared<sConnection>();
		auto peer = connection->peer = std::make_shared<rtc::PeerConnection>(configuration);
		int number;
		{
			std::lock_guard<std::mutex> lock(g_lock);
			number = ++g_last;
			g_connections[number] = connection;
		}
		peer->onLocalDescription([number](rtc::Description p_description) {
			Happened(eDescription, number, p_description.typeString() + "\n" + std::string(p_description));
		});
		peer->onLocalCandidate([number](rtc::Candidate p_candidate) {
			Happened(eCandidate, number, p_candidate.mid() + "\n" + p_candidate.candidate());
		});
		peer->onIceStateChange([number](rtc::PeerConnection::IceState p_state) {
			if (p_state == rtc::PeerConnection::IceState::Connected || p_state == rtc::PeerConnection::IceState::Completed) {
				Happened(eStage, number, "1");
			}
		});
		peer->onStateChange([number](rtc::PeerConnection::State p_state) {
			if (p_state == rtc::PeerConnection::State::Connected) {
				Happened(eStage, number, "2");
			}
			if (p_state == rtc::PeerConnection::State::Failed || p_state == rtc::PeerConnection::State::Closed) {
				Happened(eClosed, number, "connection");
			}
		});
		std::weak_ptr<rtc::PeerConnection> weak = peer;
		if (p_offer) {
			rtc::DataChannelInit init;
			init.reliability.unordered = true;
			init.reliability.maxRetransmits = 0;
			auto channel = peer->createDataChannel("lr2", init);
			{
				std::lock_guard<std::mutex> lock(g_lock);
				connection->channel = channel;
			}
			Watch(number, channel, weak);
		}
		else {
			peer->onDataChannel([number, weak](std::shared_ptr<rtc::DataChannel> p_channel) {
				{
					std::lock_guard<std::mutex> lock(g_lock);
					auto found = g_connections.find(number);
					if (found == g_connections.end() || found->second->channel) {
						return;
					}
					found->second->channel = p_channel;
				}
				Watch(number, p_channel, weak);
			});
		}
		return number;
	}
	catch (const std::exception&) {
		return 0;
	}
}

void Describe(int p_connection, const char* p_type, const char* p_sdp)
{
	auto connection = Find(p_connection);
	try {
		if (connection) {
			connection->peer->setRemoteDescription(rtc::Description(p_sdp, std::string(p_type)));
			Happened(eStage, p_connection, "0");
		}
	}
	catch (const std::exception& error) {
		Happened(eClosed, p_connection, error.what());
	}
}

void Candidate(int p_connection, const char* p_mid, const char* p_candidate)
{
	auto connection = Find(p_connection);
	try {
		if (connection) {
			connection->peer->addRemoteCandidate(rtc::Candidate(p_candidate, p_mid));
		}
	}
	catch (const std::exception&) { // one of a kind it does not know: the others may do
	}
}

void Disconnect(int p_connection)
{
	std::shared_ptr<sConnection> connection;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		auto found = g_connections.find(p_connection);
		if (found == g_connections.end()) {
			return;
		}
		connection = found->second;
		g_connections.erase(found);
		for (auto at = g_events.begin(); at != g_events.end();) {
			at = at->connection == p_connection ? g_events.erase(at) : at + 1;
		}
	}
	if (connection->channel) {
		connection->channel->resetCallbacks();
	}
	connection->peer->resetCallbacks();
	connection->peer->close();
}

int Send(int p_connection, const void* p_data, int p_size)
{
	std::shared_ptr<rtc::DataChannel> channel;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		auto found = g_connections.find(p_connection);
		if (found == g_connections.end() || !found->second->open) {
			return 0;
		}
		channel = found->second->channel;
	}
	try {
		return channel->bufferedAmount() == 0 && channel->isOpen() && channel->send((const std::byte*) p_data, p_size);
	}
	catch (const std::exception&) {
		return 0;
	}
}

int Poll(sEvent& p_event, void* p_data, int p_size)
{
	std::lock_guard<std::mutex> lock(g_lock);
	if (g_events.empty()) {
		return 0;
	}
	const sHappened& first = g_events.front();
	p_event.type = first.type;
	p_event.connection = first.connection;
	p_event.size = std::min((int) first.data.size(), p_size - 1);
	std::memcpy(p_data, first.data.data(), p_event.size);
	((char*) p_data)[p_event.size] = 0;
	g_events.pop_front();
	return 1;
}

void Shutdown()
{
	std::this_thread::sleep_for(std::chrono::milliseconds(60)); // the last words
	SocketClose();
	for (;;) {
		int number;
		{
			std::lock_guard<std::mutex> lock(g_lock);
			if (g_connections.empty()) {
				g_events.clear();
				break;
			}
			number = g_connections.begin()->first;
		}
		Disconnect(number);
	}
}

const sApi c_api = {c_version, Socket, SocketSend, SocketClose, Connect, Describe, Candidate, Disconnect, Send, Poll, Shutdown};
} // namespace

#ifdef _WIN32
extern "C" __declspec(dllexport) const Online::sApi* lr2_online()
#else
extern "C" __attribute__((visibility("default"))) const Online::sApi* lr2_online()
#endif
{
	return &c_api;
}
