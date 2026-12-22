// DirectPlay networking, the part of cNetworkManager in the unit 0x4b13e0 - 0x4b2940 (strings "Network
// players", "Network sessions", "Network devices", "Network service providers", "DirectPlay
// service providers", "Temporary network devices", "UNINITIALISED"). Session management: provider
// / device / session enumeration, hosting and joining, the player table, and the service routine
// that drains the receive queue. The packet pool, send table, receive queue and the message
// handler are in Network.cpp (0x4f2fb0 - 0x4f4910).
//
// 0x4b13e0 (jmp thunk) / 0x4b13f0: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x653b48), from maths.h. Not annotated. 0x4b1400 (thunk) / 0x4b1410: dynamic initialiser
// of gNetworkManager (inline cNetworkManager constructor). 0x4b1d80 / 0x4b1d90 / 0x4b1da0: empty destructors of the
// function-local statics of EnumerateServiceProviders, registered with atexit.
#include "Engine/Networking/Network.h"

#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"

#include <stdlib.h>
#include <string.h>

// match-only GUARD-PAD (rules D35, D37): 7 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06;
};

// LIBRARY: LEGORACERS2 0x51ad91
// _wcscpy

#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "ole32.lib")

// LIBRARY data of dxguid, named so reccmp pairs the original's copies.
// GLOBAL: LEGORACERS2 0x538338
// IID_IDirectPlay8Peer

// GLOBAL: LEGORACERS2 0x538348
// CLSID_DirectPlay8Peer

// GLOBAL: LEGORACERS2 0x538298
// IID_IDirectPlay8LobbiedApplication

// GLOBAL: LEGORACERS2 0x5382a8
// CLSID_DirectPlay8LobbiedApplication

// The application GUID passed to DirectPlay (EnumHosts / Host).
// Hand-written zero fill with the destination in a function-level local named zeroDst (it lives in
// memory, which also forces an ebp frame); same sequence as fmemclear in Render Group Cache.h.
#define ZERO_ASM(p_size, p_label)                                                                      	{                                                                                                   		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, zeroDst               		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:             		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                    		__asm p_label##_done:                                                                           	}

// GLOBAL: LEGORACERS2 0x535bd8
const GUID g_appGuid = {0x69e5d608, 0x7fa4, 0x11d2, {0x90, 0xdc, 0x00, 0x40, 0x95, 0x03, 0xb8, 0xd0}};

// UNSURE-NAME (NAME-FIT): PS2 has NetworkManager in PS2 Network.cpp; that name cannot sit here in the .bss order.
// GLOBAL: LEGORACERS2 0x654768
cNetworkManager gNetworkManager;

// The pointer the controller code uses to reach the network object.
// GLOBAL: LEGORACERS2 0x549fbc
cNetworkManager* gpNetworkManager = &gNetworkManager;

// Address components DirectPlay needs for each service provider (function statics of EnumerateServiceProviders).
struct sNetParamsTcp {
	sNetParamsTcp()
		// STRING: LEGORACERS2 0x54a080
		: m_port(L"port", tNetAddrParamNumber) {}

	sNetAddrParam m_port;
};

struct sNetParamsSerial {
	sNetParamsSerial()
		: m_device(L"device", tNetAddrParamDevice), m_baud(L"baud", tNetAddrParamNumber),
		  m_flowControl(L"flowcontrol", tNetAddrParamString),
		  m_parity(L"parity", tNetAddrParamString),
		  m_stopBits(L"stopbits", tNetAddrParamString)
	{
	}

	sNetAddrParam m_device;
	sNetAddrParam m_baud;
	sNetAddrParam m_flowControl;
	sNetAddrParam m_parity;
	sNetAddrParam m_stopBits;
};

struct sNetParamsModem {
	sNetParamsModem()
		: m_device(L"device", tNetAddrParamDevice), m_baud(L"baud", tNetAddrParamNumber),
		  m_flowControl(L"flowcontrol", tNetAddrParamString),
		  // STRING: LEGORACERS2 0x54a03c
		  m_parity(L"parity", tNetAddrParamString),
		  m_stopBits(L"stopbits", tNetAddrParamString),
		  // STRING: LEGORACERS2 0x54a010
		  m_phoneNumber(L"phonenumber", tNetAddrParamString)
	{
	}

	sNetAddrParam m_device;
	sNetAddrParam m_baud;
	sNetAddrParam m_flowControl;
	sNetAddrParam m_parity;
	sNetAddrParam m_stopBits;
	sNetAddrParam m_phoneNumber;
};

// FUNCTION: LEGORACERS2 0x4b14e0
void cNetworkManager::SetDeadPlayerCallback(tNetPlayerGone p_callback)
{
	m_PlayerGone = p_callback;
}

// FUNCTION: LEGORACERS2 0x4b14f0
void cNetworkManager::ServerIsReady(int p_value)
{
	m_ServerReady = p_value;
}

// FUNCTION: LEGORACERS2 0x4b1500
int cNetworkManager::IsServerReady()
{
	return m_ServerReady;
}

// FUNCTION: LEGORACERS2 0x4b1510
int cNetworkManager::GetConnectionStatus()
{
	return m_State;
}

// FUNCTION: LEGORACERS2 0x4b1520
int cNetworkManager::AreWeBroadcastingControlData()
{
	return m_Broadcasting;
}

// FUNCTION: LEGORACERS2 0x4b1530
void cNetworkManager::SetBroadcastingControlData(int p_value)
{
	m_pWaitPlayer = 0;
	m_Broadcasting = p_value;
}

// Allocates the tables, creates the DirectPlay peer and lobby objects and enumerates the service
// providers.
// FUNCTION: LEGORACERS2 0x4b1550
int cNetworkManager::Initialise(sNetInit* p_init, void(__cdecl* p_callback)(int*, int, int))
{
	DPNHANDLE connection = 0;
	cMemorySystem* memManager;

	m_maxPlayers = p_init->m_maxPlayers;
	m_maxSessions = p_init->m_maxSessions;
	m_maxDevices = p_init->m_maxDevices;
	m_maxProviders = p_init->m_maxProviders;
	m_callback = p_callback;
	memManager = cMemorySystem::GetMemorySys();
	m_pPlayers = (sDpnPlayer*) memManager->GetMemory(m_maxPlayers * sizeof(sDpnPlayer), "Network players");
	memManager = cMemorySystem::GetMemorySys();
	m_pSessions = (sNetSession*) memManager->GetMemory(m_maxSessions * sizeof(sNetSession), "Network sessions");
	memManager = cMemorySystem::GetMemorySys();
	m_pDevices = (sNetDevice*) memManager->GetMemory(m_maxDevices * sizeof(sNetDevice), "Network devices");
	memManager = cMemorySystem::GetMemorySys();
	m_pProviders = (sNetProvider*) memManager->GetMemory(m_maxProviders * sizeof(sNetProvider), "Network service providers");
	m_Pool.Initialise(p_init->m_PoolA, p_init->m_PoolB, p_init->m_PoolC);
	m_Queue.Initialise(p_init->m_QueueSize);
	m_Sends.Initialise(p_init->m_SendEntries);

	if (CoCreateInstance(CLSID_DirectPlay8Peer, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Peer, (LPVOID*) &m_pPeer) != 0) {
		return 0;
	}
	if (CoCreateInstance(CLSID_DirectPlay8LobbiedApplication, NULL, CLSCTX_INPROC_SERVER,
						 IID_IDirectPlay8LobbiedApplication, (LPVOID*) &m_pLobby) != 0) {
		return 0;
	}
	if (m_pPeer->Initialize(NULL, NetMessageHandler, 0) != 0) {
		return 0;
	}
	if (m_pLobby->Initialize(NULL, NetLobbyMessageHandler, &connection, 0) != 0) {
		return 0;
	}

	m_Lobbied = connection != 0;
	m_Handles.Clear();
	m_pWaitPlayer = 0;
	return EnumerateServiceProviders();
}

// FUNCTION: LEGORACERS2 0x4b1700
void cNetworkManager::Shutdown()
{
	cMemorySystem* memManager;

	if (m_pLobby != 0) {
		m_pLobby->Close(0);
		m_pLobby->Release();
		m_pLobby = 0;
	}

	if (m_pPeer != 0) {
		m_Queue.Shutdown();
		m_Sends.Shutdown(m_pPeer);
		m_Pool.Shutdown();
		CloseSession();
		if (m_pDeviceAddress != 0) {
			m_pDeviceAddress->Release();
			m_pDeviceAddress = 0;
		}
		if (m_pHostAddress != 0) {
			m_pHostAddress->Release();
			m_pHostAddress = 0;
		}
		m_pPeer->Release();
		m_pPeer = 0;
	}

	if (m_pProviders != 0) {
		memManager = cMemorySystem::GetMemorySys();
		memManager->FreeMemory(m_pProviders);
		m_pProviders = 0;
	}
	if (m_pPlayers != 0) {
		memManager = cMemorySystem::GetMemorySys();
		memManager->FreeMemory(m_pPlayers);
		m_pPlayers = 0;
	}
	if (m_pSessions != 0) {
		memManager = cMemorySystem::GetMemorySys();
		memManager->FreeMemory(m_pSessions);
		m_pSessions = 0;
	}
	if (m_pDevices != 0) {
		memManager = cMemorySystem::GetMemorySys();
		memManager->FreeMemory(m_pDevices);
		m_pDevices = 0;
	}
}

// Claims the next free player slot; 0 when the table is full.
// FUNCTION: LEGORACERS2 0x4b17e0
sDpnPlayer* cNetworkManager::AddPlayer()
{
	if (m_numPlayers >= m_maxPlayers) {
		return 0;
	}
	return &m_pPlayers[m_numPlayers++];
}

// Finds the player with DirectPlay id p_dpnid.
// FUNCTION: LEGORACERS2 0x4b1810
sDpnPlayer* cNetworkManager::FindPlayer(int p_dpnid)
{
	int i = 0;

	if (0 < m_numPlayers) {
		sDpnPlayer* player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_Dpnid == p_dpnid) {
				return &m_pPlayers[i];
			}
		}
	}
	return 0;
}

// Removes the player with DirectPlay id p_dpnid, telling the game how far its input got.
// FUNCTION: LEGORACERS2 0x4b1850
void cNetworkManager::RemovePlayer(int p_dpnid)
{
	sDpnPlayer* player;
	int i = 0;

	if (0 < m_numPlayers) {
		player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_Dpnid == p_dpnid) {
				goto found;
			}
		}
	}
	return;

found:
	player = &m_pPlayers[i];
	if (player == m_pWaitPlayer) {
		m_pWaitPlayer = 0;
	}

	if (m_PlayerGone != 0) {
		unsigned int latest = player->LatestReceived();
		m_PlayerGone(player->m_PlayerId, latest);
	}

	for (int j = i; j < m_numPlayers - 1; j++) {
		m_pPlayers[j] = m_pPlayers[j + 1];
	}
	m_numPlayers--;
}

// Claims the next free session slot; 0 when the table is full.
// FUNCTION: LEGORACERS2 0x4b1910
sNetSession* cNetworkManager::AddSession()
{
	if (m_numSessions >= m_maxSessions) {
		return 0;
	}
	m_pSessions[m_numSessions].m_pHost = 0;
	m_pSessions[m_numSessions].m_pDevice = 0;
	return &m_pSessions[m_numSessions++];
}

// Removes a session from the list, releasing its addresses.
// FUNCTION: LEGORACERS2 0x4b1960
void cNetworkManager::RemoveSession(sNetSession* p_session)
{
	for (int i = 0; i < m_numSessions; i++) {
		if (&m_pSessions[i] == p_session) {
			if (m_pSessions[i].m_pHost != 0) {
				m_pSessions[i].m_pHost->Release();
			}
			if (m_pSessions[i].m_pDevice != 0) {
				m_pSessions[i].m_pDevice->Release();
			}
			for (int j = i; j < m_numSessions - 1; j++) {
				m_pSessions[j] = m_pSessions[j + 1];
			}
			m_numSessions--;
			return;
		}
	}
}

// Enumerates the DirectPlay service providers into m_providers and attaches the address
// components each kind needs.
// FUNCTION: LEGORACERS2 0x4b19f0
int cNetworkManager::EnumerateServiceProviders()
{
	DWORD size = 0;
	DWORD count = 0;

	int result = m_pPeer->EnumServiceProviders(NULL, NULL, NULL, &size, &count, 0);
	if ((result != 0) && (result != DPNERR_BUFFERTOOSMALL)) {
		return 0;
	}

	cMemorySystem* memManager = cMemorySystem::GetMemorySys();
	DPN_SERVICE_PROVIDER_INFO* buffer =
		(DPN_SERVICE_PROVIDER_INFO*) memManager->GetMemoryHigh(size, "DirectPlay service providers");
	result = m_pPeer->EnumServiceProviders(NULL, NULL, buffer, &size, &count, 0);
	if (result != 0) {
		cMemorySystem::GetMemorySys()->FreeMemory(buffer);
		return 0;
	}

	if ((int) count > m_maxProviders) {
		count = m_maxProviders;
	}
	m_numProviders = count;

	sNetProvider* provider = m_pProviders;
	DPN_SERVICE_PROVIDER_INFO* info = buffer;
	int i = 0;
	if (0 < (int) count) {
		do {
			provider->m_Guid = info->guid;
			WideCharToMultiByte(0, 0, info->pwszName, -1, provider->m_Name, 0x7f, NULL, NULL);

			if (memcmp(&info->guid, &CLSID_DP8SP_TCPIP, sizeof(GUID)) == 0) {
				static sNetParamsTcp s_tcp;
				provider->m_Type = tNetProviderTcpIp;
				provider->m_numParams = 1;
				provider->m_pParams = &s_tcp.m_port;
			} else if (memcmp(&info->guid, &CLSID_DP8SP_IPX, sizeof(GUID)) == 0) {
				provider->m_Type = tNetProviderIpx;
				provider->m_numParams = 0;
				provider->m_pParams = 0;
			} else if (memcmp(&info->guid, &CLSID_DP8SP_SERIAL, sizeof(GUID)) == 0) {
				static sNetParamsSerial s_serial;
				provider->m_Type = tNetProviderSerial;
				provider->m_numParams = 5;
				provider->m_pParams = &s_serial.m_device;
			} else if (memcmp(&info->guid, &CLSID_DP8SP_MODEM, sizeof(GUID)) == 0) {
				// UNSURE-NAME (NAME-FIT)
				static sNetParamsModem s_modemOptions;
				provider->m_Type = tNetProviderModem;
				provider->m_numParams = 6;
				provider->m_pParams = &s_modemOptions.m_device;
			} else {
				provider->m_Type = tNetProviderOther;
				provider->m_numParams = 0;
				provider->m_pParams = 0;
			}

			i++;
			info++;
			provider++;
		} while (i < m_numProviders);
	}

	cMemorySystem::GetMemorySys()->FreeMemory(buffer);
	return 1;
}

// Enumerates the network devices (adapters) of a service provider into m_devices.
// FUNCTION: LEGORACERS2 0x4b1db0
int cNetworkManager::EnumerateDevices(int p_provider)
{
	DWORD size = m_maxDevices * sizeof(DPN_SERVICE_PROVIDER_INFO);
	DWORD count;
	DPN_SERVICE_PROVIDER_INFO* buffer;
	GUID* dst;
	GUID* src;
	int i;

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	buffer = (DPN_SERVICE_PROVIDER_INFO*) mm->GetMemoryHigh(size, "Temporary network devices");
	if (m_pPeer->EnumServiceProviders(&m_pProviders[p_provider].m_Guid, NULL, buffer, &size, &count, 0) != 0) {
		cMemorySystem::GetMemorySys()->FreeMemory(buffer);
		return 0;
	}

	m_numDevices = count;
	for (i = 0; i < m_numDevices; i++) {
		src = &buffer[i].guid;
		dst = &m_pDevices[i].m_Guid;
		COPY_VARS(dst, src, 0x10, copyGuid);
		WideCharToMultiByte(0, 0, buffer[i].pwszName, -1, m_pDevices[i].m_Name, 0x7f, NULL, NULL);
	}

	cMemorySystem::GetMemorySys()->FreeMemory(buffer);
	return 1;
}

// Starts enumerating sessions on the selected provider (results arrive as messages).
// FUNCTION: LEGORACERS2 0x4b1ee0
void cNetworkManager::EnumerateSessions()
{
	DPN_APPLICATION_DESC desc;
	void* zeroDst;

	CancelSessionEnumeration();
	zeroDst = &desc;
	ZERO_ASM(0x48, zeroA);
	desc.dwSize = sizeof(DPN_APPLICATION_DESC);
	desc.guidApplication = g_appGuid;
	m_EnumCounter++;
	m_numSessions = 0;
	m_pPeer->EnumHosts(&desc, m_pHostAddress, m_pDeviceAddress, NULL, 0, -1, 0, -1, (void*) m_EnumCounter, &m_EnumHandle, 0);
}

// Stops the session enumeration.
// FUNCTION: LEGORACERS2 0x4b1f80
void cNetworkManager::CancelSessionEnumeration()
{
	if (m_EnumHandle != 0) {
		m_pPeer->CancelAsyncOperation(m_EnumHandle, DPNCANCEL_ENUM);
		m_EnumHandle = 0;
	}
}

// Selects a service provider and validates the connection settings for it.
// FUNCTION: LEGORACERS2 0x4b1fa0
int cNetworkManager::SelectServiceProvider(int p_provider, int p_count, char** p_values)
{
	char text[0x104];
	int value;

	if (p_provider >= m_numProviders) {
		return 0;
	}
	m_SelectedProvider = p_provider;
	sNetProvider* provider = &m_pProviders[p_provider];

	if (CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Address, (LPVOID*) &m_pHostAddress) != 0) {
		return 0;
	}
	if (CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Address, (LPVOID*) &m_pDeviceAddress) != 0) {
		return 0;
	}
	if (m_pHostAddress->SetSP(&provider->m_Guid) != 0) {
		return 0;
	}
	if (m_pDeviceAddress->SetSP(&provider->m_Guid) != 0) {
		return 0;
	}
	if (p_count != provider->m_numParams) {
		return 0;
	}

	int i;
	for (i = 0; i < provider->m_numParams; i++) {
		switch (provider->m_pParams[i].m_Type) {
		case tNetAddrParamString:
			strcpy(text, p_values[i]);
			break;
		case tNetAddrParamNumber:
			atol(p_values[i]);
			break;
		case tNetAddrParamDevice:
			value = atol(p_values[i]);
			if (value >= m_numDevices) {
				return 0;
			}
			break;
		case 4:
		case 5:
			continue;
		}
	}
	return 1;
}

// Hosts a session called p_name on the selected provider.
// FUNCTION: LEGORACERS2 0x4b2160
int cNetworkManager::CreateSession(const char* p_name)
{
	WCHAR playerName[24];
	DPN_PLAYER_INFO info;
	DPN_APPLICATION_DESC desc;
	WCHAR sessionName[256];
	void* zeroDst;

	if (m_SelectedProvider == -1) {
		return 0;
	}

	zeroDst = &info;
	ZERO_ASM(0x18, zeroA);
	info.dwSize = sizeof(DPN_PLAYER_INFO);
	info.dwInfoFlags = DPNINFO_NAME;
	MultiByteToWideChar(0, 0, "UNINITIALISED", -1, playerName, 0x2f);
	info.pwszName = playerName;
	if (m_pPeer->SetPeerInfo(&info, 0, 0, DPNSETPEERINFO_SYNC) != 0) {
		return 0;
	}

	zeroDst = &desc;
	ZERO_ASM(0x48, zeroB);
	desc.guidApplication = g_appGuid;
	desc.dwSize = sizeof(DPN_APPLICATION_DESC);
	desc.dwMaxPlayers = m_maxPlayers;
	MultiByteToWideChar(0, 0, p_name, -1, sessionName, 0x1ff);
	desc.pwszSessionName = sessionName;
	if (m_pPeer->Host(&desc, &m_pDeviceAddress, 1, NULL, NULL, NULL, 0) != 0) {
		return 0;
	}
	m_State = tSessionHosting;
	m_ServerReady = 0;
	return 1;
}

// Joins the p_session'th enumerated session.
// FUNCTION: LEGORACERS2 0x4b22c0
int cNetworkManager::ConnectToSession(int p_session)
{
	CancelSessionEnumeration();
	if (m_SelectedProvider == -1) {
		return 0;
	}
	if (p_session >= m_numSessions) {
		return 0;
	}

	sNetSession* session = &m_pSessions[p_session];
	HRESULT result = m_pPeer->Connect(&session->m_Desc, session->m_pHost, session->m_pDevice, NULL, NULL, NULL, 0, NULL, NULL,
									 &m_ConnectHandle, 0);
	if (result != DPNSUCCESS_PENDING) {
		return 0;
	}
	m_State = tSessionJoining;
	return 1;
}

// Leaves the session.
// FUNCTION: LEGORACERS2 0x4b2340
int cNetworkManager::CloseSession()
{
	m_State = tSessionNone;
	if (m_pPeer->Close(0) != 0) {
		return 0;
	}
	m_ServerReady = 0;
	return 1;
}

// Terminates the session for everybody (host), then re-initialises the peer.
// FUNCTION: LEGORACERS2 0x4b2370
int cNetworkManager::CloseServer()
{
	m_State = tSessionNone;
	if (m_pPeer->TerminateSession(NULL, 0, 0) != 0) {
		return 0;
	}
	if (m_pPeer->Close(0) != 0) {
		return 0;
	}
	if (m_pPeer->Initialize(NULL, NetMessageHandler, 0) != 0) {
		return 0;
	}
	m_ServerReady = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b23e0
int cNetworkManager::CloseClient()
{
	if (m_pPeer->Close(0) != 0) {
		return 0;
	}
	return m_pPeer->Initialize(NULL, NetMessageHandler, 0) == 0;
}

// Service routine, called every frame: handles the queued DirectPlay messages and sends the
// pending state.
// FUNCTION: LEGORACERS2 0x4b2410
int cNetworkManager::Update()
{
	sNetEvent* event;

	int result = m_Queue.Pop(&event);
	while (result == 1) {
		ProcessMessage(event);
		result = m_Queue.Pop(&event);
	}
	m_Handles.FreeFinished();
	m_Sends.ReleaseOldest();
	return 1;
}

// Copies the device names (0x80 bytes each).
// FUNCTION: LEGORACERS2 0x4b2470
int cNetworkManager::GetDevices(char* p_names, int* p_count)
{
	int count = m_numDevices;
	if (m_numDevices >= *p_count) {
		count = *p_count;
	}
	*p_count = count;

	for (int i = 0; i < *p_count; i++) {
		strcpy(p_names + i * 0x80, m_pDevices[i].m_Name);
	}
	return *p_count >= m_numDevices;
}

// Copies the provider names and types.
// FUNCTION: LEGORACERS2 0x4b24f0
int cNetworkManager::GetServiceProviders(sNetProviderInfo* p_out, int* p_count)
{
	int count = m_numProviders;
	if (m_numProviders >= *p_count) {
		count = *p_count;
	}
	*p_count = count;

	for (int i = 0; i < *p_count; i++) {
		strcpy(p_out[i].m_Name, m_pProviders[i].m_Name);
		p_out[i].m_Type = m_pProviders[i].m_Type;
	}
	return *p_count >= m_numProviders;
}

// Copies the session list (names, max players, current players); the message handler updates it
// from another thread, hence the lock.
// FUNCTION: LEGORACERS2 0x4b2580
int cNetworkManager::GetSessions(sNetSessionInfo* p_out, int* p_count)
{
	while (m_ListLock == 1) {
	}
	m_ListLock = 1;

	int count = m_numSessions;
	if (m_numSessions >= *p_count) {
		count = *p_count;
	}
	*p_count = count;

	int i = 0;
	if (0 < count) {
		do {
			strcpy(p_out[i].m_Name, m_pSessions[i].m_Name);
			p_out[i].m_maxPlayers = m_pSessions[i].m_Desc.dwMaxPlayers;
			p_out[i].m_numPlayers = m_pSessions[i].m_Desc.dwCurrentPlayers;
			p_out[i].m_unk0x88 = 0;
			i++;
		} while (i < *p_count);
	}
	m_ListLock = 0;
	return *p_count >= m_numSessions;
}

// DirectPlay id of the player with game player id p_id.
// FUNCTION: LEGORACERS2 0x4b2670
int cNetworkManager::GetPlayerDPNID(int p_id)
{
	int i = 0;

	if (0 < m_numPlayers) {
		sDpnPlayer* player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_PlayerId == p_id) {
				return m_pPlayers[i].m_Dpnid;
			}
		}
	}
	return 0;
}

// DirectPlay id of the host player.
// FUNCTION: LEGORACERS2 0x4b26b0
int cNetworkManager::GetHostDPNID()
{
	int i = 0;

	if (0 < m_numPlayers) {
		sDpnPlayer* player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_IsHost == 1) {
				return m_pPlayers[i].m_Dpnid;
			}
		}
	}
	return 0;
}

// The local player's entry (the one with DirectPlay id m_localDpnid).
// FUNCTION: LEGORACERS2 0x4b26f0
sDpnPlayer* cNetworkManager::GetLocalPlayer()
{
	int i = 0;

	if (0 < m_numPlayers) {
		sDpnPlayer* player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_Dpnid == m_LocalDpnid) {
				return &m_pPlayers[i];
			}
		}
	}
	return 0;
}

// Sets the local player's name.
// FUNCTION: LEGORACERS2 0x4b2730
void cNetworkManager::SetPlayerInfo(char* p_name)
{
	sDpnPlayer* player = GetLocalPlayer();

	if ((player != 0) && (p_name != 0)) {
		if (strlen(p_name) > 0x1f) {
			p_name[0x1f] = 0;
		}
		strcpy(player->m_Name, p_name);
	}
}

// Sets the game player id of the player with DirectPlay id p_dpnid.
// FUNCTION: LEGORACERS2 0x4b2790
void cNetworkManager::SetPlayerGameID(int p_dpnid, int p_id)
{
	for (int i = 0; i < m_numPlayers; i++) {
		if (m_pPlayers[i].m_Dpnid == p_dpnid) {
			m_pPlayers[i].m_PlayerId = p_id;
		}
	}
}

// Local player's game player id.
// FUNCTION: LEGORACERS2 0x4b27d0
int cNetworkManager::GetLocalPlayerGameID()
{
	sDpnPlayer* player = GetLocalPlayer();

	if (player != 0) {
		return player->m_PlayerId;
	}
	return (int) player;
}

// Local player's DirectPlay id.
// FUNCTION: LEGORACERS2 0x4b27e0
int cNetworkManager::GetLocalDPNID()
{
	return m_LocalDpnid;
}

// Host's game player id.
// FUNCTION: LEGORACERS2 0x4b27f0
int cNetworkManager::GetHostPlayerGameID()
{
	int i = 0;

	if (0 < m_numPlayers) {
		sDpnPlayer* player = m_pPlayers;
		for (; i < m_numPlayers; i++, player++) {
			if (player->m_IsHost == 1) {
				return m_pPlayers[i].m_PlayerId;
			}
		}
	}
	return 0;
}

// Copies out the game player ids of all players.
// FUNCTION: LEGORACERS2 0x4b2830
void cNetworkManager::GetActiveGameIDs(int* p_ids, int* p_count)
{
	*p_count = m_numPlayers;
	for (int i = 0; i < m_numPlayers; i++) {
		p_ids[i] = m_pPlayers[i].m_PlayerId;
	}
}

// Attaches a controller record to the player with game id p_id; the record is remote unless it is the local player's.
// FUNCTION: LEGORACERS2 0x4b2870
void cNetworkManager::RegisterController(int p_id, cController* p_record)
{
	for (int i = 0; i < m_numPlayers; i++) {
			if (m_pPlayers[i].m_PlayerId == p_id) {
				m_pPlayers[i].m_pRecord = p_record;
				if (p_id != GetLocalPlayerGameID()) {
					p_record->IsRemote = 1;
				} else {
					p_record->IsRemote = 0;
				}
			}
	}
}

// Send queue statistics for the host connection.
// FUNCTION: LEGORACERS2 0x4b28e0
sNetStats* cNetworkManager::GetStatistics(sNetStats* p_out)
{
	DWORD messages = 0;
	DWORD bytes = 0;

	m_pPeer->GetSendQueueInfo(m_LocalDpnid, &messages, &bytes, 0);
	p_out->m_SendMessages = messages;
	p_out->m_SendBytes = bytes;
	p_out->m_Queued = m_Queue.m_Count;
	p_out->m_QueuedBytes = m_Queue.m_Used - m_Queue.m_Skipped;
	return p_out;
}
