// PLUS: peer-to-peer rollback netplay for two players (NETWORKING.md "Plus: rollback netplay", ROLLBACK.md).
//
// Both machines run the whole two-player (split screen) race with "/netsim" and send each other their controls only. A
// tick whose remote controls have not arrived is run with the last ones that did; when the real ones differ, the game's
// memory is put back to before that tick and the ticks are run again. Memory here is the game's heap and the .data/.bss
// of the game's units (netplay_ranges.txt beside the exe, written by tools/port.py from the linker's map). This unit's own
// statics are in neither, so they survive a rollback.
//
//   /host [port]          wait for the other player (default port 47624); this player is racer 1
//   /join host[:port]     join; this player is racer 2
//   /netbind address      listen on this address only (127.0.0.1: this computer only)
//   /netdelay n           host: ticks (1/30 s) between a key and its effect, default 2
//   /netmap w t           host: world 0-4 and track 1-4, default 0 1
//   /netlaps n            host: laps, default the track's
//   /netcar n             own car at the start (index of the game's saved cars); default the computer driver's of that place
//   /netmode n            host: 0 a race, 1 a league, 2 the tour
//   /netauto              ready without a key press, and back to the lobby by itself after a race
//   /netraces n           testing: leave a little after the nth race (with /netend), not at the series' end
//   /netlag ms /netjitter ms /netloss percent     a simulated link, on what this side sends
//   /netlog file          default netplay-host.log / netplay-join.log in LR2_USER_DIR or the temp directory
//   testing: /netstates file (every tick's hashes), /netbot file (drive along the waypoints of a tools/steer file), /netend ticks (leave after so many ticks,
//   or a little after the race), /netvanish ticks (exit without a word), /netunlike n (settings unlike the other side's,
//   the sum of 1 detail, 2 split screen layout, 4 laps, 8 catch-up, 16 volumes), /netspeed n (n times as fast, both sides),
//   /netseed n (host), /netcut ticks (both sides: the players' race is over at that tick)

#define private public
#define protected public
#include "Engine/Core/Net Play.h"
#include "Engine/Core/Net Sim.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Random.h"
#include "platform/Platform.h"
#include "port/input.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Windows/Window Setup.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Sound/Commentary Player.h"
#include "Engine/Sound/Wav Stream.h"
#include "Game Code/Car Builder/Car Builder Entry.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Overlay/hud.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#undef private
#undef protected

#include "lobby.h"
#include "netplay_transport.h"
#if __has_include("netplay_build.h")
#include "netplay_build.h" // tools/port.py, tools/linux.py: NETPLAY_BUILD, a hash of the sources
#else
#define NETPLAY_BUILD 0u
#endif

#include <new>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern sMemBlock* gpHeaders;
extern sMemBlock* gpHeapStart;
extern unsigned int gHeapSize;
extern cRandom* g_pRandomMade;
extern int g_netZeroHeap; // Memory.cpp
extern int g_gfxShot;     // DeviceSDL.cpp

namespace
{
enum {
	c_magic = 0x324e524c, // "LRN2"
	c_protocol = 4,
	c_port = 47624,
	c_window = 8,       // ticks run ahead of the last remote controls
	c_ring = 512,       // ticks of controls and hashes kept
	c_inputs = 64,      // controls in one datagram
	c_voices = 0x200,
	c_held = 16384,
	c_ranges = 4096,
	c_hashes = 4
};

enum eMessage { eHello, eWelcome, eReject, eState, eStart, eLoaded, eGo, eInput, eBye };

enum ePhase {
	eUnread,
	eOff,
	eLobby,   // connecting, and waiting for both main menus
	eLoading, // the race loads
	eSync,    // loaded, waiting for the other side
	eRace,    // lockstep with prediction and rollback
	eFree     // the race goes on alone (finished, or the other side left): no rollback
};

struct sPacket {
	unsigned int magic;
	unsigned int type;
	union {
		struct {
			unsigned int version;
		} hello;
		struct {
			char reason[64];
		} reject;
		// The lobby (port/lobby.h). Bytes: the types have constructors.
		unsigned char state[sizeof(Lobby::sPlayer) + sizeof(Lobby::sSeries)];
		struct {
			unsigned int seed;
			int delay, detail;
			unsigned int loadout[2]; // hashes of the host's and the joiner's, as the host has them
			int cards[2][tTourCardCount]; // tour: each one's, as the host has them
			unsigned char series[sizeof(Lobby::sSeries)];
		} start;
		struct {
			unsigned int tick;  // the sender's next tick
			unsigned int first; // tick of inputs[0]
			unsigned int count;
			unsigned int ack;   // the sender has our controls up to this tick
			unsigned int sendMs, echoMs, echoHeld;
			unsigned int hashTick;
			unsigned int hash[c_hashes];
			unsigned int inputs[c_inputs];
		} input;
	};
};
_Static_assert(sizeof(sPacket) <= Net::c_maxSize, "a datagram");
// They go over the wire as they are, between 32 and 64 bits too.
_Static_assert(sizeof(Lobby::sPlayer) == 824 && sizeof(Lobby::sSeries) == 96 && sizeof(cControlData) == 4, "wire layout");

struct sVoice {
	IDirectSoundBuffer* buffer;
	void* buffer3d;
	void* extra;
	cSoundSample* sample;
	cObject* owner;
	char name[sizeof(String24)];
	int active, play, rewind;
};

struct sSlot {
	unsigned int tick;
	unsigned char* buffer;
	size_t capacity;
};

struct sRange {
	unsigned char* address;
	unsigned int size;
};

// --- settings
ePhase s_phase = eUnread;
int s_isHost;
int s_delay = 2, s_world = 0, s_track = 1, s_laps = 0, s_car = -1, s_detail;
int s_netLaps; // /netlaps, 0 without
unsigned int s_cut;
unsigned int s_seed, s_version, s_end, s_vanish;
int s_ownDetail = -1, s_ownCatchUp, s_ownTrackLaps, s_ownRumble;
int s_lag, s_jitter, s_loss, s_speed = 1;
FILE* s_log;

// --- connection
Net::cTransport* s_link;
int s_peer = -1; // the other player's place in it
int s_welcomed, s_peerLoaded, s_go, s_peerGone, s_rejected;
unsigned int s_progress; // when the other side last moved on, not only sent something
unsigned int s_peerRacingAt, s_releaseEnter;
int s_defaulted, s_inRace, s_linkDelay = 2; // the /netdelay
unsigned int s_noteUntil, s_continueAt;
char s_note[64];
sPacket s_startPacket; // the host's, sent again while the joiner has not seen it
int s_started;
int s_racesWanted, s_racesDone, s_left;
unsigned int s_lastHeard, s_lastSent, s_peerSendMs, s_peerSendAt, s_menuSince;
int s_rtt;
unsigned int s_remoteTick, s_remoteTickAt;

// --- the race
unsigned int s_first;    // the first tick in lockstep
unsigned int s_next;     // the next tick to run
unsigned int s_remote;   // the other side's controls are here up to this tick
unsigned int s_local;    // our controls are decided up to this tick
unsigned int s_acked;    // the other side has ours up to this tick
unsigned int s_rollback; // earliest tick run with wrong controls, or -1
unsigned int s_finish;   // the tick the race ended in, or 0
unsigned int s_checked;  // hashes compared up to this tick
unsigned int s_over;     // tick the lockstep ended at
double s_clockStart;     // ms of tick s_first
unsigned int s_localInput[c_ring], s_remoteInput[c_ring], s_usedInput[c_ring];
unsigned int s_hash[c_ring][c_hashes], s_peerHash[c_ring][c_hashes], s_peerHashTick[c_ring];
unsigned int s_written; // /netstates: ticks written
FILE* s_states;
int s_resim, s_racerId[2];
unsigned int s_rollbacks, s_rollbackTicks, s_deepest, s_stalls, s_compared, s_snapshotBytes;
double s_saveMs, s_restoreMs;
unsigned int s_saves, s_restores;

sSlot s_slots[c_window + 1];
sRange s_ranges[c_ranges];
int s_numRanges;
sVoice s_voices[c_voices];
void* s_held[c_held];
int s_numHeld;

// The local player's keys: a controller of our own, read through the game's mappings and devices.
double s_recordMemory[(sizeof(cController) + 7) / 8];
cController* s_record;
cControlData s_previous;

cTextString* s_text;
char s_textBuffer[128];
unsigned int s_textUntil;

double Ms()
{
	return NetSystem::Ms();
}

void Log(const char* p_format, ...)
{
	if (!s_log) {
		return;
	}
	va_list args;
	va_start(args, p_format);
	fprintf(s_log, "%8u ", (unsigned int) Ms());
	vfprintf(s_log, p_format, args);
	fputc('\n', s_log);
	fflush(s_log);
	va_end(args);
}

// --- the message on screen (never touched inside a rolled back stretch: only in the lobby and after the lockstep)

void ClearMessage()
{
	if (s_text) {
		s_text->SetVisibility(0);
		s_text->Free();
		s_text = 0;
	}
}

void Message(const char* p_text, unsigned int p_ms)
{
	Log("message: %s", p_text);
	ClearMessage();
	if (!gTheGameManager.pFontManager || !gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle]) {
		return;
	}
	strncpy(s_textBuffer, p_text, sizeof(s_textBuffer) - 1);
	sTextStringProps desc;
	desc.Layer = 9;
	desc.Position = sPoint(0.5f, 0.12f);
	desc.Scale = 0.5f;
	desc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
	s_text = gOverlayManager.GetTextString(desc, -1);
	if (s_text) {
		s_text->SetText((unsigned char*) s_textBuffer, 0, 0);
		s_text->SetVisibility(1);
		s_textUntil = p_ms ? (unsigned int) Ms() + p_ms : 0;
	}
}

// --- configuration

unsigned int Fnv(unsigned int p_hash, const void* p_data, size_t p_size)
{
	const unsigned char* data = (const unsigned char*) p_data;
	for (size_t i = 0; i < p_size; i++) {
		p_hash = (p_hash ^ data[i]) * 16777619u;
	}
	return p_hash;
}

#ifdef LR2_X87
const unsigned int c_build = NETPLAY_BUILD ^ 0x87; // the original's arithmetic: not the same game state
#else
const unsigned int c_build = NETPLAY_BUILD;
#endif

// The mark that shows that netplay_ranges.txt belongs to this very program.
extern "C" {
int g_netplayMark = 1;
}

// netplay_ranges.txt beside the program, from tools/port.py or tools/linux.py: "build <hash> <where g_netplayMark is>",
// then a line per range: where it starts, counted from where the program is loaded, its size, the unit.
int ReadRanges()
{
	char path[1024];
	NetSystem::BesideProgram(path, sizeof(path), "netplay_ranges.txt");
	FILE* file = fopen(path, "r");
	if (!file) {
		Log("no netplay_ranges.txt beside the program: build with tools/port.py or tools/linux.py");
		return 0;
	}
	unsigned char* base = NetSystem::ImageBase();
	unsigned int address, size, build = 0;
	char unit[400];
	if (fscanf(file, "build %x %x\n", &build, &address) != 2 || build != NETPLAY_BUILD ||
		base + address != (unsigned char*) &g_netplayMark) {
		Log("netplay_ranges.txt is not this program's");
		fclose(file);
		return 0;
	}
	while (s_numRanges < c_ranges && fscanf(file, "%x %x %399[^\n]", &address, &size, unit) == 3) {
		// The Direct3D units' statics remember what the device was told; the device is not rolled back.
		if (strstr(unit, "Direct3D")) {
			continue;
		}
		s_ranges[s_numRanges].address = base + address;
		s_ranges[s_numRanges].size = size;
		s_numRanges++;
	}
	fclose(file);
	return s_numRanges > 0;
}

int Switch(const char* p_switch, int p_default)
{
	return HasCommandLineSwitch(p_switch) ? GetCommandLineSwitchInt(p_switch) : p_default;
}

void AtExit();

void Configure()
{
	s_phase = eOff;
	s_isHost = HasCommandLineSwitch("/host");
	if (!s_isHost && !HasCommandLineSwitch("/join")) {
		return;
	}

	char path[1024];
	if (!GetCommandLineSwitchString("/netlog", path, sizeof(path))) {
		const char* dir = getenv("LR2_USER_DIR");
		const char* name = s_isHost ? "netplay-host.log" : "netplay-join.log";
		if (dir) {
			snprintf(path, sizeof(path), "%s/%s", dir, name);
		}
		else {
			NetSystem::TempPath(path, sizeof(path), name);
		}
	}
	s_log = fopen(path, "w");

	if (GetCommandLineSwitchString("/netstates", path, sizeof(path))) {
		s_states = fopen(path, "w");
	}

	if (!ReadRanges()) {
		return;
	}
	// The same sources with the same arithmetic: the program files of two systems differ, what they compute does not.
	int protocol = c_protocol;
	s_version = Fnv(Fnv(2166136261u, &protocol, sizeof(protocol)), &c_build, sizeof(c_build));

	s_car = Switch("/netcar", -1);
	Lobby::sState& lobby = Lobby::State();
	lobby.host = s_isHost;
	lobby.autoReady = HasCommandLineSwitch("/netauto") != 0;
	s_lag = Switch("/netlag", 0);
	s_jitter = Switch("/netjitter", 0);
	s_loss = Switch("/netloss", 0);
	s_end = Switch("/netend", 0);
	s_vanish = Switch("/netvanish", 0);
	s_cut = Switch("/netcut", 0);
	s_speed = Switch("/netspeed", 1);
	if (s_speed < 1 || s_speed > 16) {
		s_speed = 1;
	}
	s_racesWanted = Switch("/netraces", 0);
	s_delay = Switch("/netdelay", 2);
	if (s_delay < 0 || s_delay > 16) {
		s_delay = 2;
	}
	s_linkDelay = s_delay;
	s_laps = Switch("/netlaps", 0);
	s_netLaps = s_laps > 0 && s_laps < 100 ? s_laps : 0;
	char value[128];
	if (GetCommandLineSwitchString("/netmap", value, sizeof(value))) {
		// "/netmap w t": the track is the next word
		const char* line = strstr(g_appState.m_pCmdLine, "/netmap");
		if (line && sscanf(line + 7, "%d %d", &s_world, &s_track) != 2) {
			s_world = 0;
			s_track = 1;
		}
	}
	if (s_world < 0 || s_world > 4 || s_track < 1 || s_track > 4) {
		s_world = 0;
		s_track = 1;
	}
	lobby.series.world = s_world;
	lobby.series.track = s_track;
	int mode = Switch("/netmode", 0);
	lobby.series.mode = mode >= 0 && mode < Lobby::eModeCount ? mode : 0;

	char bind[64] = "", from[128], where[160];
	GetCommandLineSwitchString("/netbind", bind, sizeof(bind));
	s_link = Net::UdpTransport();
	if (s_isHost) {
		int port = GetCommandLineSwitchString("/host", value, sizeof(value)) ? atoi(value) : 0;
		if (port <= 0) {
			port = c_port;
		}
		snprintf(from, sizeof(from), "%s:%d", bind, port);
		if (!s_link->Host(from)) {
			Log("cannot listen on port %d", port);
			return;
		}
		Log("hosting on port %d, version %08x", port, s_version);
	}
	else {
		GetCommandLineSwitchString("/join", value, sizeof(value));
		snprintf(where, sizeof(where), strchr(value, ':') ? "%s" : "%s:%d", value, (int) c_port);
		if (!s_link->Join(where, bind)) {
			Log("cannot reach %s", where);
			return;
		}
		s_peer = 0;
		Log("joining %s, version %08x", where, s_version);
	}
	s_link->Simulate(s_lag, s_jitter, s_loss);
	if (s_lag || s_jitter || s_loss) {
		Log("simulated link: lag %d ms, jitter %d ms, loss %d%%", s_lag, s_jitter, s_loss);
	}
	s_seed = NetSystem::Seed();
	if (HasCommandLineSwitch("/netseed")) {
		s_seed = GetCommandLineSwitchInt("/netseed");
	}
	s_phase = eLobby;
	g_netZeroHeap = 1;
	atexit(AtExit);
}

// --- sending

void Send(sPacket& p_packet, int p_type, size_t p_size)
{
	p_packet.magic = c_magic;
	p_packet.type = p_type;
	s_link->Send(s_peer, &p_packet, (int) (8 + p_size));
}

void SendSimple(int p_type)
{
	sPacket packet;
	Send(packet, p_type, 0);
}

// The lobby's state: this player, and the series (the host's counts).
void SendState()
{
	sPacket packet;
	const Lobby::sState& lobby = Lobby::State();
	memcpy(packet.state, &lobby.me, sizeof(lobby.me));
	memcpy(packet.state + sizeof(lobby.me), &lobby.series, sizeof(lobby.series));
	Send(packet, eState, sizeof(packet.state));
}

void SendInput()
{
	sPacket packet;
	unsigned int now = (unsigned int) Ms();
	// After the finish this side runs on alone; the other one still needs the controls up to there, not the later ones,
	// which would push them out of the datagram.
	unsigned int last = s_over && s_local > s_over ? s_over : s_local;
	unsigned int first = s_acked + 1;
	if (last >= c_inputs && first < last - c_inputs + 1) {
		first = last - c_inputs + 1;
	}
	packet.input.tick = s_next;
	packet.input.first = first;
	packet.input.count = last >= first ? last - first + 1 : 0;
	for (unsigned int i = 0; i < packet.input.count; i++) {
		packet.input.inputs[i] = s_localInput[(first + i) % c_ring];
	}
	packet.input.ack = s_remote;
	packet.input.sendMs = now;
	packet.input.echoMs = s_peerSendMs;
	packet.input.echoHeld = now - s_peerSendAt;
	unsigned int confirmed = s_next - 1 < s_remote ? s_next - 1 : s_remote;
	if (s_over && confirmed > s_over) {
		confirmed = s_over;
	}
	packet.input.hashTick = confirmed >= s_first ? confirmed : 0;
	memcpy(packet.input.hash, s_hash[confirmed % c_ring], sizeof(packet.input.hash));
	Send(packet, eInput, (char*) &packet.input.inputs[packet.input.count] - (char*) &packet.input);
	s_lastSent = now;
}

void AtExit()
{
	if (s_phase > eOff && !s_peerGone && s_peer >= 0) {
		s_link->Simulate(0, 0, 0);
		for (int i = 0; i < 3; i++) {
			SendSimple(eBye);
		}
	}
	s_link->Close();
}

// --- the game's side of a race

cRaceManager* RaceManager()
{
	return gTheGameManager.GameState == tGSRace ? gTheGameManager.pRaceManager : 0;
}

void SetSeeds()
{
	cRandom* random = cRandom::GetRandomWrapper();
	random->m_Float0.ran = s_seed;
	random->m_Float1.ran = s_seed ^ 0x5a5a5a5a;
	random->m_Int0.m_Seed = s_seed + 1;
	random->m_Int1.m_Seed = s_seed + 2;
	random->m_CriticalFloatSeed = s_seed;
	random->m_CriticalIntSeed = s_seed + 1;
	srand(s_seed);
}

cLegoRacer* Racer(int p_index)
{
	return gpRaceData->m_pRacer[p_index];
}

cController* Record(int p_index)
{
	return gTheGameManager.pControllers[s_racerId[p_index]];
}

unsigned int Pack(const cControlData& p_data)
{
	unsigned int word = 0;
	memcpy(&word, &p_data, sizeof(p_data));
	return word;
}

cControlData Unpack(unsigned int p_word)
{
	cControlData data;
	memcpy(&data, &p_word, sizeof(data));
	return data;
}

// Both sides run this with the same series and the same two cars.
void StartRace(unsigned int p_seed, int p_delay, int p_detail)
{
	cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
	Lobby::sState& lobby = Lobby::State();
	Lobby::sRace race = lobby.series.races[lobby.series.round];
	static Lobby::sLoadout loadouts[2];
	loadouts[s_isHost ? 0 : 1] = lobby.me.loadout;
	loadouts[s_isHost ? 1 : 0] = lobby.peer.loadout;
	lobby.me.ready = lobby.peer.ready = 0;
	if (!lobby.series.round) { // a new series
		memset(lobby.me.cards, 0, sizeof(lobby.me.cards));
		memset(lobby.peer.cards, 0, sizeof(lobby.peer.cards));
	}
	s_seed = p_seed;
	s_delay = p_delay;
	s_detail = p_detail;
	s_world = race.world;
	s_track = race.track;
	s_laps = race.laps;

	Lobby::Close();
	ClearMessage();
	menu->m_pCheatDetector->m_CheatsActivated = 0; // they change the simulation
	s_ownDetail = gpGameData->m_DetailLevel;
	s_ownCatchUp = gpGameData->m_CatchUp;
	gpGameData->m_CatchUp = 0;
	// The race is set up from the player's settings now and again when the world loads: what both sides must share goes
	// into the settings (Detach puts the player's own back).
	s_ownTrackLaps = gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1];
	gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1] = s_laps;
	s_ownRumble = gpGameData->m_RumbleOn[s_isHost ? 1 : 0]; // the other player's car does not shake this one's pad
	gpGameData->m_RumbleOn[s_isHost ? 1 : 0] = 0;
	// The water, the scenery's small objects and the number of racers depend on the detail level; the renderer has its own.
	gpGameData->m_DetailLevel = s_detail;
	gpRenderer->SetOptions(s_detail, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
	gpRaceData->GameType = tGameTypeSplitScreen;
	gpRaceData->RaceType = tRaceTypeArcade;
	gpRaceData->WorldID = race.world;
	gpRaceData->TrackID = race.track;
	gpRaceData->AdventureMode = 0;
	if (lobby.series.mode == Lobby::eModeTour) {
		int cards[2][tTourCardCount];
		memcpy(cards[s_isHost ? 0 : 1], lobby.me.cards, sizeof(cards[0]));
		memcpy(cards[s_isHost ? 1 : 0], lobby.peer.cards, sizeof(cards[0]));
		Tour::NetStart(cards);
		for (int i = 0; i < 2; i++) {
			Log("cards of racer %d: %d %d %d %d %d %d %d", i + 1, cards[i][0], cards[i][1], cards[i][2], cards[i][3],
				cards[i][4], cards[i][5], cards[i][6]);
		}
	}
	else {
		Tour::NetEnd();
	}
	gTheGameManager.pMenuManager->SetActivePlayers(3);
	gTheGameManager.pDemoManager->Sleep();
	menu->StartTheRace(1);
	gTheGameManager.pMenuManager->FinishMenu(1);

	for (int i = 0; i < 2; i++) {
		sInitRacerData& racer = gpRaceData->RacerData[i];
		racer.ControlType = tRacerControlHuman;
		racer.RacerType = tRacerTypeNormal;
		racer.Bricks = loadouts[i].bricks;
		racer.Character = loadouts[i].character;
		racer.bMale = loadouts[i].male;
		int chassis = racer.Bricks.VersionNumber < 3 ? 0 : racer.Bricks.ChassisIndex;
		racer.pWheelData = &WheelData[chassis];
		Log("racer %d: %s, %d bricks, chassis %d, head %d face %d torso %d legs %d", i + 1, loadouts[i].name,
			racer.Bricks.ActiveBricks, chassis, racer.Character.HeadID, racer.Character.FaceID, racer.Character.TorsoID,
			racer.Character.LegsID);
	}
	SetSeeds();
	s_phase = eLoading;
	s_inRace = 1;
	s_lastHeard = (unsigned int) Ms();
	Log("race %d of %d: world %d track %d laps %d delay %d seed %08x", lobby.series.round + 1, lobby.series.count,
		race.world, race.track, race.laps, s_delay, s_seed);
}

unsigned int LoadoutHash(const Lobby::sLoadout& p_loadout)
{
	return Fnv(2166136261u, &p_loadout, sizeof(p_loadout));
}

// The points of a race, at its last tick in lockstep: the same on both sides.
void RecordResult()
{
	Lobby::sSeries& series = Lobby::State().series;
	if (series.round >= series.count) {
		return;
	}
	int count = gpRaceData->NumberOfRacers;
	for (int i = 0; i < count && i <= Lobby::c_players; i++) {
		int place = Racer(i)->m_pRaceProgress->GetRacePosition();
		if (place >= 1 && place <= count) {
			series.points[i] += count - place;
		}
		Log("result: racer %d place %d, points %d", i + 1, place, series.points[i]);
	}
	series.round++;
	s_racesDone++;
}

// The other side is gone: a host takes a new player, a joiner calls again.
void Unpair()
{
	Lobby::sState& lobby = Lobby::State();
	lobby.connected = lobby.peerLoadout = 0;
	lobby.peer.ready = lobby.me.ready = 0;
	lobby.series.count = lobby.series.round = 0;
	memset(lobby.me.cards, 0, sizeof(lobby.me.cards));
	memset(lobby.peer.cards, 0, sizeof(lobby.peer.cards));
	memset(lobby.series.points, 0, sizeof(lobby.series.points));
	s_welcomed = s_peerGone = s_started = 0;
	if (s_isHost && s_peer >= 0) {
		s_link->Drop(s_peer);
		s_peer = -1;
	}
}

void Note(const char* p_text, unsigned int p_ms)
{
	Log("note: %s", p_text);
	snprintf(s_note, sizeof(s_note), "%s", p_text);
	Lobby::State().note = s_note;
	s_noteUntil = p_ms ? (unsigned int) Ms() + p_ms : 0;
}

// /netkeys file: "seconds KEY" (UP DOWN LEFT RIGHT ENTER ESC SPACE), "seconds QUIT" or "seconds SHOT name", the seconds counted from the
// lobby's first showing; the screenshot is a frame dump (LR2_GFX=sdl, LR2_FRAMEDUMP_DIR).
void RunScript(unsigned int p_now)
{
	struct sStep {
		unsigned int at;
		char what[16], name[32];
	};
	static sStep steps[256];
	static int count = -1, next;
	static unsigned int start, release;
	static int down;
	static char shot[32];
	if (count < 0) {
		count = 0;
		char path[MAX_PATH];
		if (GetCommandLineSwitchString("/netkeys", path, sizeof(path))) {
			FILE* file = fopen(path, "r");
			char line[128];
			while (file && count < 256 && fgets(line, sizeof(line), file)) {
				float seconds;
				sStep& step = steps[count];
				step.name[0] = 0;
				if (sscanf(line, "%f %15s %31s", &seconds, step.what, step.name) >= 2) {
					step.at = (unsigned int) (seconds * 1000.0f);
					count++;
				}
			}
			if (file) {
				fclose(file);
			}
		}
	}
	if (g_gfxShot > 0 && shot[0]) {
		Log("shot %s frame-%06d", shot, g_gfxShot);
		shot[0] = 0;
		g_gfxShot = 0;
	}
	if (down && p_now >= release) {
		Platform::SetKey(down, 0);
		down = 0;
	}
	if (!start && gTheGameManager.pMenuManager && gTheGameManager.pMenuManager->CurrMenuType == tMenuPlusLobby) {
		start = p_now;
	}
	if (!start || next >= count || down || shot[0] || p_now - start < steps[next].at) {
		return;
	}
	const sStep& step = steps[next++];
	static const struct {
		const char* name;
		int key;
	} keys[] = {{"UP", 0xc8}, {"DOWN", 0xd0}, {"LEFT", 0xcb}, {"RIGHT", 0xcd}, {"ENTER", 0x1c}, {"ESC", 0x01},
		{"SPACE", 0x39}};
	if (!strcmp(step.what, "QUIT")) {
		Log("quit");
		cSecondaryManager::RequestExitGame();
		return;
	}
	if (!strcmp(step.what, "SHOT")) {
		snprintf(shot, sizeof(shot), "%s", step.name);
		g_gfxShot = -1;
		return;
	}
	for (int i = 0; i < 7; i++) {
		if (!strcmp(step.what, keys[i].name)) {
			down = keys[i].key;
			release = p_now + 120;
			Platform::SetKey(down, 1);
		}
	}
}

// The local player's record, with player one's keys whichever racer it drives.
void MakeRecord()
{
	static cControlData s_history[1];
	s_record = new (s_recordMemory) cController(0);
	s_record->pData = s_history;
	s_record->m_HighInputFrame = 0;
	s_record->DoesNotReplay = 0;
	gpGameData->m_ControllerMappings[0].MapController(s_record);
	s_previous = cControlData();
}

// --- /netbot: drives along waypoints (tools/steer), a function of the state at the last tick

float s_way[2048][2];
int s_numWay = -1, s_at = -1;
unsigned int s_slow, s_back;

void Bot(cControlData& p_data, unsigned int p_tick)
{
	if (s_numWay < 0) {
		s_numWay = 0;
		char path[MAX_PATH];
		GetCommandLineSwitchString("/netbot", path, sizeof(path));
		FILE* file = fopen(path, "r");
		char line[128], a[32], b[32];
		while (file && fgets(line, sizeof(line), file)) {
			if (sscanf(line, "%31s %31s", a, b) == 2 && a[0] != '#' && (a[0] == '-' || (a[0] >= '0' && a[0] <= '9')) &&
				s_numWay < 2048) {
				s_way[s_numWay][0] = atoi(a) / 100.0f;
				s_way[s_numWay++][1] = atoi(b) / 100.0f;
			}
		}
		if (file) {
			fclose(file);
		}
	}
	p_data = cControlData();
	cLegoRacer* racer = Racer(s_isHost ? 0 : 1);
	cMobilePhysics* body = racer ? racer->GetCurrentMobile() : 0;
	p_data.SetButton(0, 1.0f);
	// fire now and then, so that pickups are used
	if ((p_tick + (s_isHost ? 0 : 37)) % 75 < 3) {
		p_data.SetButton(3, 1.0f);
	}
	if (s_numWay < 3 || !body) {
		return;
	}
	float px = body->Pos.x, pz = body->Pos.z, vx = body->Vel.x, vz = body->Vel.z;
	int best = -1;
	float bestDistance = 0;
	int from = s_at < 0 ? 0 : s_at, count = s_at < 0 ? s_numWay : 40;
	for (int k = 0; k < count; k++) {
		int i = (from + k) % s_numWay;
		float dx = s_way[i][0] - px, dz = s_way[i][1] - pz, d = dx * dx + dz * dz;
		if (best < 0 || d < bestDistance) {
			best = i;
			bestDistance = d;
		}
	}
	s_at = best;
	const float* target = s_way[(best + (s_isHost ? 4 : 5)) % s_numWay];
	float dx = target[0] - px, dz = target[1] - pz;
	float v2 = vx * vx + vz * vz;
	if (v2 >= 1.0f) {
		s_slow = 0;
	}
	else if (!s_slow) {
		s_slow = p_tick;
	}
	else if (p_tick - s_slow > 60 && p_tick > s_first + 300) {
		s_back = p_tick + 45;
		s_slow = 0;
	}
	float cross = vx * dz - vz * dx, dot = vx * dx + vz * dz;
	float limit = 0.06f * (dot > 0 ? dot : -dot);
	float axis = 0;
	if (v2 >= 4.0f && (dot < 0 || cross > limit || cross < -limit)) {
		axis = cross > 0 ? -1.0f : 1.0f;
	}
	if (p_tick < s_back) {
		p_data.SetButton(0, 0.0f);
		p_data.SetButton(2, 1.0f);
		axis = 1.0f;
	}
	p_data.SetAxis(0, axis);
}

unsigned int Sample(unsigned int p_tick)
{
	gpControlInterface->PollInputDevices(1); // reads the devices
	s_previous = s_record->CurrentData;
	s_record->pData[0] = s_previous;
	s_record->CurrentData = cControlData();
	gpControlInterface->PollInputDevice(s_record, 1);
	cControlData data = s_record->CurrentData;
	if (HasCommandLineSwitch("/netbot")) {
		Bot(data, p_tick);
	}
	return Pack(data);
}

// --- sound buffers and voices

int Referenced(cPS2SoundInterface* p_sound, void* p_unknown)
{
	for (int i = 0; i < c_voices; i++) {
		cSoundVoice& voice = p_sound->m_Voices[i];
		if (voice.m_Buffer == p_unknown || (void*) voice.m_pBuffer3D == p_unknown || (void*) voice.m_p3DBuffer == p_unknown) {
			return 1;
		}
	}
	for (int j = 0; j < 0x100; j++) {
		if (p_sound->m_Samples[j].m_pBuffer == p_unknown) {
			return 1;
		}
	}
	return 0;
}

int HoldPointer(void* p_unknown)
{
	if (!p_unknown) {
		return 0;
	}
	for (int i = 0; i < s_numHeld; i++) {
		if (s_held[i] == p_unknown) {
			return 1;
		}
	}
	if (s_numHeld >= c_held) {
		return 0;
	}
	s_held[s_numHeld++] = p_unknown;
	return 1;
}

void ReleaseHeld()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(0);
	for (int i = 0; i < s_numHeld; i++) {
		if (!sound || !Referenced(sound, s_held[i])) {
			((IUnknown*) s_held[i])->Release();
		}
	}
	s_numHeld = 0;
}

void SaveVoices()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(0);
	for (int i = 0; sound && i < c_voices; i++) {
		cSoundVoice& voice = sound->m_Voices[i];
		sVoice& saved = s_voices[i];
		saved.active = voice.m_Active;
		saved.buffer = voice.m_Buffer;
		saved.buffer3d = (void*) voice.m_pBuffer3D;
		saved.extra = (void*) voice.m_p3DBuffer;
		saved.sample = voice.m_pSample;
		saved.owner = voice.m_pOwner;
		memcpy(saved.name, &voice.m_Name, sizeof(saved.name));
		saved.play = voice.m_PlayPending;
		saved.rewind = voice.m_RewindPending;
	}
}

// The voices after the ticks were run again against those the mixer is playing: a sound that was already started is not
// started again, and one that the corrected ticks never made stops.
void MergeVoices()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(0);
	if (!sound) {
		return;
	}
	static unsigned char claimed[c_voices];
	memset(claimed, 0, sizeof(claimed));
	for (int i = 0; i < c_voices; i++) {
		cSoundVoice& voice = sound->m_Voices[i];
		if (!voice.m_Active) {
			continue;
		}
		int found = -1;
		for (int k = 0; k < c_voices; k++) {
			int j = (i + k) % c_voices;
			sVoice& old = s_voices[j];
			if (old.active && !claimed[j] && old.owner == voice.m_pOwner && old.sample == voice.m_pSample &&
				!memcmp(old.name, &voice.m_Name, sizeof(old.name))) {
				found = j;
				break;
			}
		}
		if (found < 0) {
			continue;
		}
		claimed[found] = 1;
		sVoice& old = s_voices[found];
		if (voice.m_Buffer != old.buffer) {
			HoldPointer(voice.m_Buffer);
			HoldPointer((void*) voice.m_pBuffer3D);
			HoldPointer((void*) voice.m_p3DBuffer);
			voice.m_Buffer = old.buffer;
			*(void**) &voice.m_pBuffer3D = old.buffer3d;
			*(void**) &voice.m_p3DBuffer = old.extra;
		}
		voice.m_PlayPending = old.play;
		voice.m_RewindPending = old.rewind;
	}
	for (int j = 0; j < c_voices; j++) {
		sVoice& old = s_voices[j];
		if (old.buffer && !Referenced(sound, old.buffer)) {
			old.buffer->Stop();
			HoldPointer(old.buffer);
			HoldPointer(old.buffer3d);
			HoldPointer(old.extra);
		}
	}
}

// --- snapshots

void Grow(sSlot& p_slot, size_t p_size)
{
	if (p_size > p_slot.capacity) {
		p_slot.capacity = p_size + p_size / 8;
		p_slot.buffer = (unsigned char*) realloc(p_slot.buffer, p_slot.capacity); // the system's, not the game's heap
	}
}

// Calls p_call(address, size) for what a snapshot holds: allocated blocks whole, free blocks' headers, the ranges.
template <class T>
void Walk(T& p_call)
{
	unsigned char* start = (unsigned char*) gpHeapStart;
	unsigned char* end = start + gHeapSize;
	sMemBlock* free = gpHeaders;
	for (sMemBlock* block = gpHeapStart; (unsigned char*) block < end && block->m_Size; block += block->m_Size) {
		if (block == free) {
			free = free->m_pNext;
			p_call((unsigned char*) block, sizeof(sMemBlock));
		}
		else {
			p_call((unsigned char*) block, block->m_Size * sizeof(sMemBlock));
		}
	}
	for (int i = 0; i < s_numRanges; i++) {
		p_call(s_ranges[i].address, s_ranges[i].size);
	}
}

// Before each piece of a snapshot.
struct sPiece {
	unsigned char* address;
	size_t size; // 0: the end
};

struct sWriter {
	sSlot& slot;
	size_t at;
	void operator()(unsigned char* p_address, unsigned int p_size)
	{
		sPiece piece = {p_address, p_size};
		Grow(slot, at + sizeof(piece) + p_size + sizeof(piece));
		memcpy(slot.buffer + at, &piece, sizeof(piece));
		memcpy(slot.buffer + at + sizeof(piece), p_address, p_size);
		at += sizeof(piece) + p_size;
	}
};

void Save(unsigned int p_tick)
{
	double start = Ms();
	sSlot& slot = s_slots[p_tick % (c_window + 1)];
	sWriter writer = {slot, 0};
	Walk(writer);
	memset(slot.buffer + writer.at, 0, sizeof(sPiece));
	slot.tick = p_tick;
	s_snapshotBytes = writer.at;
	s_saveMs += Ms() - start;
	s_saves++;
}

// The streamed sounds (music, commentary) are fed by their own clocks, the music by a thread of its own: not rolled back,
// and not even for a moment (the thread would read and write the old state).
void LiveStreams(sRange* p_out)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(0);
	p_out[0].address = sound ? (unsigned char*) sound->m_pMusicStream : 0;
	p_out[0].size = p_out[0].address ? sizeof(cWavStream) : 0;
	p_out[1].address = sound ? (unsigned char*) sound->m_pCommentaryPlayer : 0;
	p_out[1].size = p_out[1].address ? sizeof(cCommentaryPlayer) : 0;
}

// memcpy, less the parts of the target that p_skip names.
void CopyAround(unsigned char* p_to, const unsigned char* p_from, unsigned int p_size, const sRange* p_skip, int p_count)
{
	for (int i = 0; i < p_count; i++) {
		unsigned char* start = p_skip[i].address;
		unsigned char* end = start + p_skip[i].size;
		if (start < p_to + p_size && end > p_to && start != end) {
			if (start > p_to) {
				CopyAround(p_to, p_from, start - p_to, p_skip + i + 1, p_count - i - 1);
			}
			if (end < p_to + p_size) {
				CopyAround(end, p_from + (end - p_to), p_to + p_size - end, p_skip + i + 1, p_count - i - 1);
			}
			return;
		}
	}
	memcpy(p_to, p_from, p_size);
}

int Restore(unsigned int p_tick)
{
	sSlot& slot = s_slots[p_tick % (c_window + 1)];
	if (slot.tick != p_tick || !slot.buffer) {
		return 0;
	}
	double start = Ms();
	Platform::sLock* lock = gpControlInterface->LockControlInterface(); // the input polling thread
	unsigned int frame = gpControlInterface->m_Frame;
	sRange live[2];
	LiveStreams(live);
	const unsigned char* at = slot.buffer;
	for (;;) {
		sPiece piece;
		memcpy(&piece, at, sizeof(piece));
		if (!piece.size) {
			break;
		}
		CopyAround(piece.address, at + sizeof(piece), (unsigned int) piece.size, live, 2);
		at += sizeof(piece) + piece.size;
	}
	gpControlInterface->m_Frame = frame;
	if (lock) {
		gpControlInterface->UnlockControlInterface(lock);
	}
	s_restoreMs += Ms() - start;
	s_restores++;
	return 1;
}

// --- the hash two sides compare: the generators, the racers, every physical object (place, turn, speed) but the HUD's arrow

// The arrow to the next checkpoint hangs in front of the camera, at a place that depends on the player's own choice of
// split screen. Nothing in the race reads it.
int HudArrow(cObject* p_object)
{
	cHUDManager* manager = gTheGameManager.pHUDManager;
	for (int i = 0; manager && i < manager->NumHUDs; i++) {
		if (manager->pHUDs[i] && p_object == (cObject*) manager->pHUDs[i]->pCPArrow) {
			return 1;
		}
	}
	return 0;
}

// The objects of the last ticks, for the log of a desync (compare the two sides' logs).
enum { c_seenTicks = 64, c_seenObjects = 1024 };
struct sSeen {
	char name[24];
	Vector position;
};
sSeen s_seen[c_seenTicks][c_seenObjects];
int s_numSeen[c_seenTicks];

void LogObjects(unsigned int p_tick)
{
	if (p_tick + c_seenTicks <= s_next) {
		return;
	}
	for (int i = 0; i < s_numSeen[p_tick % c_seenTicks]; i++) {
		const sSeen& seen = s_seen[p_tick % c_seenTicks][i];
		if (s_log) {
			fprintf(s_log, "object tick %u %d %.24s %.9g %.9g %.9g\n", p_tick, i, seen.name, seen.position.x, seen.position.y, seen.position.z);
		}
	}
}

void Hash(unsigned int* p_out, unsigned int p_tick)
{
	unsigned int h = 2166136261u;
	cRandom* random = g_pRandomMade;
	if (random) {
		h = Fnv(h, &random->m_Float0.ran, 4);
		h = Fnv(h, &random->m_Int0.m_Seed, 4);
	}
	p_out[0] = h;

	// The cosmetic pair too: it places loose bricks and splashes, which are physical objects.
	h = 2166136261u;
	if (random) {
		h = Fnv(h, &random->m_Float1.ran, 4);
		h = Fnv(h, &random->m_Int1.m_Seed, 4);
	}
	p_out[1] = h;

	h = 2166136261u;
	cRaceManager* race = RaceManager();
	cCheckPointSupervisor* supervisor = race ? race->m_pCheckPointSupervisor : 0;
	if (race) {
		h = Fnv(h, &race->m_State, 4);
	}
	for (int i = 0; supervisor && i < supervisor->m_RacerCount && i < 8; i++) {
		const cCheckPointObjectInfo& info = supervisor->m_Racers[i];
		cMobilePhysics* body = info.pObject;
		h = Fnv(h, &info.Lap, 4);
		h = Fnv(h, &info.RacePosition, 4);
		h = Fnv(h, &info.CurrentCPIndex, 4);
		h = Fnv(h, &body->Rot, 16);
		h = Fnv(h, &body->Pos, 12);
		h = Fnv(h, &body->Vel, 12);
		h = Fnv(h, &body->w, 12);
	}
	p_out[2] = h;

	h = 2166136261u;
	int seen = 0;
	for (int k = 0; k < cObjectList::NumOfWorldObjects; k++) {
		cObject* object = cObjectList::ppMainpObjectList[k];
		if (cPS2SoundInterface::ObjectHasPhysics(object) && !HudArrow(object)) {
			Vector position;
			cPS2SoundInterface::ObjectGetPositionVector(object, &position);
			h = Fnv(h, &position, 12);
			h = Fnv(h, &object->pPhysicsObject->Rot, 16);
			if (object->pPhysicsObject->IsMobile(0)) {
				h = Fnv(h, &((cMobilePhysics*) object->pPhysicsObject)->Vel, 12);
			}
			if (seen < c_seenObjects) {
				memcpy(s_seen[p_tick % c_seenTicks][seen].name, &object->Name, 24);
				s_seen[p_tick % c_seenTicks][seen++].position = position;
			}
		}
	}
	p_out[3] = h;
	s_numSeen[p_tick % c_seenTicks] = seen;
}

// --- a tick

void SetInputs(unsigned int p_tick, unsigned int p_local, unsigned int p_remote)
{
	for (int i = 0; i < 2; i++) {
		cControlData data = Unpack(i == (s_isHost ? 0 : 1) ? p_local : p_remote);
		cController* record = Record(i);
		record->pData[p_tick & 0x3fff] = data;
		record->m_HighInputFrame = p_tick;
		record->CurrentData = data;
	}
}

// What AppMainLoop's loop does for one tick (and what UpdateNewFrame sets before it).
void RunTick(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	unsigned int rate = cAtomPhysics::PhysicsFPS;
	p_timer->m_Sec = p_timer->m_LastSec = p_timer->m_Ticks / rate;
	p_timer->m_Usec = p_timer->m_LastUsec = ((p_timer->m_Ticks % rate) * 1000000) / rate;
	p_list->DoNetworkStoreRecall(&p_timer->m_Ticks);
	if (cObjectList::PhysicalAndCollidablesValid != 1) {
		p_list->ValidatePhysicalAndCollidables();
	}
	SubFrame::BeginTick();
	p_list->StoreOldPQ();
	p_list->MoveAllObjects(p_dt);
	p_list->UpdateAllObjects(p_dt);
	NetSimSettle();
	p_timer->m_Ticks++;
}

// p_tick is netplay's own count: the game's (m_Ticks) starts over during the race's first tick.
void Step(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt, unsigned int tick)
{
	// The other side's controls, or the last known ones.
	unsigned int remote = s_remoteInput[(tick <= s_remote ? tick : s_remote) % c_ring];
	s_usedInput[tick % c_ring] = remote;
	SetInputs(tick, s_localInput[tick % c_ring], remote);
	for (int i = 0; s_cut && tick == s_first + s_cut && i < 2; i++) {
		Racer(i)->m_pRaceProgress->Lap = Racer(i)->m_pRaceProgress->NumLaps + 1;
	}
	RunTick(p_list, p_timer, p_dt);
	Hash(s_hash[tick % c_ring], tick);
	cRaceManager* race = RaceManager();
	if (!s_finish && race && race->m_State >= tRaceManagerStateFinishing && race->m_State < tRaceManagerStateEnded) {
		s_finish = tick;
	}
}

void Rollback(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	unsigned int from = s_rollback;
	s_rollback = (unsigned int) -1;
	SaveVoices();
	if (!Restore(from)) {
		Log("ERROR no snapshot of tick %u (next %u, remote %u)", from, s_next, s_remote);
		return;
	}
	if (s_finish >= from) {
		s_finish = 0;
	}
	s_resim = 1;
	for (unsigned int tick = from; tick < s_next; tick++) {
		if (tick > from && tick > s_remote) {
			Save(tick);
		}
		Step(p_list, p_timer, p_dt, tick);
	}
	s_resim = 0;
	MergeVoices();
	s_rollbacks++;
	s_rollbackTicks += s_next - from;
	if (s_next - from > s_deepest) {
		s_deepest = s_next - from;
	}
}

// --- the other side is gone, or the two disagree

const char* const c_notSame = "THE TWO GAMES ARE NOT THE SAME BUILD";

void Alone(const char* p_why, int p_tell)
{
	Log("%s (tick %u)", p_why, s_next);
	if (p_tell) {
		for (int i = 0; i < 3; i++) {
			SendSimple(eBye);
		}
	}
	if (s_phase == eRace || s_phase == eSync) {
		s_peerGone = 1;
		if (s_phase == eSync) {
			s_clockStart = Ms();
		}
		s_phase = eFree;
		s_over = s_next > 1 ? s_next - 1 : 1;
		int other = s_isHost ? 1 : 0;
		if (Racer(other) && Racer(other)->m_RacerControl == tRacerControlHuman) {
			gTheGameManager.SetHumanInputRecorded(Racer(other), 0);
			Racer(other)->SetRacerControl(tRacerControlComputer);
		}
		Message(p_why, 6000);
	}
	else if (s_phase == eFree) {
		s_peerGone = 1; // Detach unpairs
		Message(p_why, 6000); // this race is ours alone already; Detach ends it
	}
	else if (s_phase == eLoading) {
		s_peerGone = 1;
		Message(p_why, 6000); // and goes alone once loaded (EnterSync)
	}
	else {
		Note(p_why, 8000);
		Unpair();
	}
}

// --- receiving

// /netstates file: a line per tick, its hashes, once the tick is final. tools/netplay_test.py compares the two sides' files:
// every tick, not only those whose hash got through.
void WriteStates(unsigned int p_until)
{
	for (; s_states && s_written < p_until; s_written++) {
		unsigned int* hash = s_hash[(s_written + 1) % c_ring];
		fprintf(s_states, "%d %u %08x %08x %08x %08x\n", s_racesDone + 1, s_written + 1 - s_first, hash[0], hash[1], hash[2], hash[3]);
	}
}

void CompareHashes()
{
	unsigned int confirmed = s_next - 1 < s_remote ? s_next - 1 : s_remote;
	WriteStates(confirmed);
	for (unsigned int tick = s_checked + 1; tick <= confirmed; tick++) {
		if (s_peerHashTick[tick % c_ring] != tick) {
			continue;
		}
		unsigned int* a = s_hash[tick % c_ring];
		unsigned int* b = s_peerHash[tick % c_ring];
		s_compared++;
		s_checked = tick;
		if (memcmp(a, b, sizeof(s_hash[0]))) {
			char text[96];
			Log("DESYNC at tick %u: random %08x/%08x cosmetic %08x/%08x racers %08x/%08x objects %08x/%08x", tick, a[0],
				b[0], a[1], b[1], a[2], b[2], a[3], b[3]);
			for (unsigned int k = 4; k-- > 0;) {
				LogObjects(tick - k);
			}
			snprintf(text, sizeof(text), "OUT OF STEP WITH THE OTHER PLAYER");
			Alone(text, 1);
			return;
		}
	}
}

void ReceiveInput(const sPacket& p_packet)
{
	unsigned int now = (unsigned int) Ms();
	s_peerSendMs = p_packet.input.sendMs;
	s_peerSendAt = now;
	if (p_packet.input.echoMs) {
		int rtt = (int) (now - p_packet.input.echoMs - p_packet.input.echoHeld);
		if (rtt >= 0 && rtt < 5000) {
			s_rtt = s_rtt ? (s_rtt * 7 + rtt) / 8 : rtt;
		}
	}
	if (p_packet.input.tick >= s_remoteTick && p_packet.input.tick < s_next + c_ring) {
		s_remoteTick = p_packet.input.tick;
		s_remoteTickAt = now;
	}
	if (p_packet.input.ack > s_acked && p_packet.input.ack <= s_local) {
		s_acked = p_packet.input.ack;
	}
	for (unsigned int i = 0; i < p_packet.input.count && i < c_inputs; i++) {
		unsigned int tick = p_packet.input.first + i;
		if (tick != s_remote + 1 || tick >= s_next + c_ring / 2) {
			continue;
		}
		s_remoteInput[tick % c_ring] = p_packet.input.inputs[i];
		s_remote = tick;
		s_progress = now;
		if (tick < s_next && p_packet.input.inputs[i] != s_usedInput[tick % c_ring] && tick < s_rollback) {
			s_rollback = tick;
		}
	}
	unsigned int hashTick = p_packet.input.hashTick;
	if (hashTick > s_checked && hashTick < s_next + c_ring / 2) {
		s_peerHashTick[hashTick % c_ring] = hashTick;
		memcpy(s_peerHash[hashTick % c_ring], p_packet.input.hash, sizeof(p_packet.input.hash));
	}
}

// Is the datagram as long as what its type says it holds? What it does not hold would be read from the one before it.
int Complete(const sPacket& p_packet, int p_size)
{
	int header = (int) ((const char*) &p_packet.hello - (const char*) &p_packet);
	int size = p_size - header;
	if (size < 0 || p_packet.magic != c_magic) {
		return 0;
	}
	switch (p_packet.type) {
	case eHello:
		return size == sizeof(p_packet.hello);
	case eReject:
		return size == sizeof(p_packet.reject);
	case eState:
		return size == sizeof(p_packet.state);
	case eStart:
		return size == sizeof(p_packet.start);
	case eInput: {
		int fixed = (int) ((const char*) p_packet.input.inputs - (const char*) &p_packet.input);
		return size >= fixed && p_packet.input.count <= c_inputs && size == fixed + (int) p_packet.input.count * 4;
	}
	}
	return size == 0;
}

// A lobby state from the other side. Nothing in it is taken without a check.
void ReceiveState(const sPacket& p_packet)
{
	Lobby::sState& lobby = Lobby::State();
	static Lobby::sPlayer player;
	Lobby::sSeries series;
	memcpy(&player, p_packet.state, sizeof(player));
	memcpy(&series, p_packet.state + sizeof(player), sizeof(series));
	if (player.ready < 0 || player.ready > 1 || player.round < 0 || player.round > Lobby::c_maxRaces ||
		!Lobby::ValidCards(player.cards)) {
		return;
	}
	if (s_phase != eLobby) {
		// The joiner is ready and has not seen our start.
		if (s_isHost && s_started && player.ready && (s_phase == eLoading || s_phase == eSync)) {
			SendState(); // it may be behind on what the start refers to
			s_link->Send(s_peer, &s_startPacket, (int) (8 + sizeof(s_startPacket.start)));
		}
		return;
	}
	if (!Lobby::FrontEnd()) {
		return;
	}
	if (!Lobby::Valid(player.loadout)) {
		static int told;
		if (!told++) {
			Note("THE OTHER PLAYER'S CAR CANNOT BE READ", 8000);
		}
		return;
	}
	lobby.peer = player;
	lobby.peerLoadout = 1;
	if (!s_isHost && Lobby::ValidSeries(series)) {
		// Ready was for what was shown: a change takes it back.
		if (series.mode != lobby.series.mode || series.world != lobby.series.world ||
			series.track != lobby.series.track || series.round != lobby.series.round) {
			lobby.me.ready = 0;
		}
		lobby.series = series;
	}
}

// The host's start, to the joiner.
void ReceiveStart(const sPacket& p_packet)
{
	Lobby::sState& lobby = Lobby::State();
	Lobby::sSeries series;
	memcpy(&series, p_packet.start.series, sizeof(series));
	if (s_isHost || s_phase != eLobby || !lobby.me.ready || !lobby.peerLoadout || !Lobby::FrontEnd() ||
		gTheGameManager.pMenuManager->CurrMenuType != tMenuPlusLobby || !Lobby::ValidSeries(series) ||
		series.round >= series.count || p_packet.start.delay < 0 || p_packet.start.delay > 16 ||
		p_packet.start.detail < 1 || p_packet.start.detail > 10 ||
		p_packet.start.loadout[0] != LoadoutHash(lobby.peer.loadout) ||
		p_packet.start.loadout[1] != LoadoutHash(lobby.me.loadout)) {
		return;
	}
	if (series.mode == Lobby::eModeTour && series.round > 0 &&
		(memcmp(p_packet.start.cards[0], lobby.peer.cards, sizeof(lobby.peer.cards)) ||
			memcmp(p_packet.start.cards[1], lobby.me.cards, sizeof(lobby.me.cards)))) {
		return;
	}
	lobby.series = series;
	StartRace(p_packet.start.seed, p_packet.start.delay, p_packet.start.detail);
}

void Receive()
{
	sPacket packet;
	int size, from;
	s_link->Pump();
	while ((size = s_link->Receive(from, &packet, sizeof(packet))) > 0) {
		if (s_peerGone || !Complete(packet, size) || (s_peer >= 0 && from != s_peer)) {
			continue; // once there is a second player, nobody else gets in
		}
		if (s_isHost && s_peer < 0) {
			if (packet.type != eHello || s_phase != eLobby || !s_menuSince) {
				continue;
			}
			if (packet.hello.version != s_version) { // it does not take the place of the player who is expected
				sPacket reject;
				memset(&reject, 0, sizeof(reject));
				reject.magic = c_magic;
				reject.type = eReject;
				snprintf(reject.reject.reason, sizeof(reject.reject.reason), "%s", c_notSame);
				s_link->Refuse(from, &reject, 8 + sizeof(reject.reject));
				Log("refused: version %08x, ours %08x", packet.hello.version, s_version);
				continue;
			}
			s_link->Accept(from);
			s_peer = from;
			Log("player 2 at %s", s_link->Name(from));
		}
		s_lastHeard = (unsigned int) Ms();
		switch (packet.type) {
		case eHello:
			if (!s_isHost || s_phase != eLobby || !s_menuSince || packet.hello.version != s_version) {
				break;
			}
			if (!s_welcomed) {
				s_welcomed = 1;
				s_progress = s_lastHeard;
			}
			Lobby::State().note = 0;
			SendSimple(eWelcome);
			break;
		case eWelcome:
			if (!s_isHost && s_phase == eLobby && !s_welcomed) {
				s_welcomed = 1;
				Lobby::State().note = 0;
				Log("connected to the host");
			}
			break;
		case eReject:
			if (!s_isHost && s_phase == eLobby && !s_rejected) {
				// Not the text that came: the game's text code replaces codes in it, into arrays of a fixed size.
				s_rejected = 1;
				Note(c_notSame, 0);
			}
			break;
		case eState:
			if (s_welcomed) {
				ReceiveState(packet);
			}
			break;
		case eStart:
			if (s_welcomed) {
				ReceiveStart(packet);
			}
			break;
		case eLoaded:
			if (s_isHost && s_phase >= eLoading) {
				s_peerLoaded = 1;
				if (s_phase == eRace) {
					SendSimple(eGo);
				}
			}
			break;
		case eGo:
			if (!s_isHost && s_phase >= eLoading) {
				s_go = 1;
			}
			break;
		case eInput:
			if (s_phase == eRace || s_phase == eFree) {
				ReceiveInput(packet);
			}
			else if (s_phase == eSync && !s_isHost) {
				s_go = 1; // the host is racing: the go got lost
			}
			else if (s_phase == eLobby) {
				s_peerRacingAt = s_lastHeard;
			}
			break;
		case eBye:
			if (!s_welcomed) {
				break; // said three times
			}
			Alone("THE OTHER PLAYER HAS LEFT", 0);
			break;
		}
	}
}

// --- phases

// /netunlike: what a player with another PC and another save has.
void Unlike()
{
	int what = GetCommandLineSwitchInt("/netunlike");
	if (what & 1) {
		gpGameData->m_DetailLevel = 3;
		gpGameData->m_ImageQuality = 2;
		gpRenderer->SetOptions(gpGameData->m_DetailLevel, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
	}
	if (what & 2) {
		gpGameData->m_ViewportSetup = tViewportVertical;
	}
	for (int i = 0; (what & 4) && i < 25; i++) {
		gpGameData->m_NumberOfLapsPerTrack[i] = 7;
	}
	if (what & 8) {
		gpGameData->m_CatchUp = !gpGameData->m_CatchUp;
	}
	if (what & 16) {
		gpGameData->m_SFXVolume = 0.0f;
		gpGameData->m_MusicVolume = 0.0f;
	}
}

void EnterSync(cGameLoopTimeController* p_timer)
{
	s_first = s_next = p_timer->m_Ticks;
	for (int i = 0; i < 2; i++) {
		s_racerId[i] = Racer(i)->m_RacerID;
		cController* record = Record(i);
		record->IsRemote = 1;
		record->RecordData = 1;
	}
	// Controls of the first delay ticks are nothing on both sides.
	memset(s_localInput, 0, sizeof(s_localInput));
	memset(s_remoteInput, 0, sizeof(s_remoteInput));
	memset(s_peerHashTick, 0, sizeof(s_peerHashTick));
	s_local = s_remote = s_acked = s_first + s_delay - 1;
	s_checked = s_written = s_first - 1;
	s_rollback = (unsigned int) -1;
	s_finish = s_over = 0;
	// Nothing of the race before.
	s_remoteTick = s_remoteTickAt = 0;
	s_at = -1;
	s_slow = s_back = 0;
	Input::SetLocalPlayer(s_isHost ? 0 : 1);
	MakeRecord();
	// Touch every snapshot buffer now: its first use costs tens of milliseconds, which would be a hitch in the race.
	for (int k = 0; k <= c_window; k++) {
		Save(s_first + k);
		s_slots[(s_first + k) % (c_window + 1)].tick = 0;
	}
	s_saveMs = 0;
	s_saves = 0;
	s_phase = eSync;
	s_lastHeard = s_progress = (unsigned int) Ms();
	s_lastSent = 0;
	Log("loaded: first tick %u, laps %d", s_first, gpRaceData->NumberOfLaps);
	if (s_peerGone) {
		s_peerGone = 0;
		Alone("THE OTHER PLAYER HAS LEFT", 0);
	}
}

void Begin()
{
	s_phase = eRace;
	s_clockStart = Ms();
	s_lastHeard = s_progress = (unsigned int) s_clockStart;
	Log("start");
}

void Detach(cGameLoopTimeController* p_timer)
{
	Log("left the race");
	Input::SetLocalPlayer(-1);
	ClearMessage();
	for (int i = 0; i < 2; i++) {
		if (gTheGameManager.pControllers[s_racerId[i]]) {
			gTheGameManager.pControllers[s_racerId[i]]->IsRemote = 0;
		}
	}
	ReleaseHeld();
	if (s_ownDetail >= 0) { // the player's own settings, which a save would write
		memcpy(&gpGameData->m_DetailLevel, &s_ownDetail, sizeof(gpGameData->m_DetailLevel));
		gpGameData->m_CatchUp = s_ownCatchUp;
		gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1] = s_ownTrackLaps;
		gpGameData->m_RumbleOn[s_isHost ? 1 : 0] = s_ownRumble;
		gpRenderer->SetOptions(s_ownDetail, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
		s_ownDetail = -1;
	}
	// Back to the lobby, with the same player or waiting for one.
	Tour::NetEnd();
	s_phase = eLobby;
	s_inRace = s_started = s_peerLoaded = s_go = 0;
	s_over = s_continueAt = 0;
	s_menuSince = 0;
	s_lastHeard = (unsigned int) Ms();
	Lobby::State().me.ready = Lobby::State().peer.ready = 0;
	if (s_peerGone) {
		Note("THE OTHER PLAYER HAS LEFT", 8000);
		Unpair();
	}
	p_timer->ResetTimer(0);
}

void Stats(const char* p_what)
{
	unsigned int last = s_over ? s_over : s_next - 1;
	Log("%s: tick %u remote %u, rollbacks %u (%u ticks, deepest %u), stalls %u, hashes equal %u, rtt %d ms, snapshot "
		"%u kB, save %.2f ms, restore %.2f ms, hash %08x %08x %08x %08x",
		p_what, s_next, s_remote, s_rollbacks, s_rollbackTicks, s_deepest, s_stalls, s_compared, s_rtt,
		s_snapshotBytes / 1024, s_saves ? s_saveMs / s_saves : 0.0, s_restores ? s_restoreMs / s_restores : 0.0,
		s_hash[last % c_ring][0], s_hash[last % c_ring][1], s_hash[last % c_ring][2], s_hash[last % c_ring][3]);
}

void Leave()
{
	Stats("end");
	cSecondaryManager::RequestExitGame();
	s_end = 0;
}

class cNetplay : public cNetplayHooks {
public:
	void Frame()
	{
		if (s_phase == eUnread) {
			Configure();
			if (s_phase == eLobby) {
				gTheGameManager.m_BootVideosPlayed = 1; // straight to the menu
			}
		}
		if (s_phase == eOff) {
			if (s_left) {
				RunScript((unsigned int) Ms());
			}
			if (s_text && s_textUntil && (unsigned int) Ms() > s_textUntil) {
				ClearMessage();
			}
			return;
		}
		Receive();
		unsigned int now = (unsigned int) Ms();
		if (s_text && s_textUntil && now > s_textUntil) {
			ClearMessage();
		}
		RunScript(now);
		if (s_phase == eLobby) {
			Lobby(now);
		}
		else if (s_phase == eSync) {
			if (s_isHost && s_peerLoaded) {
				SendSimple(eGo);
				Begin();
			}
			else if (!s_isHost && s_go) {
				Begin();
			}
			else if (now - s_lastSent > 100) {
				if (!s_isHost) {
					SendSimple(eLoaded);
				}
				s_lastSent = now;
			}
		}
		else if (s_phase == eFree && s_inRace && Lobby::State().autoReady) {
			AutoContinue(now);
		}
		if (s_phase > eOff && !s_peerGone && s_peer >= 0) {
			// Loading stops the main loop, and the first sight of the menu may be far off.
			unsigned int limit = s_phase == eRace ? 5000 : s_phase == eLoading || s_phase == eSync ? 90000 : 0;
			if (s_phase == eLobby && s_welcomed) {
				limit = 60000;
			}
			// Somebody who sends datagrams but no controls would hold this side for ever, without a pause menu to leave by.
			unsigned int stuck = s_phase == eRace ? 10000 : s_phase == eSync ? 90000 : 0;
			if ((limit && (int) (now - s_lastHeard) > (int) limit) || // StartRace stamps it later than `now`
				(stuck && (int) (now - s_progress) > (int) stuck)) {
				Alone("LOST THE CONNECTION", 1);
			}
		}
	}

	// /netauto: presses "back to the lobby" after a race.
	void AutoContinue(unsigned int p_now)
	{
		cMenuManager* menu = gTheGameManager.pMenuManager;
		if (!menu || menu->CurrMenuType != tMenuPostRace || menu->FadeMode != tMenuFadeModeNormal) {
			s_continueAt = 0;
			return;
		}
		if (!s_continueAt) {
			s_continueAt = p_now + 1500;
		}
		else if (p_now > s_continueAt) {
			s_continueAt = p_now + 1500;
			Log("back to the lobby");
			Platform::SetKey(0x1c, 1); // ENTER: its only row
			s_releaseEnter = p_now + 120;
		}
	}

	void Lobby(unsigned int p_now)
	{
		cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
		cMenuManager* pages = gTheGameManager.pMenuManager;
		::Lobby::sState& lobby = ::Lobby::State();
		if (s_releaseEnter && p_now > s_releaseEnter) {
			Platform::SetKey(0x1c, 0);
			s_releaseEnter = 0;
		}
		if (!::Lobby::FrontEnd()) {
			return;
		}
		static int s_unliked;
		if (!s_unliked++ && HasCommandLineSwitch("/netunlike")) {
			Unlike();
		}
		gTheGameManager.pDemoManager->ResetTimer(); // no attract mode while waiting
		if (!s_defaulted) {
			::Lobby::Default(lobby.me.loadout, s_isHost ? 0 : 1, s_car);
			s_defaulted = 1;
			if (!::Lobby::Valid(lobby.me.loadout)) {
				const sCharacterInfo& who = lobby.me.loadout.character;
				Log("ERROR the default car or driver does not pass the check: head %d face %d torso %d legs %d, %d bricks, "
					"chassis %d", who.HeadID, who.FaceID, who.TorsoID, who.LegsID, lobby.me.loadout.bricks.ActiveBricks,
					lobby.me.loadout.bricks.ChassisIndex);
			}
		}
		int atMenu = menu->SecState == tSSMenu;
		int onPage = atMenu && pages->CurrMenuType == tMenuPlusLobby && pages->FadeMode == tMenuFadeModeNormal;
		if (!s_menuSince) {
			s_menuSince = p_now;
		}
		if (atMenu && p_now - s_menuSince > 500 && pages->CurrMenuType == tMenuMainMenu &&
			pages->FadeMode == tMenuFadeModeNormal) {
			pages->StartNewRootMenu(tMenuPlusLobby);
			Log("lobby");
		}
		if (lobby.leave) {
			lobby.leave = 0;
			Leaving();
			return;
		}
		if (s_noteUntil && p_now > s_noteUntil) {
			s_noteUntil = 0;
			lobby.note = 0;
		}
		lobby.connected = s_welcomed;
		if (s_peerRacingAt && p_now - s_peerRacingAt < 500 && !s_noteUntil) {
			Note("THE OTHER PLAYER IS STILL IN THE RACE", 600);
		}
		if (onPage) {
			::Lobby::Refresh(pages);
		}
		if (p_now - s_lastSent > 200) {
			s_lastSent = p_now;
			if (!s_welcomed) {
				if (!s_isHost && !s_rejected) {
					sPacket packet;
					packet.hello.version = s_version;
					Send(packet, eHello, sizeof(packet.hello));
				}
			}
			else {
				SendState();
			}
		}
		if (!onPage || !s_welcomed || !lobby.peerLoadout) {
			return;
		}
		if (lobby.autoReady && ::Lobby::Picking() && p_now - s_menuSince > 1500) {
			::Lobby::Pick(s_isHost ? 0 : 1);
			return;
		}
		// A script (/netkeys) gets to see the final standings: no new series by itself.
		int shown = lobby.series.count > 1 && lobby.series.round >= lobby.series.count &&
			HasCommandLineSwitch("/netkeys");
		if (lobby.autoReady && !shown && !lobby.me.ready && p_now - s_menuSince > 1500) {
			lobby.me.ready = 1;
			lobby.me.round = lobby.series.round < lobby.series.count ? lobby.series.round : 0;
		}
		int round = lobby.series.round < lobby.series.count ? lobby.series.round : 0;
		int held = 0;
		for (int i = 0; i < tTourCardCount; i++) {
			held += lobby.peer.cards[i];
		}
		int carded = lobby.series.mode != ::Lobby::eModeTour || !round || held == round; // theirs is picked
		if (s_isHost && lobby.me.ready && lobby.peer.ready && lobby.peer.round == round && carded) {
			::Lobby::StartSeries(lobby.series, s_seed, s_netLaps);
			unsigned int seed = NetSystem::Seed() + s_seed;
			s_startPacket.magic = c_magic;
			s_startPacket.type = eStart;
			s_startPacket.start.seed = seed;
			s_startPacket.start.delay = s_linkDelay;
			s_startPacket.start.detail = (int) gpGameData->m_DetailLevel;
			if (!lobby.series.round) { // StartRace clears them too
				memset(lobby.me.cards, 0, sizeof(lobby.me.cards));
				memset(lobby.peer.cards, 0, sizeof(lobby.peer.cards));
			}
			memcpy(s_startPacket.start.cards[0], lobby.me.cards, sizeof(lobby.me.cards));
			memcpy(s_startPacket.start.cards[1], lobby.peer.cards, sizeof(lobby.peer.cards));
			s_startPacket.start.loadout[0] = LoadoutHash(lobby.me.loadout);
			s_startPacket.start.loadout[1] = LoadoutHash(lobby.peer.loadout);
			memcpy(s_startPacket.start.series, &lobby.series, sizeof(lobby.series));
			SendState(); // the car and cards the start refers to may not have gone out yet
			for (int i = 0; i < 3; i++) {
				s_link->Send(s_peer, &s_startPacket, (int) (8 + sizeof(s_startPacket.start)));
			}
			s_started = 1;
			StartRace(seed, s_linkDelay, s_startPacket.start.detail);
		}
	}

	void Leaving()
	{
		Log("left the lobby");
		for (int i = 0; s_peer >= 0 && i < 3; i++) {
			SendSimple(eBye);
		}
		s_link->Pump();
		s_link->Close();
		s_peer = -1;
		s_phase = eOff;
		s_left = 1;
		g_netZeroHeap = 0;
		gTheGameManager.pMenuManager->StartNewRootMenu(tMenuMainMenu);
	}

	int InLobbyRace() { return s_inRace; }
	void MenuText(cMenuManager* p_menu) { ::Lobby::MenuText(p_menu); }
	void MenuLayout(cMenuManager* p_menu) { ::Lobby::MenuLayout(p_menu); }
	int MenuSelect(cMenuManager* p_menu, int p_item)
	{
		return s_phase == eLobby ? ::Lobby::MenuSelect(p_menu, p_item) : 0;
	}
	void MenuRemove(cMenuManager* p_menu) { ::Lobby::Remove(p_menu); }

	int RunTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt)
	{
		if (s_phase != eSync && s_phase != eRace && s_phase != eFree) {
			return 0;
		}
		cRaceManager* race = RaceManager();
		if (!race || race->m_State == tRaceManagerStateStart) {
			if (s_phase == eRace) {
				Alone("THE RACE ENDED", 1);
			}
			Detach(p_timer);
			return 0;
		}
		p_dt = 0.0f;
		if (s_phase == eSync) {
			return 1;
		}

		double now = Ms();
		if (s_phase == eRace && s_rollback < s_next) {
			Rollback(p_list, p_timer, p_tickTime);
		}
		s_rollback = (unsigned int) -1;

		const double perTick = 1000.0 / cAtomPhysics::PhysicsFPS / s_speed;
		unsigned int target = s_first + (unsigned int) ((now - s_clockStart) / perTick) + 1;
		int ran = 0;
		while (s_next < target && ran < 4) {
			if (s_phase == eRace && s_finish) {
				if (s_remote < s_finish) {
					break; // the end of the race is a guess until the controls up to it are here
				}
				s_phase = eFree;
				s_over = s_next - 1;
				WriteStates(s_over);
				RecordResult();
				Log("finish: tick %u hash %08x %08x %08x %08x", s_finish, s_hash[s_finish % c_ring][0],
					s_hash[s_finish % c_ring][1], s_hash[s_finish % c_ring][2], s_hash[s_finish % c_ring][3]);
				Stats("race over");
			}
			if (s_phase == eRace && s_next > s_remote + c_window) {
				s_stalls++;
				s_clockStart = now - (s_next - s_first) * perTick; // no debt to run off
				break;
			}
			while (s_local < s_next + s_delay) {
				s_local++;
				s_localInput[s_local % c_ring] = Sample(s_local);
			}
			if (s_phase == eRace && s_next > s_remote) {
				Save(s_next);
			}
			if (s_phase == eRace) {
				Step(p_list, p_timer, p_tickTime, s_next);
			}
			else {
				SetInputs(s_next, s_localInput[s_next % c_ring], 0);
				RunTick(p_list, p_timer, p_tickTime);
			}
			s_next++;
			ran++;
			if (s_next % 300 == 0) {
				Stats("race");
			}
			if (s_vanish && s_next - s_first >= s_vanish) {
				Log("vanishing at tick %u", s_next);
				NetSystem::Vanish();
			}
			const ::Lobby::sSeries& series = ::Lobby::State().series;
			if (s_end && (s_next - s_first >= s_end || (s_over && s_next > s_over + (s_isHost ? 240 : 90) &&
							 (s_racesWanted ? s_racesDone >= s_racesWanted : series.round >= series.count)))) {
				Leave();
			}
		}
		if (s_phase == eRace) {
			CompareHashes();
		}

		// Keep the two clocks together: the one that is ahead waits a little.
		if (s_phase == eRace && ran && s_remoteTick) {
			double theirs = s_remoteTick + (s_rtt / 2 + (now - s_remoteTickAt)) / perTick;
			if (s_next - theirs > 1.0) {
				s_clockStart += 2.0 * ran;
			}
		}
		if (!s_peerGone && (ran || (unsigned int) now - s_lastSent > 30)) {
			SendInput();
		}
		s_link->Pump();

		double elapsed = (Ms() - s_clockStart) / perTick;
		float dt = (float) ((s_next - s_first) - elapsed);
		p_dt = dt < 0.0f ? 0.0f : dt > 1.0f ? 1.0f : dt;
		return 1;
	}

	void BeforeTick(cGameLoopTimeController*)
	{
		cRaceManager* race = s_phase == eLoading ? RaceManager() : 0;
		if (race && race->m_State == tRaceManagerStateStart) {
			SetSeeds();
		}
	}

	int AfterTick(cGameLoopTimeController* p_timer)
	{
		cRaceManager* race = s_phase == eLoading ? RaceManager() : 0;
		if (race && race->m_State == tRaceManagerStateCountdown) {
			EnterSync(p_timer);
			return 1;
		}
		return 0;
	}

	int Resimulating() { return s_resim; }

	int Hold(void* p_unknown)
	{
		if (s_phase != eRace) {
			return 0;
		}
		return HoldPointer(p_unknown);
	}

	// No pause while two machines run one race; once this one runs it alone, the pause menu is the way out.
	int Active() { return s_phase > eOff && s_phase != eFree; }
} s_netplay;

struct cRegister {
	cRegister() { gpNetplay = &s_netplay; }
} s_register;
} // namespace
