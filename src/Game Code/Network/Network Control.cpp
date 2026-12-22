#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Game Code/Game Control/Game Data.h"

#include "Game Code/Ensure Objects Linked.h"
#include "Engine/Core/maths.h"

#include <string.h>

#include "Game Code/Game Objects/Lego Racer.h"

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Engine/Core/Timing.h"
#include "Game Code/Load World.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Core/Debug Handling.h"


// Unit 0x493450 - 0x494ea0. The 0x493450 jmp thunk and 0x493460 initialiser come from maths.h; the
// further dynamic initialisers are 0x493480 (RS_PowerOptimumTime), 0x4934b0 (RS_PowerDownInv), 0x4934e0
// (NoName, a name), 0x493500 (MF_IntoRunBlend) and 0x493530 (MF_FromBuilderAnimBlend).

// GLOBAL: LEGORACERS2 0x5342b8
static const float k_unk0x5342b8 = 2.0f;

// Hand-written fill macro (see D3D Renderer Setup.cpp): immediate size, destination in a spilled local.
#define FILL_MEMORY(p_dst, p_value, p_size, p_label) \
	{ \
		void* fillDst = (p_dst); \
		__asm mov edx, p_size __asm mov ecx, p_value __asm and ecx, 0xff __asm mov eax, ecx \
		__asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8 \
		__asm or eax, ecx __asm mov ecx, edx __asm mov edi, fillDst __asm shr ecx, 2 \
		__asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes: __asm mov ecx, edx \
		__asm and ecx, 3 __asm je p_label##_done __asm rep stosb __asm p_label##_done: \
	}

// FloatToInt (hand-written fistp): maths.h.

// STAND-IN, size fitted: PS2 cNetworkControl::MessageHandler is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::MessageHandler(void* p_data, int p_type, int p_from)
{
	volatile int fill;

	rand();
	fill++;
}

// STAND-IN, size fitted: PS2 cNetworkControl::ReceiveCarData is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::ReceiveCarData(int p_from, sPacket_CarData* p_packet)
{
	rand();
}

int cLegoRacer2Application::WantsTextInput()
{
	return FUN_inline_Session() != 0 &&
		(FUN_inline_Session()->m_ServerState == eNetServerStateLobby || FUN_inline_Session()->m_ClientState == eNetClientStateLobby) &&
		FUN_inline_Session()->m_IsChatEntryOpen != 0;
}

// PORT: was the application's window message hook; only WM_CHAR did something.
// FUNCTION: LEGORACERS2 0x493550
void cLegoRacer2Application::TextInput(unsigned int p_char)
{
	if (WantsTextInput()) {
		FUN_inline_Session()->m_Chat.m_Keys.WriteChar(p_char);
	}
}

// FUNCTION: LEGORACERS2 0x4935b0
cNetworkControl::cNetworkControl(sInitNetworkControl* p_desc)
	: cObject(tGeneral, p_desc, 0), m_State(0), m_Mode(eNetControlModeNone), m_ServerState(eNetServerStateNone), m_ClientState(eNetClientStateNone),
	  m_GameName("TEST SERVER"), m_Countdown(0), m_RaceType((eRaceType) -1), m_WorldID(-1), m_TrackID(-1), m_IsChatEntryOpen(0)
{
	m_State = 1;
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cNetworkControl::ShutDownObject()
{
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x43a3c0 FOLDED
void cNetworkControl::InitialiseObject()
{
	cObject::InitialiseObject();
}

// 0x493680 cNetworkControl::VTable0x50 is in-class (header).

// FUNCTION: LEGORACERS2 0x4936d0
void cNetworkControl::ClearNetPlayerData()
{
	for (int i = 0; i < 8; i++) {
		sNetPlayer* player = &m_Players[i];
		FILL_MEMORY(player, 0, 0x334, fill);
		player->m_Id = -1;
		player->m_HasReported = 0;
		player->m_DropFrame = -1;
	}
}

// STAND-IN, size fitted: PS2 cNetworkControl::ReceiveName is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::ReceiveName(int p_from, sPacket_NameData* p_packet)
{
	volatile int fill;

	rand();
	fill++;
}

// FUNCTION: LEGORACERS2 0x493740
void DeadPlayerCallbackPassthrough(int p_id, unsigned int p_frames)
{
	if (FUN_inline_Session() != 0) {
		FUN_inline_Session()->DeadPlayerCallback(p_id, p_frames);
	}
}

// FUNCTION: LEGORACERS2 0x493760
void cNetworkControl::DeadPlayerCallback(int p_id, unsigned int p_frames)
{
	int index = FUN_inline_FindPlayer(p_id);
	m_Players[index].m_DropFrame = gpControlInterface->m_FrameOffset + p_frames;
	sNetMessage19 msg;
	msg.m_Type = 0x19;
	msg.m_Frame = gpControlInterface->m_FrameOffset + p_frames;
	msg.m_Id = p_id;
	gpNetworkManager->TransmitMessage(&msg, 0xc, 0x4b, 0, m_Pool.GetTracker());
}

// STAND-IN, size fitted: PS2 cNetworkControl::ReceiveMinifigData is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (64 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::ReceiveMinifigData(int p_from, sPacket_MinifigData* p_packet)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4937f0
int cNetworkControl::StartServer()
{
	gpNetworkManager->ServerIsReady(0);
	m_GameName = String24("xxx's Game");
	m_GameName.Name[0] = (char) gpGameData->m_PlayerName[0].Chars[0];
	m_GameName.Name[1] = (char) gpGameData->m_PlayerName[0].Chars[1];
	m_GameName.Name[2] = (char) gpGameData->m_PlayerName[0].Chars[2];
	int result = gpNetworkManager->CreateSession(m_GameName.Name);
	if (result != 0) {
		m_ServerState = eNetServerStateCreating;
		gpNetworkManager->SetPlayerInfo("TESTNAME");
		m_Chat.ClearLines();
		m_Chat.ClearEditLine();
		gpNetworkManager->SetDeadPlayerCallback(DeadPlayerCallbackPassthrough);
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x4938b0
void cNetworkControl::StopServer()
{
	gpNetworkManager->CloseServer();
	gpNetworkManager->SetDeadPlayerCallback(0);
	ClearNetPlayerData();
	m_ServerState = eNetServerStateIdle;
	gpNetworkManager->ServerIsReady(0);
}

// FUNCTION: LEGORACERS2 0x4938f0
int cNetworkControl::StartClient()
{
	gpNetworkManager->EnumerateSessions();
	m_ClientState = eNetClientStateEnumerating;
	m_Countdown = 5.0f;
	UpdateServerList();
	gpNetworkManager->SetDeadPlayerCallback(0);
	return 1;
}

// FUNCTION: LEGORACERS2 0x493930
void cNetworkControl::StopClient()
{
	if (m_ClientState == eNetClientStateEnumerating) {
		gpNetworkManager->CancelSessionEnumeration();
	}

	gpNetworkManager->SetDeadPlayerCallback(0);
	gpNetworkManager->CloseClient();
	ClearNetPlayerData();
	m_ClientState = eNetClientStateIdle;
}

// FUNCTION: LEGORACERS2 0x493970
void cNetworkControl::NeitherServerNorClient()
{
	m_Mode = eNetControlModeNone;
	FUN_inline_SecondaryManager()->pMessageBox->End();
}

// FUNCTION: LEGORACERS2 0x493990
void cNetworkControl::UpdateServerList()
{
	m_maxSessions = 5;
	gpNetworkManager->GetSessions(m_Sessions, &m_maxSessions);
}

// FUNCTION: LEGORACERS2 0x4939c0
int cNetworkControl::ConnectToServer(int p_index)
{
	if (p_index >= m_maxSessions) {
		return 0;
	}

	gpNetworkManager->CancelSessionEnumeration();
	gpNetworkManager->ConnectToSession(p_index);
	m_ClientState = eNetClientStateConnecting;
	sPoint pos(0.5f, 0.5f);
	FUN_inline_SecondaryManager()->pMessageBox->Begin(0x10e, pos, 0.8f);
	m_Timer = 10000.0f;
	return 1;
}

// FUNCTION: LEGORACERS2 0x493a40
int cNetworkControl::UpdateObject(float p_time)
{
	static float TotalTime = 0.0f;

	TotalTime += p_time;
	if (m_State == 7 && (m_Mode == eNetControlModeServer || m_Mode == eNetControlModeClient)) {
		gpNetworkManager->Update();
		m_Pool.UpdateTrackers();
	}

	if (m_Timer >= 0.0f) {
		m_Timer -= p_time;
		if (m_Timer <= 0.0f) {
			FUN_inline_SecondaryManager()->pMessageBox->End();
		}
	}

	if ((m_ServerState >= 7 && m_ServerState < 10) || (m_ClientState >= 9 && m_ClientState < 12)) {
		for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
			int id = gpRaceData->m_pRacer[i]->m_NetworkID;
			int index = FUN_inline_FindPlayer(id);
			if (m_Players[index].m_DropFrame != -1) {
				unsigned int offset = gpControlInterface->m_FrameOffset;
				if (m_Players[index].m_DropFrame <= gpControlInterface->GetRealTimeInputFrame() - offset) {
					gpRaceData->m_pRacer[i]->SetRacerControl(tRacerControlComputer);
					m_Players[index].m_DropFrame = -1;
					FILL_MEMORY(&m_Players[index], 0, 0x334, fill);
					m_Players[index].m_Id = -1;
					m_Players[index].m_IsAwaitingResponse = 0;
					m_Players[index].m_DropFrame = -1;
				}
			}
		}
	}

	if (m_Mode == eNetControlModeServer) {
		ProcessServer(p_time);
	}
	else if (m_Mode == eNetControlModeClient) {
		ProcessClient(p_time);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x493c40
void cNetworkControl::ProcessServer(float p_time)
{
	if (m_ServerState >= 0) {
		MaintainPlayerData(p_time);
	}

	for (int i = 0; i < 8; i++) {
		if (m_Players[i].m_IsAwaitingResponse != 0) {
			m_Players[i].m_ResponseTime = p_time + m_Players[i].m_ResponseTime;
		}
	}

	switch (m_ServerState) {
	case eNetServerStateCreating: {
		int id = gpNetworkManager->GetLocalPlayerGameID();
		int index = FUN_inline_FindPlayer(id);
		if (index != -1) {
			GetMyDataFromGameManager();
			gpNetworkManager->ServerIsReady(1);
			m_ServerState = eNetServerStateLobby;
			m_Chat.m_PlayerId = gpNetworkManager->GetLocalPlayerGameID();
			return;
		}

		break;
	}
	case eNetServerStateLobby:
		m_Chat.Update();
		return;
	case eNetServerStateLoading:
		if (CheckDataIsPresent(p_time) != 0) {
			LoadingComplete();
			m_ServerState = eNetServerStateStartCountdown;
			m_Countdown = 0;
			return;
		}

		break;
	case eNetServerStateStartCountdown:
	case eNetServerStateSyncCountdown: {
		int count = 0;
		for (int i = 0; i < 8; i++) {
			if (m_Players[i].m_HasReported != 0) {
				count++;
			}
		}

		if (count == m_numPlayers) {
			m_Countdown = m_Countdown - p_time;
		}

		if (m_Countdown < 0.0f) {
			if (m_ServerState == eNetServerStateSyncCountdown) {
				BroadcastSyncPulse();
			}
			else {
				ServerStartingRace();
			}

			for (int i = 0; i < 8; i++) {
				m_Players[i].m_HasReported = 0;
			}
		}
	}
	}
}

// FUNCTION: LEGORACERS2 0x493dd0
void cNetworkControl::ProcessClient(float p_time)
{
	sNetMessage29 msg;
	int state;
	if (m_ClientState > 2) {
		MaintainPlayerData(p_time);
	}

	switch (m_ClientState) {
	case eNetClientStateEnumerating:
		m_Countdown = m_Countdown - p_time;
		if (m_Countdown < 0.0f) {
			gpNetworkManager->EnumerateSessions();
			m_Countdown = 5.0f;
		}

		UpdateServerList();
		return;
	case eNetClientStateConnecting: {
		state = gpNetworkManager->GetConnectionStatus();
		if (state == tSessionHosting) {
			m_ClientState = eNetClientStateJoining;
			m_Countdown = 0.0f;
			m_Chat.ClearLines();
			m_Chat.ClearEditLine();
			return;
		}

		if (state == tSessionNone) {
			{
				sPoint pos(0.5f, 0.5f);
				FUN_inline_SecondaryManager()->pMessageBox->Begin(0x10d, pos, 0.8f);
				m_Timer = 5.0f;
			}

			StopClient();
			gTheGameManager.pMenuManager->PopMenu(1, 1);
			return;
		}

		break;
	}
	case eNetClientStateJoining:
		m_Countdown = p_time + m_Countdown;
		if (m_Countdown > 3.0f) {
			int id = gpNetworkManager->GetLocalPlayerGameID();
			int index = FUN_inline_FindPlayer(id);
			if (index != -1) {
				m_Countdown = 0.0f;
				GetMyDataFromGameManager();
				BroadcastMyName(-1);
				BroadcastMyCar(-1);
				BroadcastMyMinifig(-1);
				m_ClientState = eNetClientStateLobby;
				m_Timer = 0.0f;
				m_Chat.m_PlayerId = gpNetworkManager->GetLocalPlayerGameID();
				return;
			}
		}

		break;
	case eNetClientStateLobby:
		m_Chat.Update();
		return;
	case eNetClientStateLoading:
		if (CheckDataIsPresent(p_time) != 0) {
			LoadingComplete();
			m_ClientState = eNetClientStateWaitStart;
			return;
		}

		break;
	case eNetClientStateRaceFinished:
		if (m_IsHostLost != 0) {
			if (gpRaceData->RaceType == tRaceTypeBattle) {
				gTheGameManager.pBattleManager->QuitBattle();
			}
			else {
				gTheGameManager.pRaceManager->QuitRace(1);
			}

			StopClient();
			gTheGameManager.pMenuManager->PopMenu(1, 1);
			break;
		}

		int count = 0;
		for (int i = 0; i < 8; i++) {
			if (m_Players[i].m_HasReported != 0) {
				count++;
			}
		}

		if ((gpRaceData->RaceType == tRaceTypeBattle && count == m_numPlayers - 1) || count == m_numPlayers) {
			msg.m_Type = 0xe;
			msg.m_Value = 0;
			gpNetworkManager->TransmitMessage(&msg, 8, 0x13, 0, m_Pool.GetTracker());
			m_ClientState = eNetClientStateFinishSent;
			for (int i = 0; i < 8; i++) {
				m_Players[i].m_HasReported = 0;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4940c0
void cNetworkControl::BroadcastMyName(int p_to)
{
	sNetMessage4 msg;
	int id = gpNetworkManager->GetLocalPlayerGameID();
	int index = FUN_inline_FindPlayer(id);
	msg.m_Name = m_Players[index].m_Name;
	msg.m_Flag = p_to != -1;
	gpNetworkManager->TransmitMessage(&msg, 0x1c, (p_to != -1) ? 3 : 0x4b, p_to, m_Pool.GetTracker());
}

// FUNCTION: LEGORACERS2 0x494170
void cNetworkControl::BroadcastMyCar(int p_to)
{
	sNetMessage2 msg;
	msg.m_Type = 2;
	int id = gpNetworkManager->GetLocalPlayerGameID();
	int index = FUN_inline_FindPlayer(id);
	msg.m_Flag = p_to != -1;
	msg.m_Blob = m_Players[index].m_Bricks;
	gpNetworkManager->TransmitMessage(&msg, 0x2fc, (p_to != -1) ? 3 : 0x4b, p_to, m_Pool.GetTracker());
}

// FUNCTION: LEGORACERS2 0x494220
void cNetworkControl::BroadcastMyMinifig(int p_to)
{
	sNetMessage3 msg;
	int id = gpNetworkManager->GetLocalPlayerGameID();
	int index = FUN_inline_FindPlayer(id);
	msg.m_Flag = p_to != -1;
	msg.m_Vec = m_Players[index].m_Character;
	gpNetworkManager->TransmitMessage(&msg, 0x18, (p_to != -1) ? 3 : 0x4b, p_to, m_Pool.GetTracker());
}

// FUNCTION: LEGORACERS2 0x4942f0
void cNetworkControl::ReceiveRaceInformation(int p_to)
{
	sNetMessage29 msg;
	msg.m_Type = 0x29;
	msg.m_Value = 1;
	gpNetworkManager->TransmitMessage(&msg, 8, 2, p_to, &p_to);
}

// FUNCTION: LEGORACERS2 0x494330
void cNetworkControl::SendRaceInfo(int p_to)
{
	sNetMessage29 msg;
	msg.m_Type = 0x29;
	msg.m_Value = 2;
	gpNetworkManager->TransmitMessage(&msg, 8, 2, p_to, &p_to);
}

// FUNCTION: LEGORACERS2 0x494370
void cNetworkControl::RequestName(int p_to)
{
	sNetMessage29 msg;
	msg.m_Type = 0x29;
	msg.m_Value = 4;
	gpNetworkManager->TransmitMessage(&msg, 8, 2, p_to, &p_to);
}

// FUNCTION: LEGORACERS2 0x4943b0
void cNetworkControl::ServerStartingPreRace()
{
	if (m_ServerState == eNetServerStateLobby) {
		sNetMessage29 msg;
		msg.m_Type = 0x15;
		msg.m_Value = 0;
		gpNetworkManager->TransmitMessage(&msg, 8, 0xb, 0, m_Pool.GetTracker());
		for (int i = 0; i < 8; i++) {
			m_Players[i].m_IsAwaitingResponse = 1;
			m_Players[i].m_ResponseTime = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x494420
void cNetworkControl::ServerStartingRace()
{
	int count;
	int ids[8];
	sNetMessage16 msg;
	cNetworkManager* net = gpNetworkManager;
	net->GetActiveGameIDs(ids, &count);
	int n = FloatToInt((cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next() - 1.0f) * 10.0f);
	int i;
	for (int k = 0; k < n; k++) {
		for (int j = 0; j < count - 1; j++) {
			float r = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next() - 1.0f;
			if (r > 0.5f) {
				int a = ids[j];
				int b = ids[j + 1];
				ids[j + 1] = a;
				ids[j] = b;
			}
		}
	}

	cMDTimer* clock = gpTimer();
	int timer = clock->GetTimeInMilliSeconds();
	float maxTime = 0.0f;
	for (i = 0; i < count; i++) {
		int index = FUN_inline_FindPlayer(ids[i]);
		if (maxTime < m_Players[index].m_ResponseTime) {
			maxTime = m_Players[index].m_ResponseTime;
		}
	}

	int frameMs = gpControlInterface->m_TicksPerFrame * 1000 / gpControlInterface->m_Rate - 5;
	maxTime = maxTime / (float) frameMs;
	msg.m_Type = 0x16;
	int frames = FloatToInt(maxTime);
	int delay = frames + 5;
	msg.m_Frames = delay;
	msg.m_TrackID = m_TrackID;
	msg.m_RaceType = m_RaceType;
	msg.m_WorldID = m_WorldID;
	msg.m_Laps = m_Laps;
	msg.m_Count = count;
	if (msg.m_RaceType == tRaceTypeLeague) {
		msg.m_numRecs = m_numRecs;
		for (i = 0; i < m_numRecs; i++) {
			msg.m_RecsA[i] = m_LeagueWorldIDs[i];
			msg.m_RecsB[i] = m_LeagueTrackIDs[i];
			msg.m_RecsC[i] = m_LeagueNumLaps[i];
		}

		msg.m_Laps = m_LeagueNumLaps[0];
	}

	for (i = 0; i < count; i++) {
		msg.m_Ids[i] = ids[i];
	}

	msg.m_Timer = timer;
	gpNetworkManager->TransmitMessage(&msg, 0xbc, 0xb, ids[0], m_Pool.GetTracker());
}

// Drops the players that have been missing from the controller sync's list for more than two seconds
// and adds the ones that have appeared.
// FUNCTION: LEGORACERS2 0x494670
void cNetworkControl::MaintainPlayerData(float p_time)
{
	if (m_ClientState == 7 || m_ServerState == 5 || m_ClientState == eNetClientStateWaitSync || m_ServerState == eNetServerStateSyncCountdown) {
		return;
	}

	int ids[8];
	int i;
	gpNetworkManager->GetActiveGameIDs(ids, &m_numPlayers);

	if (m_ClientState >= eNetClientStateLobby || m_ServerState >= eNetServerStateLobby) {
		for (int slot = 0; slot < 8; slot++) {
			sNetPlayer* player = &m_Players[slot];
			int id = player->m_Id;
			int found = 0;
			if (id < 0) {
				continue;
			}

			for (i = 0; i < m_numPlayers; i++) {
				if (ids[i] == id) {
					found = 1;
				}
			}

			if (!found) {
				if ((player->m_MissingTime = p_time + player->m_MissingTime) > k_unk0x5342b8) {
					if (id == gpNetworkManager->GetHostPlayerGameID() && m_Mode == eNetControlModeClient) {
						if (m_ClientState == eNetClientStateLobby) {
							StopClient();
							gTheGameManager.pMenuManager->PopMenu(1, 1);
							sPoint pos(0.5f, 0.5f);
							FUN_inline_SecondaryManager()->pMessageBox->Begin(0x10c, pos, 0.8f);
							m_Timer = 5.0f;
						}
						else {
							for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
								if (gpRaceData->m_pRacer[i]->GetRacerControl() == tRacerControlNetwork) {
									gpRaceData->m_pRacer[i]->SetRacerControl(tRacerControlComputer);
								}
							}

							m_IsHostLost = 1;
							sPoint pos(0.5f, 0.5f);
							FUN_inline_SecondaryManager()->pMessageBox->Begin(0x10c, pos, 0.8f);
							m_Timer = 5.0f;
						}
					}
					else if ((m_ServerState < 7 || m_ServerState >= 10) && (m_ClientState < 9 || m_ClientState >= 12)) {
						FILL_MEMORY(player, 0, 0x334, fillA);
						player->m_Id = -1;
						player->m_IsAwaitingResponse = 0;
						player->m_DropFrame = -1;
					}
				}
			}
			else {
				player->m_MissingTime = 0.0f;
			}
		}
	}

	for (int n = 0; n < m_numPlayers; n++) {
		if (FUN_inline_FindPlayer(ids[n]) == -1) {
			for (i = 0; i < 8; i++) {
				if (m_Players[i].m_Id == -1) {
					FILL_MEMORY(&m_Players[i], 0, 0x334, fillB);
					m_Players[i].m_Id = ids[n];
					m_Players[i].m_IsAwaitingResponse = 0;
					// The original stores -1 into the +0x2c field of slot n, not of the new slot.
					m_Players[n].m_DropFrame = -1;
					i = 8;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4949a0
int cNetworkControl::CheckDataIsPresent(float p_time)
{
	int result = 0;
	m_Countdown = m_Countdown - p_time;
	if (m_Countdown < 0.0f) {
		result = 1;
		m_Countdown = k_unk0x5342b8;
		for (int i = 0; i < 8; i++) {
			sNetPlayer* player = &m_Players[i];
			int id = player->m_Id;
			if (id != -1) {
				if (id != gpNetworkManager->GetLocalPlayerGameID()) {
					if ((player->m_Flags & 1) == 0) {
						ReceiveRaceInformation(id);
						result = 0;
					}

					if ((player->m_Flags & 2) == 0) {
						SendRaceInfo(id);
						result = 0;
					}

					if ((player->m_Flags & 4) == 0) {
						RequestName(id);
						result = 0;
					}
				}
			}
		}

	}

	return result;
}

// FUNCTION: LEGORACERS2 0x494a50
void cNetworkControl::LoadingComplete()
{
	sNetMessage29 msg;
	msg.m_Type = 0xc;
	msg.m_Value = 0;
	cRandom* random = cRandom::GetRandomWrapper();
	int seed = m_RandomSeed;
	random->m_CriticalFloatSeed = seed;
	random->m_CriticalIntSeed = seed;
	gpNetworkManager->TransmitMessage(&msg, 8, 0x13, 0, m_Pool.GetTracker());
	if (m_Mode == eNetControlModeServer) {
		m_ServerState = eNetServerStateSyncCountdown;
		m_Countdown = 5.0f;
		return;
	}

	m_ClientState = eNetClientStateWaitSync;
	m_Countdown = 5.0f;
}

// FUNCTION: LEGORACERS2 0x494ae0
void cNetworkControl::BroadcastSyncPulse()
{
	sNetMessage29 msg;
	msg.m_Type = 0x17;
	msg.m_Value = 0;
	gpNetworkManager->TransmitMessage(&msg, 8, 0x4b, 0, m_Pool.GetTracker());
}

// FUNCTION: LEGORACERS2 0x494b20
void cNetworkControl::GetMyDataFromGameManager()
{
	int index = FUN_inline_FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
	m_Players[index].m_Character = gpRaceData->RacerData[0].Character;
	m_Players[index].m_Bricks = gpRaceData->RacerData[0].Bricks;
	m_Players[index].m_Name = gpGameData->m_PlayerName[0];
	if (m_Mode == eNetControlModeServer) {
		m_RaceType = gpRaceData->RaceType;
		m_TrackID = gpRaceData->TrackID;
		m_WorldID = gpRaceData->WorldID;
		m_Laps = gpGameData->m_NumberOfLapsPerTrack[gpRaceData->WorldID * 5 + gpRaceData->TrackID - 1];
		MyPrintf("Server thinks there are %d laps", m_Laps);
		if (m_RaceType == tRaceTypeLeague) {
			m_numRecs = gpRaceData->NumLeagueRaces;
			for (int i = 0; i < m_numRecs; i++) {
				m_LeagueNumLaps[i] = gpRaceData->LeagueNumLaps[i];
				m_LeagueWorldIDs[i] = gpRaceData->LeagueWorldIDs[i];
				m_LeagueTrackIDs[i] = gpRaceData->LeagueTrackIDs[i];
			}

			m_Laps = gpRaceData->LeagueNumLaps[0];
		}
	}

	m_Players[index].m_Flags = 7;
}

// FUNCTION: LEGORACERS2 0x494cd0
sPlayerName* cNetworkControl::GetPlayerName(int p_index)
{
	if ((m_Players[p_index].m_Flags & 1) == 0 || p_index >= m_numPlayers) {
		return 0;
	}

	return &m_Players[p_index].m_Name;
}

// FUNCTION: LEGORACERS2 0x494d10
void cNetworkControl::NetworkRacerFinished(int p_id)
{
	int index = FUN_inline_FindPlayer(p_id);
	if (m_Mode == eNetControlModeClient) {
		m_Players[index].m_HasReported = 1;
	}

	if (p_id == gpNetworkManager->GetLocalPlayerGameID()) {
		if (m_Mode == eNetControlModeServer) {
			m_ServerState = eNetServerStateRaceFinished;
			return;
		}

		m_ClientState = eNetClientStateRaceFinished;
	}
}

// STAND-IN, size fitted: PS2 cNetworkControl::RequestCarData is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::RequestCarData(int p_to)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x494d80
int cNetworkControl::CanEndRace()
{
	int count = 0;
	int i;
	for (i = 0; i < 8; i++) {
		if (m_Players[i].m_HasReported != 0) {
			count++;
		}
	}

	if (count != m_numPlayers - 1 && m_IsHostLost == 0) {
		return 0;
	}

	for (i = 0; i < 8; i++) {
		m_Players[i].m_HasReported = 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x494de0
void cNetworkControl::ThatsItManGameOverManGameOver()
{
	sNetMessage29 msg;
	msg.m_Type = 0x1b;
	msg.m_Value = 0;
	gpNetworkManager->TransmitMessage(&msg, 8, 0xb, 0, m_Pool.GetTracker());
}

// FUNCTION: LEGORACERS2 0x494e20
void cNetworkControl::LetsGoNextRaceDriverTypePeople()
{
	sNetMessage29 msg;
	msg.m_Type = 0x1c;
	msg.m_Value = 1;
	gpNetworkManager->TransmitMessage(&msg, 8, 0xb, 0, m_Pool.GetTracker());
}

// STAND-IN, size fitted: PS2 cNetworkControl::RequestMinifigData is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cNetworkControl::RequestMinifigData(int p_to)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x494e60
void cNetworkControl::IQuiteEnjoyedThatSoLetsDoItAgain()
{
	sNetMessage29 msg;
	msg.m_Type = 0x1e;
	msg.m_Value = 1;
	gpNetworkManager->TransmitMessage(&msg, 8, 0xb, 0, m_Pool.GetTracker());
}

// SYNTHETIC: LEGORACERS2 0x493690
// cNetworkControl::`scalar deleting destructor'
