// PLUS: peer-to-peer rollback netplay for up to eight players (NETWORKING.md "Plus: rollback netplay", ROLLBACK.md).
//
// Every machine runs the whole race with "/netsim" and sends the others its own player's controls only. A tick for which
// somebody's controls have not arrived is run with the last ones that did; when the real ones differ, the game's memory is put
// back to before that tick and the ticks are run again. Memory here is the game's heap and the .data/.bss of the game's units
// (netplay_ranges.txt beside the exe, written by tools/port.py from the linker's map). This unit's own statics are in neither,
// so they survive a rollback. Who is in the room, and the lobby's messages: port/netplay_room.cpp.
//
//   /host [port]          open a room (default port 47624); this player leads it
//   /join host[:port]     join it
//   /netroom host | CODE  the same by room code, through the room service (port/netplay_rtc.cpp); the menu's ONLINE does this
//   /netbind address      listen on this address only (127.0.0.1: this computer only)
//   /netdelay n           ticks (1/30 s) between a key and its effect in the races this player starts; default: by the connections
//   /netmap w t           the first choice when leading: world 0-4 and track 1-4, default 0 1
//   /netlaps n            laps, default the track's
//   /netfinish n          seconds the others have once the first has finished, default 30; 0: no limit
//   /netcar n             own car at the start (index of the game's prebuilt cars); default: any
//   /netmode n            0 a race, 1 a league, 2 the tour
//   /netauto              ready without a key press, and back to the lobby by itself after a race
//   /netplayers n         with /netauto: start when so many are there, default 2
//   /netraces n           testing: leave a little after the nth race (with /netend), not at the series' end
//   /netlag ms /netjitter ms /netloss percent     a simulated link, on what this side sends
//   /netlog file          default netplay-host.log / netplay-join.log in LR2_USER_DIR or the temp directory
//   testing: /netstates file (every tick's hashes), /netbot file (drive along the waypoints of a tools/steer file), /netend ticks (leave after so many ticks,
//   or a little after the race), /netvanish ticks (exit without a word), /netbye ticks (leave properly in mid race), /netunlike n (settings unlike the other side's,
//   the sum of 1 detail, 2 split screen layout, 4 laps, 8 catch-up, 16 volumes), /netspeed n (n times as fast, all sides),
//   /netseed n (host), /netcut ticks (all sides: racer 1's race is over at that tick; without /netfinish everybody's), /netdata n (pretend to have other game data),
//   /netdesync ticks (this side's state is changed at that tick)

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
#include "Game Code/Effects/Effects Manager.h"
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
#include "netplay_room.h"
#include "netplay_screen.h"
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
extern int g_netZeroHeap, g_netSim; // Memory.cpp
extern int g_gfxShot;     // DeviceSDL.cpp
void ResetShafts();       // Material Animators.cpp

namespace
{
using Room::Log;
using Room::cIn;
using Room::cOut;

enum {
	c_protocol = 5,
	c_port = 47624,
	c_players = Room::c_players,
	c_window = 8,       // ticks run ahead of the last controls that are here
	c_apart = 4,        // ticks between two snapshots: one costs as much as many ticks
	c_slots = 5,        // one to go back to for the first unsure tick, and the later ones: c_window / c_apart + 2, rounded up
	c_ring = 512,       // ticks of controls and hashes kept
	c_run = 64,         // controls of one player in one datagram
	c_voices = 0x200,
	c_held = 16384,
	c_ranges = 4096,
	c_hashes = 4,
	c_silence = 5000,   // ms without a datagram: gone
	c_stuck = 10000,    // ms without anybody getting on: whose controls are missing is gone
	c_loading = 60000,  // the same while loading
	c_finishSeconds = 30, // for the others once the first has finished
	c_minDelay = 2, c_maxDelay = 5
};
const unsigned int c_never = 0xffffffffu;

// Who starts where: the first race at random, then as the last one ended, the winner in front. The leader decides; only the
// order travels.
enum eGrid { eGridWinnerFirst, eGridRandom, eGridBySlot };
const eGrid c_grid = eGridWinnerFirst;

enum ePhase {
	eUnread,
	eOff,
	eLobby,   // the room, and waiting for the main menu
	eLoading, // the race loads
	eSync,    // loaded, waiting for the others
	eRace,    // lockstep with prediction and rollback
	eFree     // the race goes on alone (finished, or out of the room): no rollback
};

// The leader's start of a race.
struct sStart {
	unsigned int race;    // a number of its own: datagrams of another race do not count
	unsigned int seed;
	int delay, detail, finish;
	int count;
	int slot[c_players];  // of each racer
	int grid[c_players];  // its place, from 1
	unsigned int loadout[c_players]; // hashes, as the leader has them
	int cards[c_players][tTourCardCount];
	Lobby::sSeries series;
};

// A racer in the lockstep. The own one is among them: its controls are "have" as soon as they are decided.
struct sDriver {
	int slot;
	int gone;            // out of the room: no controls are taken from it any more
	int ended;           // his car is out of the race from tick `end` + 1: agreed, never changed
	unsigned int end;    // c_never: not known
	unsigned int have;   // its controls are here up to this tick
	unsigned int acked;  // it has ours up to this tick
	unsigned int input[c_ring], used[c_ring];
	// what its last datagram says
	int heard;           // one of this race has come: it has loaded
	unsigned int at;     // ms
	unsigned int sendMs, sendAt;
	int leader;
	unsigned int frozen; // racers whose controls it takes no longer
	unsigned int ends;   // racers whose end it has agreed to
	unsigned int endAt[c_players];
	unsigned int has[c_players];
	unsigned int tick, tickAt;
	double ahead;        // of it, in ticks, smoothed
	unsigned int hash[c_ring][c_hashes], hashTick[c_ring];
	int differs;         // our states are not the same
	unsigned int differsAt;
	unsigned int told;   // racers it differs from
};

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
int s_delay = 2, s_world, s_track = 1, s_laps, s_car = -1, s_detail;
int s_wantDelay = -1, s_netLaps, s_finishSeconds = c_finishSeconds, s_players = 2;
unsigned int s_cut, s_desync;
unsigned int s_seed, s_version, s_end, s_vanish, s_bye;
int s_ownDetail = -1, s_ownCatchUp, s_ownTrackLaps;
int s_speed = 1;
int s_configured, s_ready; // the switches are read; online play is possible
int s_lag, s_jitter, s_loss;
Room::sSetup s_setup;

// --- between the races
unsigned int s_releaseEnter, s_continueAt, s_menuSince;
int s_defaulted, s_inRace, s_racesWanted, s_racesDone, s_left;
sStart s_start;            // the leader's, and what the others have accepted
unsigned int s_startAt, s_startSent, s_accepted; // when; slots that have accepted
int s_order[c_players], s_numOrder; // the last result: slots
unsigned int s_sentAtStart, s_bytesAtStart;

// --- the race
sDriver s_drivers[c_players];
int s_count, s_me;
unsigned int s_first;    // the first tick in lockstep
unsigned int s_next;     // the next tick to run
unsigned int s_confirmed; // everybody's controls are here up to this tick
unsigned int s_rollback; // earliest tick run with wrong controls, or c_never
unsigned int s_finish;   // the tick the race ended in, or 0
unsigned int s_over;     // tick the lockstep ended at
unsigned int s_progress; // ms: when s_confirmed last grew
unsigned int s_loadedAt, s_lastSent;
double s_clockStart;     // ms of tick s_first
unsigned int s_hash[c_ring][c_hashes];
unsigned int s_written; // /netstates: ticks written
FILE* s_states;
int s_resim, s_waiting;
unsigned int s_rollbacks, s_rollbackTicks, s_deepest, s_stalls, s_compared, s_snapshotBytes;
double s_saveMs, s_restoreMs, s_stepMs, s_rollbackMs, s_worstRollback;
unsigned int s_saves, s_restores, s_steps, s_raceMs;

sSlot s_slots[c_slots];
sRange s_ranges[c_ranges];
int s_numRanges;
sVoice s_voices[c_voices];
void* s_held[c_held];
int s_numHeld;

// The local player's keys: a controller of our own, read through the game's mappings and devices.
double s_recordMemory[(sizeof(cController) + 7) / 8];
cController* s_record;
cControlData s_previous;

double Ms()
{
	return NetSystem::Ms();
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

// A number for the game's files: two players with other files compute another race. The files as they are, all of them.
void HashData(unsigned int* p_out)
{
	const unsigned long long prime = 0x9e3779b97f4a7c15ull;
	unsigned long long lanes[4] = {1, 2, 3, 4};
	unsigned long long total = 0;
	double start = Ms();
	const unsigned int size = 1 << 20;
	unsigned long long* block = (unsigned long long*) malloc(size);
	static const char* const c_files[] = {"FILELIST.INF", "COMPRESS.INF", "GAMEDATA.GTC", "GAMEDATA.DAT"};
	for (int f = 0; f < 4; f++) {
		Platform::sFile* file = Platform::FileOpen(c_files[f], Platform::eOpen_Read);
		int read;
		while (file && (read = Platform::FileRead(file, block, size)) > 0) {
			memset((char*) block + read, 0, (32 - read % 32) % 32);
			for (int i = 0; i < (read + 31) / 32 * 4; i += 4) {
				for (int k = 0; k < 4; k++) {
					lanes[k] = (lanes[k] ^ block[i + k]) * prime;
					lanes[k] ^= lanes[k] >> 29;
				}
			}
			total += read;
		}
		Platform::FileClose(file);
		total = total * 31 + f;
	}
	free(block);
	unsigned long long h = total;
	for (int k = 0; k < 4; k++) {
		h = (h ^ lanes[k]) * prime;
		h ^= h >> 32;
	}
	h += Switch("/netdata", 0);
	p_out[0] = (unsigned int) h;
	p_out[1] = (unsigned int) (h >> 32);
	Log("game data %08x%08x (%.0f ms)", p_out[0], p_out[1], Ms() - start);
}

void AtExit()
{
	if (s_phase > eOff) {
		Room::Close(1);
	}
}

extern const Room::sEvents c_events;

// Netplay is on, in a room or on the way into one.
void SwitchOn(int p_on)
{
	s_phase = p_on ? eLobby : eOff;
	g_netZeroHeap = g_netSim = p_on;
	if (p_on) {
		static int s_registered;
		if (!s_registered++) {
			atexit(AtExit);
		}
	}
}

int Enter()
{
	if (!Room::Open(s_setup, c_events)) {
		Log("cannot %s %s", s_setup.host ? "listen on" : "reach", s_setup.where);
		return 0;
	}
	Log("%s %s, version %08x", s_setup.host ? "hosting on" : "joining", s_setup.where, s_version);
	Room::Link()->Simulate(s_lag, s_jitter, s_loss);
	if (s_lag || s_jitter || s_loss) {
		Log("simulated link: lag %d ms, jitter %d ms, loss %d%%", s_lag, s_jitter, s_loss);
	}
	return 1;
}

// By room code: opens a room or goes to one. The code as the player entered it.
int EnterByCode(const char* p_code)
{
	static char s_code[Lobby::c_code + 1];
	int i;
	for (i = 0; i < Lobby::c_code && p_code[i]; i++) {
		s_code[i] = (char) (p_code[i] >= 'a' && p_code[i] <= 'z' ? p_code[i] - 'a' + 'A' : p_code[i]);
	}
	s_code[i] = 0;
	s_setup.byCode = 1;
	s_setup.host = !s_code[0];
	s_setup.where = s_code;
	s_setup.bind = 0;
	if (Enter()) {
		Lobby::State().door = 0;
		return 1;
	}
	return 0;
}

// The switches and what every room needs, once: at the start with a switch that asks for netplay, else from the menu.
void Prepare(int p_host)
{
	if (s_configured++) {
		return;
	}

	char path[1024];
	if (!GetCommandLineSwitchString("/netlog", path, sizeof(path))) {
		const char* dir = getenv("LR2_USER_DIR");
		const char* name = p_host ? "netplay-host.log" : "netplay-join.log";
		if (dir) {
			snprintf(path, sizeof(path), "%s/%s", dir, name);
		}
		else {
			NetSystem::TempPath(path, sizeof(path), name);
		}
	}
	Room::OpenLog(path);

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
	lobby.autoReady = HasCommandLineSwitch("/netauto") != 0;
	s_lag = Switch("/netlag", 0);
	s_jitter = Switch("/netjitter", 0);
	s_loss = Switch("/netloss", 0);
	s_end = Switch("/netend", 0);
	s_vanish = Switch("/netvanish", 0);
	s_bye = Switch("/netbye", 0);
	s_cut = Switch("/netcut", 0);
	s_desync = Switch("/netdesync", 0);
	s_players = Switch("/netplayers", 2);
	s_speed = Switch("/netspeed", 1);
	if (s_speed < 1 || s_speed > 16) {
		s_speed = 1;
	}
	s_racesWanted = Switch("/netraces", 0);
	s_wantDelay = Switch("/netdelay", -1);
	if (s_wantDelay > 16) {
		s_wantDelay = -1;
	}
	s_finishSeconds = Switch("/netfinish", c_finishSeconds);
	if (s_finishSeconds < 0 || s_finishSeconds > 250) {
		s_finishSeconds = c_finishSeconds;
	}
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

	s_setup.version = s_version;
	HashData(s_setup.data);
	s_seed = HasCommandLineSwitch("/netseed") ? GetCommandLineSwitchInt("/netseed") : NetSystem::Seed();
	s_ready = 1;
}

void Configure()
{
	s_phase = eOff;
	char value[128];
	int host = HasCommandLineSwitch("/host");
	int byCode = HasCommandLineSwitch("/netroom") && GetCommandLineSwitchString("/netroom", value, sizeof(value));
	if (!host && !HasCommandLineSwitch("/join") && !byCode) {
		return;
	}
	Prepare(host || (byCode && !strcmp(value, "host")));
	if (!s_ready) {
		return;
	}
	if (byCode) {
		if (!EnterByCode(strcmp(value, "host") ? value : "")) {
			Lobby::Door();
			Lobby::State().note = "ONLINE PLAY IS NOT SET UP IN THIS VERSION";
		}
		SwitchOn(1);
		return;
	}

	static char bind[64], where[160]; // the room calls there again
	GetCommandLineSwitchString("/netbind", bind, sizeof(bind));
	s_setup.host = host;
	if (host) {
		int port = GetCommandLineSwitchString("/host", value, sizeof(value)) ? atoi(value) : 0;
		snprintf(where, sizeof(where), "%s:%d", bind, port > 0 ? port : (int) c_port);
	}
	else {
		GetCommandLineSwitchString("/join", value, sizeof(value));
		snprintf(where, sizeof(where), strchr(value, ':') ? "%s" : "%s:%d", value, (int) c_port);
	}
	s_setup.where = where;
	s_setup.bind = bind;
	if (Enter()) {
		SwitchOn(1);
	}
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
	return gTheGameManager.pControllers[Racer(p_index)->m_RacerID];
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

unsigned int LoadoutHash(const Lobby::sLoadout& p_loadout)
{
	return Fnv(2166136261u, &p_loadout, sizeof(p_loadout));
}

// Every side runs this with the same start and the same cars.
void StartRace()
{
	const sStart& start = s_start;
	cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
	Lobby::sState& lobby = Lobby::State();
	static Lobby::sLoadout loadouts[c_players];
	int i;
	lobby.series = start.series;
	const Lobby::sRace race = lobby.series.races[lobby.series.round];
	s_count = start.count;
	s_me = -1;
	for (i = 0; i < c_players; i++) {
		memset((void*) &s_drivers[i], 0, sizeof(s_drivers[i]));
		s_drivers[i].slot = -1;
		s_drivers[i].end = c_never;
	}
	for (i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		driver.slot = start.slot[i];
		driver.leader = Room::Leader();
		memcpy((void*) &loadouts[i], (const void*) &lobby.players[driver.slot].loadout, sizeof(loadouts[i]));
		memcpy(lobby.players[driver.slot].cards, start.cards[i], sizeof(start.cards[i]));
		lobby.players[driver.slot].ready = 0;
		if (driver.slot == Room::Me()) {
			s_me = i;
		}
	}
	s_seed = start.seed;
	s_delay = start.delay;
	s_detail = start.detail;
	s_world = race.world;
	s_track = race.track;
	s_laps = race.laps;

	s_inRace = 1; // the set-up asks LocalRacer and Racers
	Lobby::Close();
	Screen::Message("", 0);
	menu->m_pCheatDetector->m_CheatsActivated = 0; // they change the simulation
	s_ownDetail = gpGameData->m_DetailLevel;
	s_ownCatchUp = gpGameData->m_CatchUp;
	gpGameData->m_CatchUp = 0;
	// The race is set up from the player's settings now and again when the world loads: what all must share goes
	// into the settings (Detach puts the player's own back).
	s_ownTrackLaps = gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1];
	gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1] = s_laps;
	// The water and the scenery's small objects depend on the detail level; the renderer has its own.
	gpGameData->m_DetailLevel = s_detail;
	gpRenderer->SetOptions(s_detail, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
	gpRaceData->GameType = tGameTypeSplitScreen;
	gpRaceData->RaceType = tRaceTypeArcade;
	gpRaceData->WorldID = race.world;
	gpRaceData->TrackID = race.track;
	gpRaceData->AdventureMode = 0;
	if (lobby.series.mode == Lobby::eModeTour) {
		Tour::NetStart(start.cards);
		for (i = 0; i < s_count; i++) {
			const int* c = start.cards[i];
			Log("cards of racer %d: %d %d %d %d %d %d %d", i + 1, c[0], c[1], c[2], c[3], c[4], c[5], c[6]);
		}
	}
	else {
		Tour::NetEnd();
	}
	gTheGameManager.pMenuManager->SetActivePlayers(3);
	gTheGameManager.pDemoManager->Sleep();
	menu->StartTheRace(1);
	gTheGameManager.pMenuManager->FinishMenu(1);

	for (i = 0; i < s_count; i++) {
		sInitRacerData& racer = gpRaceData->RacerData[i];
		racer.ControlType = tRacerControlHuman;
		racer.RacerType = tRacerTypeNormal;
		racer.Bricks = loadouts[i].bricks;
		racer.Character = loadouts[i].character;
		racer.bMale = loadouts[i].male;
		int chassis = racer.Bricks.VersionNumber < 3 ? 0 : racer.Bricks.ChassisIndex;
		racer.pWheelData = &WheelData[chassis];
		Log("racer %d: player %d%s, %s, grid %d, %d bricks, chassis %d, head %d face %d torso %d legs %d", i + 1,
			s_drivers[i].slot + 1, i == s_me ? " (me)" : "", Lobby::Name(loadouts[i].name), start.grid[i],
			racer.Bricks.ActiveBricks, chassis, racer.Character.HeadID, racer.Character.FaceID, racer.Character.TorsoID,
			racer.Character.LegsID);
	}
	SetSeeds();
	s_phase = eLoading;
	Log("race %d of %d: world %d track %d laps %d delay %d seed %08x, %d players", lobby.series.round + 1,
		lobby.series.count, race.world, race.track, race.laps, s_delay, s_seed, s_count);
}

// The points and the order of a race, at its last tick in lockstep: the same on all sides.
void RecordResult()
{
	Lobby::sSeries& series = Lobby::State().series;
	if (series.round >= series.count) {
		return;
	}
	s_numOrder = 0;
	for (int place = 1; place <= s_count; place++) {
		for (int i = 0; i < s_count; i++) {
			if (Racer(i)->m_pRaceProgress->GetRacePosition() != place) {
				continue;
			}
			int slot = s_drivers[i].slot;
			if (!s_drivers[i].ended) {
				series.points[slot] += s_count - place;
				s_order[s_numOrder++] = slot;
			}
			Log("result: racer %d (player %d) place %d%s, points %d", i + 1, slot + 1, place, s_drivers[i].ended ? " (left)" : "", series.points[slot]);
		}
	}
	if (series.mode == Lobby::eModeTour) {
		Lobby::CatchUp(series, s_order, s_numOrder);
		for (int k = 0; k < s_numOrder; k++) {
			Log("cards due: player %d %d", s_order[k] + 1, Lobby::Due(series, s_order[k]) + 1);
		}
	}
	series.round++;
	s_racesDone++;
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
	if (!start && gTheGameManager.pMenuManager && (gTheGameManager.pMenuManager->CurrMenuType == tMenuPlusLobby ||
			(s_phase == eOff && gTheGameManager.pMenuManager->CurrMenuType == tMenuMainMenu))) {
		start = p_now;
	}
	if (!start || next >= count || (down && strcmp(steps[next].what, "SHOT")) || shot[0] || p_now - start < steps[next].at) {
		return;
	}
	const sStep& step = steps[next++];
	static const struct {
		const char* name;
		int key;
	} keys[] = {{"UP", 0xc8}, {"DOWN", 0xd0}, {"LEFT", 0xcb}, {"RIGHT", 0xcd}, {"ENTER", 0x1c}, {"ESC", 0x01},
		{"SPACE", 0x39}, {"F1", 0x3b}, {"F2", 0x3c}, {"F4", 0x3e}, {"T", 0x14}};
	if (!strcmp(step.what, "QUIT")) {
		Log("quit");
		cSecondaryManager::RequestExitGame();
		return;
	}
	if (!strcmp(step.what, "TYPE")) {
		for (int i = 0; step.name[i]; i++) {
			Lobby::Typed((unsigned char) step.name[i]);
		}
		return;
	}
	if (!strcmp(step.what, "SHOT")) {
		snprintf(shot, sizeof(shot), "%s", step.name);
		g_gfxShot = -1;
		return;
	}
	for (int i = 0; i < (int) (sizeof(keys) / sizeof(keys[0])); i++) {
		if (!strcmp(step.what, keys[i].name)) {
			down = keys[i].key;
			release = p_now + (keys[i].key == 0x14 ? 1000 : 120);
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
	cLegoRacer* racer = Racer(s_me);
	cMobilePhysics* body = racer ? racer->GetCurrentMobile() : 0;
	p_data.SetButton(0, 1.0f);
	// fire now and then, so that pickups are used
	if ((p_tick + s_me * 37) % 75 < 3) {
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
	const float* target = s_way[(best + 4 + s_me % 3) % s_numWay];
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
	// Over one that is void, else the oldest: the last c_slots - 1 reach further back than any rollback.
	int free = 0;
	for (int i = 1; i < c_slots; i++) {
		if (s_slots[i].tick < s_slots[free].tick) {
			free = i;
		}
	}
	sSlot& slot = s_slots[free];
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

// The latest snapshot's tick, or 0.
unsigned int LastSaved()
{
	unsigned int last = 0;
	for (int i = 0; i < c_slots; i++) {
		last = s_slots[i].tick > last ? s_slots[i].tick : last;
	}
	return last;
}

// Back to the last snapshot from before that tick. -> its tick, 0: there is none. The later ones are void.
unsigned int Restore(unsigned int p_tick)
{
	int best = -1;
	for (int i = 0; i < c_slots; i++) {
		if (s_slots[i].tick > p_tick) {
			s_slots[i].tick = 0;
		}
		else if (s_slots[i].tick && (best < 0 || s_slots[i].tick > s_slots[best].tick)) {
			best = i;
		}
	}
	if (best < 0) {
		return 0;
	}
	sSlot& slot = s_slots[best];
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
	return slot.tick;
}

// --- the hash the sides compare: the generators, the racers, every physical object (place, turn, speed) but the camera and the
// HUD's arrow, which follow this machine's player

// The arrow to the next checkpoint hangs in front of the camera. Nothing in the race reads it.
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
		char text[160];
		snprintf(text, sizeof(text), "object tick %u %d %.24s %.9g %.9g %.9g\n", p_tick, i, seen.name, seen.position.x, seen.position.y, seen.position.z);
		Room::LogRaw(text);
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
		if (object->Type.m_mainType != tCamera && cPS2SoundInterface::ObjectHasPhysics(object) && !HudArrow(object)) {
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

void SetInput(int p_racer, unsigned int p_tick, unsigned int p_controls)
{
	cControlData data = Unpack(p_controls);
	cController* record = Record(p_racer);
	record->pData[p_tick & 0x3fff] = data;
	record->m_HighInputFrame = p_tick;
	record->CurrentData = data;
}

// His player has gone: the car goes too. Who has finished already keeps his place, and his car stands where it is.
void TakeOut(int p_racer)
{
	cLegoRacer* racer = Racer(p_racer);
	if (racer->HasLeftRace() || racer->m_pRaceProgress->Lap > racer->m_pRaceProgress->NumLaps) {
		return;
	}
	gTheGameManager.SetHumanInputRecorded(racer, 0);
	racer->LeaveRace();
}

// p_tick is netplay's own count: the game's (m_Ticks) starts over during the race's first tick.
void Step(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt, unsigned int p_tick)
{
	double start = Ms();
	for (int i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		// The controls of this tick, or the last known ones; nothing once he is out.
		unsigned int controls = driver.ended && p_tick > driver.end ? 0
			: driver.input[(p_tick <= driver.have ? p_tick : driver.have) % c_ring];
		driver.used[p_tick % c_ring] = controls;
		SetInput(i, p_tick, controls);
		if (driver.ended && p_tick == driver.end + 1) {
			TakeOut(i);
		}
		if (s_cut && p_tick == s_first + s_cut && (!i || !s_start.finish)) {
			Racer(i)->m_pRaceProgress->Lap = Racer(i)->m_pRaceProgress->NumLaps + 1;
		}
	}
	if (s_desync && p_tick == s_first + s_desync) {
		Racer(s_me)->GetCurrentMobile()->Vel.y += 0.25f;
	}
	RunTick(p_list, p_timer, p_dt);
	Hash(s_hash[p_tick % c_ring], p_tick);
	cRaceManager* race = RaceManager();
	if (!s_finish && race && race->m_State >= tRaceManagerStateFinishing && race->m_State < tRaceManagerStateEnded) {
		s_finish = p_tick;
	}
	s_stepMs += Ms() - start;
	s_steps++;
}

void Rollback(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	double start = Ms();
	unsigned int wrong = s_rollback;
	s_rollback = c_never;
	SaveVoices();
	unsigned int from = Restore(wrong);
	if (!from) {
		Log("ERROR no snapshot for tick %u (next %u, confirmed %u)", wrong, s_next, s_confirmed);
		return;
	}
	if (s_finish >= from) {
		s_finish = 0;
	}
	s_resim = 1;
	for (unsigned int tick = from; tick < s_next; tick++) {
		// Only at the first tick that is still a guess: later ones are likely to be void soon.
		if (tick == s_confirmed + 1 && tick >= from + c_apart) {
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
	double took = Ms() - start;
	s_rollbackMs += took;
	if (took > s_worstRollback) {
		s_worstRollback = took;
	}
}

// --- who drives, and until when
//
// When somebody has gone, all others must take his car out of the race in the same tick, though each of them has got his last
// controls up to another one. So: who learns of it takes no more from him (`gone`) and says so, with how far he has them. When
// everybody still here has said so, the leader names the last tick anybody has; who misses controls up to there gets them
// from who has them, and agrees (`ended`) once he is complete. What one has agreed to stays, should the leader go too: the
// next leader asks again, and an end somebody has agreed to is the answer.

int Active(int p_racer) { return !s_drivers[p_racer].gone; }

int RacerOf(int p_slot)
{
	for (int i = 0; i < s_count; i++) {
		if (s_drivers[i].slot == p_slot && Active(i)) {
			return i;
		}
	}
	return -1;
}

int NumActive()
{
	int count = 0;
	for (int i = 0; i < s_count; i++) {
		count += Active(i);
	}
	return count;
}

void Confirm()
{
	unsigned int confirmed = c_never;
	for (int i = 0; i < s_count; i++) {
		const sDriver& driver = s_drivers[i];
		if (!driver.ended && driver.have < confirmed) {
			confirmed = driver.have;
		}
	}
	if (confirmed != c_never && confirmed > s_confirmed) {
		s_confirmed = confirmed;
		s_progress = (unsigned int) Ms();
	}
}

void AgreeEnd(int p_racer, unsigned int p_end)
{
	sDriver& driver = s_drivers[p_racer];
	if (driver.ended || !driver.gone || driver.have < p_end) {
		return;
	}
	driver.ended = 1;
	driver.end = p_end;
	if (s_next > p_end + 1 && p_end + 1 < s_rollback) {
		s_rollback = p_end + 1; // these ticks have run with him driving
	}
	Log("racer %d is out of the race from tick %u", p_racer + 1, p_end + 1);
	Confirm();
}

// The leader: the ends that can be named by now.
void NameEnds()
{
	int me = Room::Me();
	for (int i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		if (!driver.gone || driver.ended) {
			continue;
		}
		unsigned int end = driver.have;
		int all = 1, agreed = 0;
		for (int k = 0; k < s_count; k++) {
			const sDriver& other = s_drivers[k];
			if (k == s_me || other.gone) {
				continue;
			}
			if (other.leader != me || !(other.frozen >> i & 1)) {
				all = 0;
			}
			else if (other.ends >> i & 1) {
				end = other.endAt[i];
				agreed = 1;
			}
			else if (!agreed && other.has[i] > end) {
				end = other.has[i];
			}
		}
		if (all) {
			driver.end = end;
			AgreeEnd(i, end);
		}
	}
}

void Freeze(int p_racer)
{
	sDriver& driver = s_drivers[p_racer];
	if (driver.gone || p_racer == s_me) {
		return;
	}
	driver.gone = 1;
	Log("racer %d is gone (tick %u, controls up to %u)", p_racer + 1, s_next, driver.have);
	char text[64];
	snprintf(text, sizeof(text), "%s HAS LEFT", Lobby::PlayerName(driver.slot));
	Screen::Message(text, 5000);
}

// This player is out of the room, or out of step: his race goes on alone.
void Alone(const char* p_why)
{
	if (s_phase != eRace && s_phase != eSync && s_phase != eLoading) {
		return;
	}
	Log("alone: %s (tick %u)", p_why, s_next);
	Screen::Message(p_why, 6000);
	for (int i = 0; i < s_count; i++) {
		s_drivers[i].gone |= i != s_me;
	}
	if (s_phase == eLoading) {
		return; // once loaded (EnterSync)
	}
	if (s_phase == eSync) {
		s_clockStart = Ms();
	}
	s_phase = eFree;
	s_over = s_next > 1 ? s_next - 1 : 1;
	cRaceManager* race = RaceManager();
	for (int k = 0; k < s_count && race && race->m_State != tRaceManagerStateStart; k++) {
		if (k != s_me) {
			TakeOut(k);
		}
	}
}

// --- the race's datagram: a few fixed fields, then runs of controls: the own ones, and those of others that the receiver
// lacks and may not get from them (they have gone; or the leader sees that two do not reach each other well)

unsigned int Fold(unsigned int p_hash) { return (p_hash ^ p_hash >> 16) & 0xffff; }

void PutRun(cOut& p_out, int p_racer, unsigned int p_first, unsigned int p_last)
{
	int count = p_last >= p_first ? (int) (p_last - p_first + 1) : 0;
	count = count > c_run ? (int) c_run : count;
	p_out.Byte(p_racer);
	p_out.Byte(count);
	p_out.Long(p_first);
	for (int i = 0; i < count; i++) {
		p_out.Long(s_drivers[p_racer].input[(p_first + i) % c_ring]);
	}
}

void SendInput()
{
	unsigned int now = (unsigned int) Ms();
	s_lastSent = now;
	const sDriver& me = s_drivers[s_me];
	// After the finish this side runs on alone; the others still need the controls up to there, not the later ones.
	unsigned int last = s_over && me.have > s_over ? s_over : me.have;
	unsigned int hashTick = s_next - 1 < s_confirmed ? s_next - 1 : s_confirmed;
	if (s_over && hashTick > s_over) {
		hashTick = s_over;
	}
	unsigned int gone = 0, ends = 0, differs = 0;
	int i;
	for (i = 0; i < s_count; i++) {
		const sDriver& driver = s_drivers[i];
		gone |= (unsigned int) driver.gone << i;
		differs |= (unsigned int) driver.differs << i;
		// What was agreed; from the leader also what he asks for.
		ends |= (unsigned int) (driver.gone && driver.end != c_never && (driver.ended || Room::Leads())) << i;
	}
	for (int to = 0; to < s_count; to++) {
		const sDriver& driver = s_drivers[to];
		if (to == s_me || driver.gone) {
			continue;
		}
		cOut out;
		out.Long(s_start.race);
		out.Long(now);
		out.Long(driver.sendMs);
		out.Short(driver.sendAt ? now - driver.sendAt : 0);
		out.Byte(Room::Leader());
		out.Long(s_next);
		for (i = 0; i < s_count; i++) {
			// From the confirmed tick on: nobody who still drives is behind it.
			unsigned int have = s_drivers[i].have;
			out.Byte(have <= s_confirmed ? 0 : have - s_confirmed > 255 ? 255 : (int) (have - s_confirmed));
		}
		out.Long(s_confirmed);
		out.Byte(gone);
		out.Byte(ends);
		for (i = 0; i < s_count; i++) {
			if (ends >> i & 1) {
				out.Long(s_drivers[i].end);
			}
		}
		out.Byte(differs);
		out.Long(hashTick >= s_first ? hashTick : 0);
		for (i = 0; i < c_hashes; i++) {
			out.Short(Fold(s_hash[hashTick % c_ring][i]));
		}
		Room::WriteEmote(out);
		PutRun(out, s_me, driver.acked + 1, last);
		for (i = 0; i < s_count; i++) {
			const sDriver& other = s_drivers[i];
			if (i == s_me || i == to || driver.has[i] >= other.have || !driver.heard) {
				continue;
			}
			// (driver.frozen: who has not heard yet that he is gone still takes his own.)
			if (other.gone ? !other.ended || !(driver.ends >> i & 1) : Room::Leads() && other.have - driver.has[i] > 6) {
				if (out.size + 6 + 4 * c_run <= Net::c_maxSize) {
					PutRun(out, i, driver.has[i] + 1, other.have);
				}
			}
		}
		Room::Send(driver.slot, Room::eInput, out);
	}
}

void TakeRun(int p_racer, int p_from, unsigned int p_first, int p_count, const unsigned int* p_inputs)
{
	sDriver& driver = s_drivers[p_racer];
	if (p_racer == s_me || (driver.gone && (p_from == p_racer || driver.ended))) {
		return;
	}
	for (int i = 0; i < p_count; i++) {
		unsigned int tick = p_first + i;
		if (tick != driver.have + 1 || tick >= s_next + c_ring / 2 || tick > driver.end) {
			continue;
		}
		driver.input[tick % c_ring] = p_inputs[i];
		driver.have = tick;
		if (tick < s_next && p_inputs[i] != driver.used[tick % c_ring] && tick < s_rollback) {
			s_rollback = tick;
		}
	}
}

void OnInput(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long();
	if (s_phase == eLobby) {
		Lobby::State().players[p_from].away = 1;
		if (s_start.race && race == s_start.race && p_from == Room::Leader() && Lobby::State().locked && !Room::Leads()) {
			StartRace(); // the launch got lost
		}
		return;
	}
	if ((s_phase != eSync && s_phase != eRace && s_phase != eFree) || race != s_start.race) {
		return;
	}
	int from = RacerOf(p_from);
	if (from < 0) {
		return;
	}
	unsigned int now = (unsigned int) Ms();
	unsigned int sendMs = p_in.Long(), echoMs = p_in.Long(), echoHeld = p_in.Short();
	int leader = p_in.Byte();
	unsigned int tick = p_in.Long();
	unsigned int has[c_players], endAt[c_players];
	int i;
	for (i = 0; i < s_count; i++) {
		has[i] = p_in.Byte();
	}
	unsigned int confirmed = p_in.Long();
	unsigned int gone = p_in.Byte(), ends = p_in.Byte();
	for (i = 0; i < s_count; i++) {
		has[i] += confirmed;
		endAt[i] = ends >> i & 1 ? p_in.Long() : 0;
	}
	unsigned int differs = p_in.Byte(), hashTick = p_in.Long(), hash[c_hashes];
	for (i = 0; i < c_hashes; i++) {
		hash[i] = p_in.Short();
	}
	int emotes = p_in.Byte(), emote = p_in.Byte();
	struct {
		int racer, count;
		unsigned int first, inputs[c_run];
	} runs[c_players];
	int numRuns = 0;
	while (p_in.left > 0 && !p_in.bad && numRuns < c_players) {
		runs[numRuns].racer = p_in.Byte();
		runs[numRuns].count = p_in.Byte();
		runs[numRuns].first = p_in.Long();
		if (runs[numRuns].count > c_run || runs[numRuns].racer >= s_count) {
			return;
		}
		for (i = 0; i < runs[numRuns].count; i++) {
			runs[numRuns].inputs[i] = p_in.Long();
		}
		numRuns++;
	}
	// The whole of it, and nothing absurd: ticks are near ours.
	if (!p_in.Done() || leader >= c_players || confirmed + c_ring < s_next || confirmed > s_next + c_ring ||
		tick > s_next + c_ring || tick + c_ring < s_next || gone >> from & 1) {
		return;
	}
	sDriver& driver = s_drivers[from];
	driver.at = now;
	driver.heard = 1;
	for (i = 0; i < numRuns; i++) {
		TakeRun(runs[i].racer, from, runs[i].first, runs[i].count, runs[i].inputs);
	}
	Confirm();
	if (hashTick && hashTick < s_next + c_ring / 2) {
		driver.hashTick[hashTick % c_ring] = hashTick;
		memcpy(driver.hash[hashTick % c_ring], hash, sizeof(hash));
	}
	Room::ReadEmote(p_from, emotes, emote);
	if (driver.sendAt && (int) (sendMs - driver.sendMs) < 0) {
		return; // overtaken: what it says about its sender is old
	}
	driver.sendMs = sendMs;
	driver.sendAt = now;
	int rtt = (int) (now - echoMs - echoHeld);
	int& mean = Room::Member(p_from).rtt;
	if (echoMs && rtt >= 0 && rtt < 5000) {
		mean = mean ? (mean * 7 + rtt) / 8 : rtt + 1;
	}
	driver.leader = leader;
	driver.frozen = gone;
	driver.ends = ends;
	driver.told = differs;
	driver.tick = tick;
	driver.tickAt = now;
	for (i = 0; i < s_count; i++) {
		driver.has[i] = has[i];
		driver.endAt[i] = endAt[i];
	}
	if (has[s_me] > driver.acked && has[s_me] <= s_drivers[s_me].have) {
		driver.acked = has[s_me];
	}
	if (p_from != Room::Leader() || leader != p_from) {
		return;
	}
	for (i = 0; i < s_count; i++) {
		if (i == s_me || !(gone >> i & 1)) {
			continue;
		}
		if (!s_drivers[i].gone) {
			Room::Gone(s_drivers[i].slot); // Freeze, by OnLeft
		}
		if (ends >> i & 1 && !s_drivers[i].ended && endAt[i] + c_ring > s_next && endAt[i] < s_next + c_ring) {
			s_drivers[i].end = endAt[i];
			AgreeEnd(i, endAt[i]);
		}
	}
}

// --- are we still in step

// /netstates file: a line per tick, its hashes, once the tick is final. tools/netplay_test.py compares the sides' files:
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
	unsigned int confirmed = s_next - 1 < s_confirmed ? s_next - 1 : s_confirmed;
	WriteStates(confirmed);
	int i, others = 0, different = 0;
	for (i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		if (i == s_me || driver.gone) {
			continue;
		}
		others++;
		for (unsigned int tick = confirmed > 64 ? confirmed - 64 : 1; tick <= confirmed; tick++) {
			if (tick < s_first || driver.hashTick[tick % c_ring] != tick) {
				continue;
			}
			driver.hashTick[tick % c_ring] = 0;
			s_compared++;
			unsigned int* a = s_hash[tick % c_ring];
			unsigned int* b = driver.hash[tick % c_ring];
			int same = 1;
			for (int k = 0; k < c_hashes; k++) {
				same &= Fold(a[k]) == b[k];
			}
			if (!same && !driver.differs) {
				driver.differs = 1;
				driver.differsAt = (unsigned int) Ms();
				Log("DESYNC with racer %d at tick %u: random %04x/%04x cosmetic %04x/%04x racers %04x/%04x objects %04x/%04x", i + 1,
					tick, Fold(a[0]), b[0], Fold(a[1]), b[1], Fold(a[2]), b[2], Fold(a[3]), b[3]);
				for (unsigned int k = 4; k-- > 0;) {
					LogObjects(tick - k);
				}
			}
		}
		different += driver.differs;
	}
	// Who is not as more than half of the others are goes; the others race on.
	if (different * 2 > others) {
		Alone("OUT OF STEP WITH THE OTHERS");
		cOut bye;
		for (i = 0; i < 3; i++) {
			Room::SendAll(Room::eBye, bye);
		}
		Room::Link()->Pump();
		Room::Leave();
	}
}

void Drop(int p_racer, const char* p_why)
{
	Log("dropping racer %d: %s", p_racer + 1, p_why);
	Room::Drop(s_drivers[p_racer].slot, Room::eOut);
}

// The ones who are silent, stand still or are out of step.
void CheckOthers(unsigned int p_now)
{
	int i;
	for (i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		if (i == s_me || driver.gone) {
			continue;
		}
		unsigned int since = driver.heard && (int) (driver.at - s_loadedAt) > 0 ? driver.at : s_loadedAt;
		int silent = (int) (p_now - since);
		if (silent > (driver.heard ? (int) c_silence : (int) c_loading)) {
			if (Room::Leads()) {
				Drop(i, "silent");
			}
			else if (driver.slot == Room::Leader()) {
				Log("the leader is silent");
				Room::Gone(driver.slot);
			}
		}
		else if (Room::Leads() && driver.differs && p_now - driver.differsAt > 4000) {
			int against = 1, others = 1; // those who say so too
			for (int k = 0; k < s_count; k++) {
				if (k != i && k != s_me && !s_drivers[k].gone) {
					others++;
					against += s_drivers[k].told >> i & 1;
				}
			}
			if (against * 2 > others) {
				Drop(i, "out of step");
			}
		}
	}
	if (s_phase != eRace || NumActive() < 2) {
		s_progress = p_now;
		return;
	}
	int stood = (int) (p_now - s_progress);
	if (stood > c_stuck) {
		// Somebody who sends datagrams but no controls would hold the rest for ever.
		int worst = -1;
		for (i = 0; i < s_count; i++) {
			if (!s_drivers[i].gone && i != s_me && (worst < 0 || s_drivers[i].have < s_drivers[worst].have)) {
				worst = i;
			}
		}
		if (worst >= 0 && s_drivers[worst].have <= s_confirmed) {
			if (Room::Leads()) {
				Drop(worst, "stands still");
				s_progress = p_now;
			}
			else if (s_drivers[worst].slot == Room::Leader() && stood > c_stuck + 3000) {
				Log("the leader stands still");
				Room::Gone(s_drivers[worst].slot);
				s_progress = p_now;
			}
		}
	}
	else if (stood > 700) {
		for (i = 0; i < s_count; i++) {
			if (i != s_me && !s_drivers[i].gone && s_drivers[i].have <= s_confirmed) {
				char text[64];
				snprintf(text, sizeof(text), "WAITING FOR %s", Lobby::PlayerName(s_drivers[i].slot));
				Screen::Message(text, 300);
				break;
			}
		}
	}
}

// --- the start: the leader offers it, all say that they have the same, then all load

void WriteStart(cOut& p_out)
{
	const sStart& s = s_start;
	p_out.Long(s.race);
	p_out.Long(s.seed);
	p_out.Byte(s.delay);
	p_out.Byte(s.detail);
	p_out.Byte(s.finish);
	p_out.Byte(s.count);
	for (int i = 0; i < s.count; i++) {
		p_out.Byte(s.slot[i]);
		p_out.Byte(s.grid[i]);
		p_out.Long(s.loadout[i]);
		for (int k = 0; k < tTourCardCount; k++) {
			p_out.Byte(s.cards[i][k]);
		}
	}
	p_out.Bytes(&s.series, sizeof(s.series));
}

void OnStart(int p_from, cIn& p_in)
{
	Lobby::sState& lobby = Lobby::State();
	static sStart s;
	memset(&s, 0, sizeof(s));
	s.race = p_in.Long();
	s.seed = p_in.Long();
	s.delay = p_in.Byte();
	s.detail = p_in.Byte();
	s.finish = p_in.Byte();
	s.count = p_in.Byte();
	if (s.count < 2 || s.count > c_players) {
		return;
	}
	unsigned int slots = 0, places = 0;
	for (int i = 0; i < s.count; i++) {
		s.slot[i] = p_in.Byte();
		s.grid[i] = p_in.Byte();
		s.loadout[i] = p_in.Long();
		for (int k = 0; k < tTourCardCount; k++) {
			s.cards[i][k] = p_in.Byte();
		}
		if (s.slot[i] >= c_players || s.grid[i] < 1 || s.grid[i] > s.count || !Lobby::ValidCards(s.cards[i])) {
			return;
		}
		slots |= 1u << s.slot[i];
		places |= 1u << s.grid[i];
	}
	p_in.Bytes(&s.series, sizeof(s.series));
	if (!p_in.Done() || !s.race || s_phase != eLobby || p_from != Room::Leader() || !Lobby::Mine().ready || !Lobby::FrontEnd() ||
		gTheGameManager.pMenuManager->CurrMenuType != tMenuPlusLobby || !Lobby::ValidSeries(s.series) ||
		s.series.round >= s.series.count || s.delay > 16 || s.detail < 1 || s.detail > 10 ||
		places != (2u << s.count) - 2) {
		return;
	}
	// Everybody in the room, each once, with the car and the cards that he told us himself.
	unsigned int here = 0;
	for (int p = 0; p < c_players; p++) {
		here |= (unsigned int) Room::Member(p).present << p;
	}
	if (slots != here) {
		return;
	}
	for (int r = 0; r < s.count; r++) {
		const Lobby::sPlayer& player = lobby.players[s.slot[r]];
		if (!player.known || LoadoutHash(player.loadout) != s.loadout[r] ||
			(s.series.mode == Lobby::eModeTour && s.series.round > 0 && memcmp(player.cards, s.cards[r], sizeof(player.cards)))) {
			return;
		}
	}
	s_start = s;
	s_startAt = (unsigned int) Ms();
	lobby.locked = 1;
	cOut out;
	out.Long(s.race);
	Room::Send(p_from, Room::eAccept, out);
}

void OnAccept(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long();
	if (!p_in.Done() || !race || race != s_start.race || !Room::Leads()) {
		return;
	}
	s_accepted |= 1u << p_from;
	if (s_phase != eLobby) { // the launch did not reach him
		cOut out;
		out.Long(race);
		Room::Send(p_from, Room::eLaunch, out);
	}
}

void OnLaunch(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long();
	if (p_in.Done() && s_phase == eLobby && Lobby::State().locked && race == s_start.race && p_from == Room::Leader() &&
		Lobby::FrontEnd()) {
		StartRace();
	}
}

void OnLeft(int p_slot)
{
	for (int i = s_numOrder - 1; i >= 0; i--) { // somebody else may get this slot
		if (s_order[i] == p_slot) {
			s_numOrder--;
			memmove(s_order + i, s_order + i + 1, (s_numOrder - i) * sizeof(s_order[0]));
		}
	}
	if (s_phase == eLobby) {
		Lobby::State().locked = 0; // not this race
		s_start.race = 0;
	}
	else if (s_phase == eSync || s_phase == eRace || s_phase == eLoading) {
		int racer = RacerOf(p_slot);
		if (racer >= 0) {
			Freeze(racer);
		}
	}
	else if (s_phase == eFree) {
		int racer = RacerOf(p_slot);
		if (racer >= 0) {
			s_drivers[racer].gone = 1;
		}
	}
}

void OnLost()
{
	Alone("LOST THE CONNECTION");
	Lobby::State().locked = 0;
	s_start.race = 0;
}

int MayOpen() { return s_phase == eLobby && s_menuSince && !s_start.race; }
unsigned int Starting() { return s_start.race; }
int InLobby() { return s_phase == eLobby; }

const Room::sEvents c_events = {MayOpen, OnStart, OnAccept, OnLaunch, OnInput, OnLeft, OnLost, Starting, InLobby};

unsigned int Roll(unsigned int& p_random, unsigned int p_below)
{
	p_random = p_random * 1103515245u + 12345u;
	return (p_random >> 16) % p_below;
}

// Who starts where: places from 1, by racer. The rule is c_grid's; this is the one place that knows it.
void MakeGrid(sStart& p_start)
{
	unsigned int random = p_start.seed ^ 0x6e657467;
	int line[c_players]; // racers from the front
	int i;
	for (i = 0; i < p_start.count; i++) {
		line[i] = i;
	}
	if (c_grid != eGridBySlot) {
		for (i = p_start.count - 1; i > 0; i--) {
			int k = (int) Roll(random, i + 1), t = line[i];
			line[i] = line[k];
			line[k] = t;
		}
	}
	if (c_grid == eGridWinnerFirst && s_numOrder) {
		// Who was not in that race stands behind, in the order just drawn.
		int known[c_players], count = 0, k;
		for (i = 0; i < s_numOrder; i++) {
			for (k = 0; k < p_start.count; k++) {
				if (p_start.slot[k] == s_order[i]) {
					known[count++] = k;
				}
			}
		}
		int all = count;
		for (i = 0; i < p_start.count; i++) {
			int there = 0;
			for (k = 0; k < count; k++) {
				there |= known[k] == line[i];
			}
			if (!there) {
				known[all++] = line[i];
			}
		}
		memcpy(line, known, p_start.count * sizeof(int));
	}
	for (i = 0; i < p_start.count; i++) {
		p_start.grid[line[i]] = i + 1;
	}
}

// Enough for a datagram to arrive in time from the farthest: a tick is 33 ms.
int ChooseDelay()
{
	if (s_wantDelay >= 0) {
		return s_wantDelay;
	}
	int worst = 0;
	for (int i = 0; i < c_players; i++) {
		if (Room::Member(i).present && Room::Member(i).rtt > worst) {
			worst = Room::Member(i).rtt;
		}
	}
	int delay = (int) (worst / 2 * s_speed / 33.3f + 1.0f);
	return delay < c_minDelay ? (int) c_minDelay : delay > c_maxDelay ? (int) c_maxDelay : delay;
}

// The leader: everybody is ready, so this race, with these cars. -> 0: not yet
int Offer(unsigned int p_now)
{
	Lobby::sState& lobby = Lobby::State();
	int round = lobby.series.round < lobby.series.count ? lobby.series.round : 0;
	int i, count = 0;
	for (i = 0; i < c_players; i++) {
		const Lobby::sPlayer& player = lobby.players[i];
		if (!player.present) {
			continue;
		}
		count++;
		int carded = lobby.series.mode != Lobby::eModeTour || !round || Lobby::Held(player.cards) >= Lobby::Due(lobby.series, i);
		if (!player.known || !player.ready || player.round != round || !carded || player.away) {
			return 0;
		}
	}
	if (count < 2 || !Room::AllLinked()) {
		return 0;
	}
	Lobby::StartSeries(lobby.series, s_seed, s_netLaps);
	s_seed += NetSystem::Seed();
	sStart& s = s_start;
	memset(&s, 0, sizeof(s));
	NetSystem::Random(&s.race, sizeof(s.race));
	s.race |= 1;
	s.seed = HasCommandLineSwitch("/netseed") ? GetCommandLineSwitchInt("/netseed") + s_racesDone : s_seed;
	s.delay = ChooseDelay();
	s.detail = (int) gpGameData->m_DetailLevel;
	s.finish = s_finishSeconds;
	for (i = 0; i < c_players; i++) {
		if (!lobby.players[i].present) {
			continue;
		}
		s.slot[s.count] = i;
		s.loadout[s.count] = LoadoutHash(lobby.players[i].loadout);
		if (lobby.series.mode == Lobby::eModeTour && lobby.series.round) {
			memcpy(s.cards[s.count], lobby.players[i].cards, sizeof(s.cards[0]));
		}
		s.count++;
	}
	MakeGrid(s);
	s.series = lobby.series;
	s_startAt = p_now;
	s_startSent = 0;
	s_accepted = 1u << Room::Me();
	lobby.locked = 1;
	return 1;
}

// The leader: the start is out; load once all have accepted it.
void Offering(unsigned int p_now)
{
	Lobby::sState& lobby = Lobby::State();
	unsigned int all = 0;
	int still = 1;
	for (int i = 0; i < s_start.count; i++) {
		all |= 1u << s_start.slot[i];
		still &= lobby.players[s_start.slot[i]].present && lobby.players[s_start.slot[i]].ready;
	}
	if (!still || p_now - s_startAt > 5000) {
		Log("the start is off");
		s_start.race = 0;
		lobby.locked = 0;
		return;
	}
	if (s_accepted == all) {
		cOut launch;
		launch.Long(s_start.race);
		for (int k = 0; k < 3; k++) {
			Room::SendAll(Room::eLaunch, launch);
		}
		Room::Link()->Pump();
		StartRace();
		return;
	}
	if (p_now - s_startSent > 100) {
		if (!s_startSent) {
			Room::SendStates(p_now, 1); // what the start refers to may not have gone out yet
		}
		s_startSent = p_now;
		cOut out;
		WriteStart(out);
		for (int p = 0; p < c_players; p++) {
			if (!(s_accepted >> p & 1)) {
				Room::Send(p, Room::eStart, out);
			}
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
	s_confirmed = s_first + s_delay - 1;
	for (int i = 0; i < s_count; i++) {
		cController* record = Record(i);
		record->IsRemote = 1;
		record->RecordData = 1;
		// Controls of the first delay ticks are nothing on all sides.
		sDriver& driver = s_drivers[i];
		driver.have = driver.acked = s_confirmed;
		for (int k = 0; k < c_players; k++) {
			driver.has[k] = s_confirmed;
		}
	}
	s_written = s_first - 1;
	s_rollback = c_never;
	s_finish = s_over = 0;
	s_at = -1;
	s_slow = s_back = 0;
	s_rollbacks = s_rollbackTicks = s_deepest = s_stalls = s_compared = s_steps = s_restores = 0;
	s_stepMs = s_restoreMs = s_rollbackMs = s_worstRollback = 0;
	Input::SetLocalPlayer(s_me);
	MakeRecord();
	// Touch every snapshot buffer now: its first use costs tens of milliseconds, which would be a hitch in the race.
	for (int k = 0; k < c_slots; k++) {
		s_slots[k].tick = 0;
	}
	for (int k = 0; k < c_slots; k++) {
		Save(s_first + k);
	}
	for (int k = 0; k < c_slots; k++) {
		s_slots[k].tick = 0;
	}
	s_saveMs = 0;
	s_saves = 0;
	s_phase = eSync;
	s_loadedAt = s_progress = (unsigned int) Ms();
	s_lastSent = 0;
	Log("loaded: first tick %u, laps %d", s_first, gpRaceData->NumberOfLaps);
	if (NumActive() < 2 && Room::Count() < 2) {
		Alone("THE OTHERS HAVE LEFT");
	}
}

void Begin()
{
	s_phase = eRace;
	s_clockStart = Ms();
	s_progress = s_raceMs = (unsigned int) s_clockStart;
	s_sentAtStart = Room::Link()->m_sent;
	s_bytesAtStart = Room::Link()->m_sentBytes;
	Log("start");
}

void Detach(cGameLoopTimeController* p_timer)
{
	Log("left the race");
	Input::SetLocalPlayer(-1);
	Screen::Message("", 0);
	Screen::Countdown(-1);
	for (int i = 0; i < s_count; i++) {
		if (gTheGameManager.pControllers[i]) {
			gTheGameManager.pControllers[i]->IsRemote = 0;
		}
	}
	ReleaseHeld();
	if (s_ownDetail >= 0) { // the player's own settings, which a save would write
		memcpy(&gpGameData->m_DetailLevel, &s_ownDetail, sizeof(gpGameData->m_DetailLevel));
		gpGameData->m_CatchUp = s_ownCatchUp;
		gpGameData->m_NumberOfLapsPerTrack[s_world * 5 + s_track - 1] = s_ownTrackLaps;
		gpRenderer->SetOptions(s_ownDetail, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
		s_ownDetail = -1;
	}
	// Back to the lobby, with those who are left.
	Tour::NetEnd();
	s_phase = eLobby;
	s_inRace = 0;
	s_start.race = 0;
	s_over = s_continueAt = 0;
	s_menuSince = 0;
	Lobby::State().locked = 0;
	Lobby::Mine().ready = 0;
	Room::Resume();
	p_timer->ResetTimer(0);
}

void Stats(const char* p_what)
{
	unsigned int last = s_over ? s_over : s_next - 1;
	double seconds = (Ms() - s_raceMs) / 1000.0;
	int worst = 0;
	for (int i = 0; i < c_players; i++) {
		worst = Room::Member(i).rtt > worst ? Room::Member(i).rtt : worst;
	}
	Log("%s: tick %u confirmed %u, rollbacks %u (%u ticks, deepest %u), stalls %u, hashes equal %u, rtt %d ms, snapshot "
		"%u kB, save %.2f ms, restore %.2f ms, hash %08x %08x %08x %08x",
		p_what, s_next, s_confirmed, s_rollbacks, s_rollbackTicks, s_deepest, s_stalls, s_compared, worst,
		s_snapshotBytes / 1024, s_saves ? s_saveMs / s_saves : 0.0, s_restores ? s_restoreMs / s_restores : 0.0,
		s_hash[last % c_ring][0], s_hash[last % c_ring][1], s_hash[last % c_ring][2], s_hash[last % c_ring][3]);
	if (seconds > 1.0 && Room::Link()) {
		Log("%s cost: tick %.2f ms, rollback %.2f ms (worst %.1f), %.1f ticks a second, up %.1f kB/s with headers in %.0f datagrams a second",
			p_what, s_steps ? s_stepMs / s_steps : 0.0, s_rollbacks ? s_rollbackMs / s_rollbacks : 0.0, s_worstRollback,
			(s_next - s_first) / seconds,
			(Room::Link()->m_sentBytes - s_bytesAtStart + 28.0 * (Room::Link()->m_sent - s_sentAtStart)) / seconds / 1000.0,
			(Room::Link()->m_sent - s_sentAtStart) / seconds);
	}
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
			if (s_left || HasCommandLineSwitch("/netkeys")) {
				RunScript((unsigned int) Ms());
			}
			return;
		}
		Room::Receive();
		unsigned int now = (unsigned int) Ms();
		RunScript(now);
		int racing = s_phase == eRace || s_phase == eFree;
		int emote = Screen::UpdateWheel(now, racing || (s_phase == eLobby && OnPage()));
		if (emote >= 0) {
			Room::Emote(emote);
		}
		if (s_phase == eLobby) {
			Lobby(now);
		}
		else if (s_phase == eSync || s_phase == eRace) {
			CheckOthers(now);
			if (Room::Leads()) {
				NameEnds();
			}
			if (s_phase == eSync) {
				int loaded = 1;
				for (int i = 0; i < s_count; i++) {
					loaded &= i == s_me || s_drivers[i].gone || s_drivers[i].heard;
				}
				if (loaded) {
					Begin();
				}
				else if (now - s_lastSent > 100) {
					SendInput(); // says that this side has loaded
				}
			}
		}
		if (s_phase == eFree && s_inRace && ::Lobby::State().autoReady) {
			AutoContinue(now);
		}
	}

	int OnPage()
	{
		cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
		cMenuManager* pages = gTheGameManager.pMenuManager;
		return ::Lobby::FrontEnd() && menu->SecState == tSSMenu && pages->CurrMenuType == tMenuPlusLobby &&
			pages->FadeMode == tMenuFadeModeNormal;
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
			unsigned int random;
			NetSystem::Random(&random, sizeof(random));
			::Lobby::Default(::Lobby::Mine().loadout, s_car, random);
			s_defaulted = 1;
			if (!::Lobby::Valid(::Lobby::Mine().loadout)) {
				Log("ERROR the default car or driver does not pass the check");
			}
		}
		if (!s_menuSince) {
			s_menuSince = p_now;
		}
		if (menu->SecState == tSSMenu && p_now - s_menuSince > 500 && pages->CurrMenuType == tMenuMainMenu &&
			pages->FadeMode == tMenuFadeModeNormal) {
			pages->StartNewRootMenu(tMenuPlusLobby);
			Log("lobby");
		}
		if (lobby.leave) {
			lobby.leave = 0;
			Leaving();
			return;
		}
		if (lobby.door) {
			AtDoor();
			return;
		}
		Room::Frame(p_now);
		if (s_setup.byCode && Room::Failed()) {
			// Back to where the code is entered, with the reason.
			static char s_why[64];
			snprintf(s_why, sizeof(s_why), "%s", lobby.note ? lobby.note : "");
			Room::Close(1);
			::Lobby::Door();
			lobby.note = s_why;
			return;
		}
		int onPage = OnPage();
		if (onPage) {
			::Lobby::Refresh(pages);
		}
		if (Room::Me() < 0 || Room::Count() < 2) {
			lobby.locked = 0;
			s_start.race = 0;
			return;
		}
		if (lobby.locked && !Room::Leads()) {
			// Accepted. Off if the leader starts something else, or nothing.
			unsigned int since = p_now - s_startAt;
			if (since > 10000 || (since > 1000 && Room::Member(Room::Leader()).starting != s_start.race &&
					!lobby.players[Room::Leader()].away)) {
				Log("the start is off");
				lobby.locked = 0;
				s_start.race = 0;
			}
			else if (since > 300 && p_now - s_lastSent > 300) {
				s_lastSent = p_now;
				cOut out;
				out.Long(s_start.race);
				Room::Send(Room::Leader(), Room::eAccept, out);
			}
			return;
		}
		if (Room::Leads() && s_start.race) {
			Offering(p_now);
			return;
		}
		if (!onPage) {
			return;
		}
		if (lobby.autoReady && ::Lobby::Picking() && p_now - s_menuSince > 1500) {
			::Lobby::Pick(Room::Me() % 3);
			return;
		}
		// A script (/netkeys) gets to see the final standings: no new series by itself.
		int shown = lobby.series.count > 1 && lobby.series.round >= lobby.series.count &&
			HasCommandLineSwitch("/netkeys");
		int expected = Room::Count() >= s_players || s_racesDone;
		if (lobby.autoReady && !shown && expected && !::Lobby::Mine().ready && p_now - s_menuSince > 1500) {
			::Lobby::Mine().ready = 1;
			::Lobby::Mine().round = lobby.series.round < lobby.series.count ? lobby.series.round : 0;
		}
		if (Room::Leads()) {
			Offer(p_now);
		}
	}

	// The page ONLINE: open a room or enter a code.
	void AtDoor()
	{
		::Lobby::sState& lobby = ::Lobby::State();
		::Lobby::eWish wish = lobby.wish;
		lobby.wish = ::Lobby::eWishNothing;
		if (wish != ::Lobby::eWishNothing && !EnterByCode(wish == ::Lobby::eWishOpen ? "" : lobby.code)) {
			lobby.note = "ONLINE PLAY IS NOT SET UP IN THIS VERSION";
		}
		if (OnPage()) {
			::Lobby::Refresh(gTheGameManager.pMenuManager);
		}
	}

	int GoOnline()
	{
		Prepare(0);
		if (!s_ready) {
			return 0;
		}
		s_left = 0;
		s_menuSince = 0;
		int possible = Net::CanPlayByCode(); // loads the library: before AtExit is registered, or it would be gone by then
		SwitchOn(1);
		::Lobby::Door();
		::Lobby::State().note = possible ? 0 : "ONLINE PLAY IS NOT SET UP IN THIS VERSION";
		gTheGameManager.pMenuManager->StartNewRootMenu(tMenuPlusLobby);
		Log("online");
		return 1;
	}

	int WantsText() { return s_phase == eLobby && ::Lobby::Typing(); }
	void Typed(unsigned int p_char) { ::Lobby::Typed(p_char); }

	void Leaving()
	{
		Log("left the lobby");
		Room::Close(1);
		SwitchOn(0);
		::Lobby::State().door = 0;
		s_left = 1;
		gTheGameManager.pMenuManager->StartNewRootMenu(tMenuMainMenu);
	}

	int InLobbyRace() { return s_inRace; }
	int LocalRacer() { return s_inRace ? s_me : -1; }
	int Racers() { return s_inRace ? s_count : 0; }
	int GridPlace(int p_racer) { return p_racer >= 0 && p_racer < s_count ? s_start.grid[p_racer] : p_racer + 1; }
	float FinishLimit() { return s_inRace ? (float) s_start.finish : 0.0f; }
	void MenuText(cMenuManager* p_menu) { ::Lobby::MenuText(p_menu); }
	void MenuLayout(cMenuManager* p_menu) { ::Lobby::MenuLayout(p_menu); }
	int MenuSelect(cMenuManager* p_menu, int p_item)
	{
		return s_phase == eLobby ? ::Lobby::MenuSelect(p_menu, p_item) : 0;
	}
	int MenuSide(cMenuManager* p_menu, int p_item, int p_step)
	{
		return s_phase == eLobby ? ::Lobby::MenuSide(p_menu, p_item, p_step) : 0;
	}
	int MenuBack(cMenuManager* p_menu) { return s_phase == eLobby ? ::Lobby::MenuBack(p_menu) : 0; }
	void MenuRemove(cMenuManager* p_menu) { ::Lobby::Remove(p_menu); }

	void Draw()
	{
		if (s_phase <= eOff) {
			return;
		}
		int page = s_phase == eLobby && OnPage();
		if (page) {
			::Lobby::Draw();
		}
		// The first is in: how long the others have.
		int left = -1;
		cRaceManager* race = s_inRace ? RaceManager() : 0;
		if ((s_phase == eRace || s_phase == eFree) && race && race->m_State == tRaceManagerStateRacing && race->m_SinceWinner >= 0.0f &&
			s_start.finish) {
			left = (int) ((float) s_start.finish - race->m_SinceWinner + 0.999f);
		}
		Screen::Countdown(left);
		if (page || s_phase >= eSync) {
			Screen::Draw(page);
		}
	}

	int RunTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt)
	{
		if (s_phase != eSync && s_phase != eRace && s_phase != eFree) {
			return 0;
		}
		cRaceManager* race = RaceManager();
		if (!race || race->m_State == tRaceManagerStateStart) {
			if (s_phase == eRace) {
				Alone("THE RACE ENDED");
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
		s_rollback = c_never;

		sDriver& me = s_drivers[s_me];
		const double perTick = 1000.0 / cAtomPhysics::PhysicsFPS / s_speed;
		unsigned int target = s_first + (unsigned int) ((now - s_clockStart) / perTick) + 1;
		int ran = 0;
		while (s_next < target && ran < 4) {
			if (s_phase == eRace && s_finish) {
				if (s_confirmed < s_finish) {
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
			if (s_phase == eRace && s_next > s_confirmed + c_window) {
				s_stalls++;
				s_clockStart = now - (s_next - s_first) * perTick; // no debt to run off
				break;
			}
			while (me.have < s_next + s_delay) {
				me.have++;
				me.input[me.have % c_ring] = Sample(me.have);
			}
			Confirm();
			if (s_phase == eRace && s_next > s_confirmed && (!LastSaved() || s_next >= LastSaved() + c_apart)) {
				Save(s_next);
			}
			if (s_phase == eRace) {
				Step(p_list, p_timer, p_tickTime, s_next);
			}
			else {
				for (int i = 0; i < s_count; i++) {
					SetInput(i, s_next, i == s_me ? me.input[s_next % c_ring] : 0);
				}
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
			if (s_bye && s_next - s_first >= s_bye) {
				Log("leaving at tick %u", s_next);
				s_bye = 0;
				Leave();
			}
			const ::Lobby::sSeries& series = ::Lobby::State().series;
			if (s_end && (s_next - s_first >= s_end || (s_over && s_next > s_over + 90 + 10 * s_me &&
							 (s_racesWanted ? s_racesDone >= s_racesWanted : series.round >= series.count)))) {
				Leave();
			}
		}
		if (s_phase == eRace) {
			CompareHashes();
		}

		// Keep the clocks together: who is ahead of the slowest waits a little.
		if (s_phase == eRace && ran) {
			double most = 0.0;
			for (int i = 0; i < s_count; i++) {
				sDriver& driver = s_drivers[i];
				if (i == s_me || driver.gone || !driver.tickAt || now - driver.tickAt > 500) {
					continue;
				}
				double theirs = driver.tick + (Room::Member(driver.slot).rtt / 2 + (now - driver.tickAt)) / perTick;
				driver.ahead += (s_next - theirs - driver.ahead) * 0.1;
				most = driver.ahead > most ? driver.ahead : most;
			}
			if (most > 0.75) {
				s_clockStart += (most > 2.0 ? 2.0 : 1.0) * ran;
			}
		}
		if (ran || (unsigned int) now - s_lastSent > 50) {
			SendInput();
		}
		if (Room::Link()) {
			Room::Link()->Pump();
		}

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
			// These two outlive a race and may run in the menus as well, and draw random numbers when their time comes.
			*gTheGameManager.pEffectsManager->m_pFXWind = cEffectWind();
			ResetShafts();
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

	// No pause while several machines run one race; once this one runs it alone, the pause menu is the way out.
	int Active() { return s_phase > eOff && s_phase != eFree && !(s_phase == eRace && NumActive() < 2); }
} s_netplay;

struct cRegister {
	cRegister() { gpNetplay = &s_netplay; }
} s_register;
} // namespace
