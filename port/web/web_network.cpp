// The browser build's cNetworkManager, in place of Engine/Networking/{Network,PC Network}.cpp (DirectPlay). The game
// never initialises it (NETWORKING.md), so every call answers as the real one does without a session.
#include "Engine/Networking/Network.h"

cNetworkManager gNetworkManager;
cNetworkManager* gpNetworkManager = &gNetworkManager;

int cNetworkManager::Initialise(sNetInit*, void(__cdecl*)(int*, int, int)) { return 0; }
void cNetworkManager::SetDeadPlayerCallback(tNetPlayerGone p_callback) { m_PlayerGone = p_callback; }
void cNetworkManager::Shutdown() {}
int cNetworkManager::EnumerateDevices(int) { return 0; }
int cNetworkManager::GetDevices(char*, int* p_count) { *p_count = 0; return 1; }
int cNetworkManager::GetServiceProviders(sNetProviderInfo*, int* p_count) { *p_count = 0; return 1; }
int cNetworkManager::SelectServiceProvider(int, int, char**) { return 0; }
void cNetworkManager::EnumerateSessions() {}
void cNetworkManager::CancelSessionEnumeration() {}
int cNetworkManager::GetSessions(sNetSessionInfo*, int* p_count) { *p_count = 0; return 1; }
int cNetworkManager::CreateSession(const char*) { return 0; }
int cNetworkManager::ConnectToSession(int) { return 0; }
int cNetworkManager::CloseSession() { return 0; }
int cNetworkManager::CloseClient() { return 0; }
int cNetworkManager::CloseServer() { return 0; }
void cNetworkManager::ServerIsReady(int p_value) { m_ServerReady = p_value; }
int cNetworkManager::IsServerReady() { return m_ServerReady; }
int cNetworkManager::GetConnectionStatus() { return m_State; }
int cNetworkManager::TransmitMessage(void*, int, int, int, int*) { return 0; }
int cNetworkManager::GetMessageStatus(int) { return 0; }
void cNetworkManager::FreeMessage(int) {}
int cNetworkManager::Update() { return 1; }
void cNetworkManager::SetPlayerInfo(char*) {}
sNetStats* cNetworkManager::GetStatistics(sNetStats* p_out)
{
	memset(p_out, 0, sizeof(*p_out));
	return p_out;
}
int cNetworkManager::GetLocalPlayerGameID() { return 0; }
int cNetworkManager::GetHostPlayerGameID() { return 0; }
void cNetworkManager::GetActiveGameIDs(int*, int* p_count) { *p_count = 0; }
void cNetworkManager::RegisterController(int, cController*) {}
void cNetworkManager::BroadcastControlData(cController*, cControlData*, unsigned int) {}
void cNetworkManager::RequestControlData(cController*, int) {}
int cNetworkManager::IsFrameAvailable(cController*, unsigned int) { return 1; }
void cNetworkManager::StopForData(cController*, unsigned int) {}
int cNetworkManager::AreWeBroadcastingControlData() { return m_Broadcasting; }
void cNetworkManager::SetBroadcastingControlData(int p_value)
{
	m_pWaitPlayer = 0;
	m_Broadcasting = p_value;
}
