#ifndef GAMENET_H
#define GAMENET_H

#include "Game Code/Game Control/Game Data.h"
#include "Engine/Networking/Network.h"
#include "Game Code/Network/Network Helper.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Front End/Menu Manager.h"

// Game-side network session / lobby object (unit 0x493450 - 0x494ea0). The object is created
// elsewhere (its constructor has no caller in the code) and the global at 0x5544b0 points at it.
// It talks to the engine's network layer through gpNetworkManager (cNetworkManager, Network.h). The name
// cNetworkControl is PS2's (Network Control.cpp); it was first guessed from the strings ("TEST SERVER",
// "xxx's Game", "TESTNAME", "Server thinks there are %d laps").

// One player slot. m_id is the network id, -1 for an empty slot.
// SIZE 0x334
struct sNetPlayer {
	sNetPlayer() {}

	int m_Id;                // 0x00
	sPlayerName m_Name;         // 0x04
	float m_MissingTime;     // 0x18 UNSURE-NAME: seconds absent from the sync's player list
	int m_HasReported;       // 0x1c UNSURE-NAME: counted against m_numPlayers before the next step
	unsigned int m_Flags;    // 0x20 bits 0, 1, 2: ready flags
	float m_ResponseTime;    // 0x24 UNSURE-NAME: seconds since the pre-race message; sets the start delay
	int m_IsAwaitingResponse; // 0x28 UNSURE-NAME
	unsigned int m_DropFrame; // 0x2c UNSURE-NAME: frame at which a dead player's car goes to the computer
	sCharacterInfo m_Character;     // 0x30
	sBrickCreationWrapper m_Bricks; // 0x40
};


// Network messages built by the session.
struct sNetMessage19 {
	int m_Type;  // 0x00 0x19
	int m_Id;    // 0x04
	int m_Frame; // 0x08
};

struct sNetMessage29 {
	int m_Type;  // 0x00
	int m_Value; // 0x04
};

struct sNetMessage4 {
	sNetMessage4() : m_Type(4) {}
	int m_Type;      // 0x00 4
	sPlayerName m_Name; // 0x04
	int m_Flag;      // 0x18
};

struct sNetMessage3 {
	sNetMessage3() : m_Type(3) {}

	int m_Type;      // 0x00 3
	sCharacterInfo m_Vec;  // 0x04
	int m_Flag;      // 0x14
};

struct sNetMessage2 {
	int m_Type;      // 0x00 2
	sBrickCreationWrapper m_Blob; // 0x04
	int m_Flag;      // 0x2f8
};

// Sent by ServerStartingRace (0xbc bytes).
struct sNetMessage16 {
	int m_Type;        // 0x00 0x16
	eRaceType m_RaceType; // 0x04
	int m_WorldID;     // 0x08
	int m_TrackID;     // 0x0c
	int m_Laps;        // 0x10
	int m_Count;       // 0x14
	int m_Ids[8];      // 0x18
	int m_numRecs;     // 0x38
	int m_RecsA[10];   // 0x3c
	int m_RecsB[10];   // 0x64
	int m_RecsC[10];   // 0x8c
	int m_Frames;      // 0xb4
	int m_Timer;       // 0xb8
};

// The sound / event object at +0x8c of the global at 0x554470.
// The global at 0x554470 is cSecondaryManager (Secondary Manager.h; pMessageBox is its cMessageBox).

// Screen / menu objects the session pokes (globals at 0x554478 is Battle Control.h cBattleManager,
// 0x554474, 0x5544a8).

// 0x53e3c0 (sRaceData, Game Data.h) and 0x53e3bc (sGameData, Game Data.h) as this unit sees them.
struct sGameData; // Game Settings.h

struct sPacket_CarData;     // PS2 packet types
struct sPacket_MinifigData;
struct sPacket_NameData;

// PS2 sInitNetworkControl (cNetworkControl::cNetworkControl(sInitNetworkControl*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitNetworkControl : public sInitCObject {
	sInitNetworkControl(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// UNSURE-NAME: values of cNetworkControl::m_mode / m_serverState / m_clientState (the members stay int; no PS2 enum),
// named from what Network Control.cpp does in each. Values not listed (server 5, 7, 9; client 7, 9) have no evidenced role.
enum eNetControlMode { eNetControlModeServer = 1, eNetControlModeClient = 2, eNetControlModeNone = 3 };
enum eNetServerState {
	eNetServerStateIdle = 0,
	eNetServerStateCreating = 1,       // server up, waiting for the local player id
	eNetServerStateLobby = 2,
	eNetServerStateLoading = 3,        // waiting for every player's data
	eNetServerStateStartCountdown = 4, // then ServerStartingRace
	eNetServerStateSyncCountdown = 6,  // then BroadcastSyncPulse
	eNetServerStateRaceFinished = 8,
	eNetServerStateNone = 0xb
};
enum eNetClientState {
	eNetClientStateIdle = 0,
	eNetClientStateEnumerating = 1,
	eNetClientStateConnecting = 2,
	eNetClientStateJoining = 3,        // connected, waiting for the local player id
	eNetClientStateLobby = 4,
	eNetClientStateLoading = 5,        // waiting for every player's data
	eNetClientStateWaitStart = 6,
	eNetClientStateWaitSync = 8,
	eNetClientStateRaceFinished = 10,
	eNetClientStateFinishSent = 0xb,
	eNetClientStateNone = 0xd
};

// VTABLE: LEGORACERS2 0x5342bc
// SIZE 0x2b0c
class cNetworkControl : public cObject {
public:
	void InitialiseObject(); // slot 4, 0x43a3c0 (shared jmp thunk; PS2 body)
	virtual void ShutDownObject(); // out of line (PS2)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cNetworkControl(sInitNetworkControl* p_desc);
	// 0x493690 is the scalar deleting destructor with this inline body expanded; not annotated
	~cNetworkControl() {}

	int UpdateObject(float p_time);                  // VTable0x18: 0x493a40
	void StartTheRace(); // PS2, dead-stripped; no PC body
	void SendPingResponse(); // PS2, dead-stripped; no PC body
	// GetObjectSize on the PS2 (multidef there: an in-class definition); a virtual slot 20.
	// FUNCTION: LEGORACERS2 0x493680
	virtual int GetObjectSize() { return sizeof(*this); }

	void ClearNetPlayerData();
	void DeadPlayerCallback(int p_id, unsigned int p_frames);
	int StartServer();
	void StopServer();
	int StartClient();
	void StopClient();
	void NeitherServerNorClient();
	void UpdateServerList();
	int ConnectToServer(int p_index);
	void ProcessServer(float p_time);
	void ReceiveRaceInformation(int p_to);
	void SendRaceInfo(int p_to);
	void RequestName(int p_to);
	void BroadcastMyName(int p_to);
	void BroadcastMyCar(int p_to);
	void BroadcastMyMinifig(int p_to);
	void ServerStartingPreRace();
	void ServerStartingRace();
	void ProcessClient(float p_time);
	void MaintainPlayerData(float p_time);
	int CheckDataIsPresent(float p_time);
	void LoadingComplete();
	void BroadcastSyncPulse();
	void GetMyDataFromGameManager();
	sPlayerName* GetPlayerName(int p_index);
	void NetworkRacerFinished(int p_id);
	int CanEndRace();
	void ThatsItManGameOverManGameOver();
	void LetsGoNextRaceDriverTypePeople();
	void IQuiteEnjoyedThatSoLetsDoItAgain();

	// UNSURE-NAME: invented helper name.
	int FindPlayerIndex(int p_id)
	{
		for (int i = 0; i < 8; i++) {
			if (m_Players[i].m_Id == p_id) {
				return i;
			}
		}

		return -1;
	}

	// Inline in the chat box and the network results (no out-of-line copy; 0x494cd0 GetPlayerName also tests the
	// ready flag and the player count).
	// UNSURE-NAME: invented helper name.
	sPlayerName* GetPlayerNameUnchecked(int p_index)
	{
		if (p_index == -1) {
			return 0;
		}

		return &m_Players[p_index].m_Name;
	}

	int m_State;                  // 0x58
	int m_Mode;                   // 0x5c eNetControlMode
	int m_ServerState;            // 0x60 eNetServerState
	int m_ClientState;            // 0x64 eNetClientState
	float m_Timer;                // 0x68
	char m_pad0x6c[0x830];        // 0x6c
	sNetSessionInfo m_Sessions[5]; // 0x89c session list (PS2 GetSessions takes cNetworkSessionDescription*)
	int m_maxSessions;            // 0xb58
	String24 m_GameName;           // 0xb5c
	cChatHandler m_Chat;              // 0xb74
	float m_Countdown;            // 0xe4c
	sNetPlayer m_Players[8];      // 0xe50
	eRaceType m_RaceType;         // 0x27f0 UNSURE-NAME
	int m_WorldID;                // 0x27f4 UNSURE-NAME
	int m_TrackID;                // 0x27f8 UNSURE-NAME
	int m_Laps;                   // 0x27fc
	int m_numPlayers;             // 0x2800
	cPacketTracker m_Pool;             // 0x2804
	int m_IsChatEntryOpen; // 0x2a84 UNSURE-NAME
	int m_IsHostLost; // 0x2a88 UNSURE-NAME
	int m_numRecs;                // 0x2a8c
	int m_LeagueWorldIDs[10]; // 0x2a90 UNSURE-NAME
	int m_LeagueTrackIDs[10]; // 0x2ab8 UNSURE-NAME
	int m_LeagueNumLaps[10]; // 0x2ae0 UNSURE-NAME
	int m_RandomSeed; // 0x2b08 UNSURE-NAME
	static void MessageHandler(void* p_data, int p_type, int p_from); // PS2, unreferenced (no PC code)
	void ReceiveCarData(int p_from, sPacket_CarData* p_packet); // PS2, unreferenced (no PC code)
	void ReceiveMinifigData(int p_from, sPacket_MinifigData* p_packet); // PS2, unreferenced (no PC code)
	void ReceiveName(int p_from, sPacket_NameData* p_packet); // PS2, unreferenced (no PC code)
	void RequestCarData(int p_to); // PS2, dead-stripped; STAND-IN body
	void RequestMinifigData(int p_to); // PS2, dead-stripped; STAND-IN body
};

// The Game Manager member at 0x5544b0 (pNetControl) is this session.
// UNSURE-NAME: invented helper name.
inline cNetworkControl* GetNetworkControl() { return gTheGameManager.pNetControl; }

#endif // GAMENET_H
