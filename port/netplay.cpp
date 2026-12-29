// PLUS: peer-to-peer rollback netplay for up to eight players (NETWORKING.md "Plus: rollback netplay", "Rollback").
//
// Every machine runs the whole race with "/netsim" and sends the others its own player's controls only. A tick for which
// somebody's controls have not arrived is run with the last ones that did; when the real ones differ, the game's memory is put
// back to before that tick and the ticks are run again. Memory here is the game's heap and the .data/.bss of the game's units
// (netplay_ranges.txt beside the exe, written by tools/port.py from the linker's map). This unit's own statics are in neither,
// so they survive a rollback. Who is in the room, and the lobby's messages: port/netplay_room.cpp. Who comes in while a race
// runs watches it: he gets its start and the controls so far (port/netplay_history.cpp) and runs the race after the others.
//
//   /host [port]          open a room (default port 47624); this player leads it
//   /join host[:port]     join it
//   /netroom host | CODE  the same by room code, through the room service (port/netplay_rtc.cpp); the menu's ONLINE does this
//   /netbind address      listen on this address only (127.0.0.1: this computer only)
//   /netdelay n           ticks (1/30 s) between a key and its effect in the races this player starts; default: by the connections
//   /netmap w t           the first choice when leading: world 0-4 and track 1-4, default 0 1
//   /netlaps n            laps, default the track's
//   /netfinish n          seconds the others have once the first has finished, default 30; 0: no limit
//   /netcar n             own car at the start (index of the game's prebuilt cars; 100: the red mech, 101 Berg, 102 the blimp, 103 the shuttle, 104 the T-Rex, 105 the stegosaurus,
//                         106 the triceratops, 107 the pteranodon, 108 the sea plane); default: any
//   /netmode n            0 a race, 1 a league, 2 the tour
//   /nettour n            races of a tour, default 6
//   /netauto              ready without a key press, and back to the lobby by itself after a race
//   /netplayers n         with /netauto: start when so many are there, default 2
//   /netraces n           testing: leave a little after the nth race (with /netend), not at the series' end
//   /netlag ms /netjitter ms /netloss percent     a simulated link, on what this side sends
//   /netlog file          default netplay-host.log / netplay-join.log in LR2_USER_DIR or the temp directory
//   testing: /netstates file (every tick's hashes), /netbot file (drive along the waypoints of a tools/steer file), /netend ticks (leave after so many ticks,
//   or a little after the race), /netvanish ticks (exit without a word), /netbye ticks (leave properly in mid race), /netunlike n (settings unlike the other side's,
//   the sum of 1 detail, 2 split screen layout, 4 laps, 8 catch-up, 16 volumes), /netspeed n (n times as fast, all sides),
//   /netseed n (host), /netcut ticks (all sides: racer 1's race is over at that tick; without /netfinish everybody's), /netdata n (pretend to have other game data), /netbuild n (or another build),
//   /netdesync ticks (this side's state is changed at that tick), /netshaky (with /netbot: steers with a hand that never rests),
//   /nethitch ms (a slow computer: every frame of a race takes that much longer, so that it runs several ticks)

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
#include "Engine/Objects/Pause.h"
#include "port/name_tags.h"
#include "port/tour_shop.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Windows/Window Setup.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Sound/Commentary Player.h"
#include "Engine/Sound/Wav Stream.h"
#include "Game Code/Car Builder/Car Builder Entry.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Front End/Plus Cheats.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Overlay/hud.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#undef private
#undef protected

#include "lobby.h"
#include "netplay_history.h"
#include "netplay_room.h"
#include "netplay_screen.h"
#include "netplay_transport.h"
#include "rating.h"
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
	c_protocol = 8,
	c_port = 47624,
	c_players = Room::c_players,
	c_window = 8,       // ticks run ahead of the last controls that are here
	c_apart = 4,        // ticks between two snapshots: one costs as much as many ticks
	c_slots = 5,        // one to go back to for the first unsure tick, and the later ones: c_window / c_apart + 2, rounded up
	c_ring = 512,       // ticks of controls and hashes kept
	c_run = 64,         // controls of one player in one datagram
	c_voices = c_soundSlots,
	c_held = 16384,
	c_ranges = 4096,
	c_hashes = 4,
	c_silence = 5000,   // ms without a datagram: gone
	c_stuck = 10000,    // ms without anybody getting on: whose controls are missing is gone
	c_loading = 60000,  // the same while loading
	c_finishSeconds = 30, // for the others once the first has finished
	c_minDelay = 2, c_maxDelay = 5,
	// who watches
	c_catchUpMs = 60,   // of a frame, for ticks, until he is where the others are
	c_buffer = 4,       // ticks he stays behind the last that is here
	c_hurry = 12, c_farBehind = 90, // from so many on he runs a little faster; does not wait for the clock at all
	c_flight = 32,      // datagrams of the history on the way to him
	c_atOnce = 3        // of them in a frame: he who sends them is racing
};
const unsigned int c_never = 0xffffffffu;

// Who starts where: the first race by rating, the best at the back, then as the last one ended, the winner in front. The leader decides; only the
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
	int rating[c_players]; // as each has told everybody: all compute the changes from these
	unsigned int loadout[c_players]; // hashes, as the leader has them
	int cards[c_players][tTourCardCount];
	Lobby::sSeries series;
};

// A racer in the lockstep. The own one is among them: its controls are "have" as soon as they are decided.
struct sDriver {
	int slot;
	int gone;            // out of the room: no controls are taken from it any more
	int bye;             // ... and he said so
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
int s_ticking;           // RunTick is at work
unsigned int s_frameAt;  // ms of the last frame in a race, 0 for none
int s_hitch; // /nethitch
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

// --- who watches (below: "spectators")
struct sAsk {            // what this player has got of a race he wants to watch
	unsigned int race;
	int from;            // the slot who sends it
	int parts;           // bits: 0 the start, 1 to 8 a racer's car and driver
	unsigned int gone;   // racers who had left by then
	int ends[c_players]; // the history's tick a racer's car goes after, -1: not known
	int total, over;     // ticks he has; and that is the whole race
	int gap;             // something is missing before what came last
	int news;            // something came that he has not been told of
	unsigned int since, sentAt, heardAt; // ms
	unsigned int bytes, startBytes; // what came
};
sAsk s_ask;
struct sHere {           // what the others say of themselves during a race
	unsigned int race;   // the last one he could send
	int state;
	unsigned int at;
};
sHere s_here[c_players];
int s_serves;            // History has the race from its first tick, and this player drove in it
int s_alone;             // left by the others, or out of step
unsigned int s_avoid;    // a race this player has had enough of
int s_catchingUp, s_ticksAtStart;
const char* s_quit;      // why he stops watching, or 0
unsigned int s_keysBefore;
float s_volumes[2] = {-1.0f, -1.0f}; // the player's own, while catching up without a sound
int RacerOf(int p_slot);
int NumActive();
void Rate();
void Keep(int p_rating);

// --- the race
sDriver s_drivers[c_players];
int s_count, s_me; // s_me: which racer this player drives, -1: he watches
int s_watch;       // he does
int s_view;        // the racer whose view the screen shows then
Lobby::sLoadout s_loadouts[c_players]; // by racer: a slot may be somebody else's before the race is over
unsigned int s_first;    // the first tick in lockstep
unsigned int s_next;     // the next tick to run
unsigned int s_confirmed; // everybody's controls are here up to this tick
unsigned int s_rollback; // earliest tick run with wrong controls, or c_never
unsigned int s_finish;   // the tick the race ended in, or 0

// --- the rating (below: "the rating")
int s_rated;            // the race that runs counts, and is not settled yet
int s_ratingBefore;     // the own one at its start
unsigned int s_ownIn;   // the tick this player finished in, or 0
// One player's race is given up, by a bit of the controls that no button in a race uses: the same tick on all sides.
const int c_giveUpButton = 15;
int s_giveUp; // this player has asked to
unsigned int s_askedToGiveUp; // the tick fire was first pressed in, in the pause page, or 0
int s_paused; // the pause page is up: online the race goes on under it, and this car's keys are let go
int s_fireHeld;
int s_pauseHeld;
const int c_giveUpTicks = 180; // to press it again
int s_ownSettled;       // ... and what he gets for it is kept
int s_changes[c_players], s_placed[c_players], s_showChanges; // by racer, for the results page
int s_gained[c_players]; // by slot: the tour points of the last race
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
		if (strstr(unit, "Direct3D") || strstr(unit, "Plus Settings")) { // ... nor is plus.cfg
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
	s_numOrder = 0; // another room: nobody here was in the last race
	if (!Room::Open(s_setup, c_events)) {
		Log("cannot %s %s", s_setup.host ? "listen on" : "reach", s_setup.where);
		return 0;
	}
	Lobby::State().opening = s_setup.host;
	Lobby::State().room = 0;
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
		if (s_code[0]) {
			strcpy(Lobby::State().code, s_code); // from the command line: still there if it fails, as a typed one
		}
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
	s_hitch = Switch("/nethitch", 0);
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
			s_world = -1;
		}
	}
	if (s_world < 0 || s_world > 4 || s_track < 1 || s_track > 4) {
		Log("ERROR /netmap: a world from 0 to 4 and a track from 1 to 4; Sandy Bay 1 instead");
		s_world = 0;
		s_track = 1;
	}
	lobby.series.world = s_world;
	lobby.series.track = s_track;
	int mode = Switch("/netmode", 0);
	lobby.series.mode = mode >= 0 && mode < Lobby::eModeCount ? mode : 0;
	int races = Switch("/nettour", Tour::UsualRaces);
	lobby.series.tourRaces = races >= Tour::LeastRaces && races <= Tour::MostRaces ? races : (int) Tour::UsualRaces;

	s_setup.version = s_version + Switch("/netbuild", 0);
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

// The race has been left or starts over: there may be no racers any more. A tick can do that, so every one asks again.
int RaceGone()
{
	cRaceManager* race = RaceManager();
	return !race || race->m_State == tRaceManagerStateStart;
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
	return Fnv(2166136261u, &p_loadout, sizeof(p_loadout) - sizeof(p_loadout.name)); // a name is only shown
}

const char* RacerName(int p_racer)
{
	static char s_name[PlayerName::c_shownSize];
	const char* names[c_players];
	int numbers[c_players];
	for (int i = 0; i < s_count; i++) {
		names[i] = s_loadouts[i].name;
		numbers[i] = s_drivers[i].slot + 1;
	}
	PlayerName::Shown(s_name, names, numbers, s_count, p_racer);
	return s_name;
}

// The racer this player drives, or watches if he came to watch.
int Own() { return s_watch ? s_view : s_me; }

// Every side runs this with the same start and the same cars; who watches has set s_watch, s_loadouts and who has gone.
void StartRace()
{
	const sStart& start = s_start;
	cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
	Lobby::sState& lobby = Lobby::State();
	const Lobby::sLoadout* loadouts = s_loadouts;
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
	History::Begin(start.race, s_count);
	s_serves = !s_watch;
	s_alone = 0;
	for (i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		driver.slot = start.slot[i];
		driver.leader = Room::Leader();
		if (s_watch) {
			driver.gone = s_ask.gone >> i & 1;
			continue;
		}
		memcpy((void*) &s_loadouts[i], (const void*) &lobby.players[driver.slot].loadout, sizeof(s_loadouts[i]));
		memcpy(lobby.players[driver.slot].cards, start.cards[i], sizeof(start.cards[i]));
		lobby.players[driver.slot].ready = 0;
		if (driver.slot == Room::Me()) {
			s_me = i;
		}
	}
	if (s_watch) {
		s_view = 0;
		for (i = s_count - 1; i >= 0; i--) {
			s_view = s_drivers[i].gone ? s_view : i;
		}
		for (i = 0; i < s_count; i++) { // to be shown in the lobby until he sends it himself
			Lobby::sPlayer& player = lobby.players[s_drivers[i].slot];
			if (RacerOf(s_drivers[i].slot) == i && player.present && !player.known) {
				memcpy((void*) &player.loadout, (const void*) &s_loadouts[i], sizeof(player.loadout));
				player.known = 1;
			}
		}
		for (i = 0; i < c_players; i++) { // whose slot has become free starts from nothing, as with those who race
			if (RacerOf(i) < 0) {
				lobby.series.points[i] = lobby.series.earned[i] = 0;
			}
		}
	}
	s_seed = start.seed;
	s_delay = start.delay;
	s_detail = start.detail;
	s_world = race.world;
	s_track = race.track;
	s_laps = race.laps;

	s_rated = s_showChanges = 0;
	if (!s_watch) {
		s_view = s_me;
		s_keysBefore = ~0u;
	}
	s_inRace = 1; // the set-up asks LocalRacer and Racers
	Lobby::Close();
	Screen::Message("", 0);
	menu->m_pCheatDetector->m_CheatsActivated = PlusCheats::Online(); // the others change the simulation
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
		Tour::NetStart(start.cards, lobby.series.seed, lobby.series.round);
		for (i = 0; i < s_count; i++) {
			const int* c = start.cards[i];
			char held[3 * tTourCardCount + 1];
			for (int k = 0, at = 0; k < tTourCardCount; k++) {
				at += snprintf(held + at, sizeof(held) - at, " %d", c[k]);
			}
			Log("cards of racer %d:%s", i + 1, held);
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
		racer.Character = loadouts[i].alien ? PlusCheats::AlienCharacter() : loadouts[i].character;
		racer.bMale = loadouts[i].male;
		int chassis = racer.Bricks.VersionNumber < 3 ? 0 : racer.Bricks.ChassisIndex;
		racer.pWheelData = &WheelData[chassis];
		Log("racer %d: player %d%s, grid %d, %d bricks, chassis %d, head %d face %d torso %d legs %d", i + 1,
			s_drivers[i].slot + 1, i == s_me ? " (me)" : "", start.grid[i],
			racer.Bricks.ActiveBricks, chassis, racer.Character.HeadID, racer.Character.FaceID, racer.Character.TorsoID,
			racer.Character.LegsID);
	}
	unsigned int unused = 0, pieces = 0, largest = 0;
	for (sMemBlock* block = gpHeaders; block; block = block->m_pNext, pieces++) {
		unused += block->m_Size;
		largest = block->m_Size > largest ? block->m_Size : largest;
	}
	Log("heap: %u kB of %u kB are free in %u pieces, the largest %u kB", (unsigned int) (unused * sizeof(sMemBlock) / 1024), gHeapSize / 1024,
		pieces, (unsigned int) (largest * sizeof(sMemBlock) / 1024));
	SetSeeds();
	s_phase = eLoading;
	Log("%s race %d of %d: world %d track %d laps %d delay %d seed %08x, %d players", s_watch ? "watching" : "driving in", lobby.series.round + 1,
		lobby.series.count, race.world, race.track, race.laps, s_delay, s_seed, s_count);
}

// The points and the order of a race, at its last tick in lockstep: the same on all sides.
void RecordResult()
{
	Lobby::sSeries& series = Lobby::State().series;
	if (series.round >= series.count) {
		return;
	}
	const int tour = series.mode == Lobby::eModeTour;
	s_numOrder = 0;
	for (int place = 1; place <= s_count; place++) {
		for (int i = 0; i < s_count; i++) {
			if (Racer(i)->m_pRaceProgress->GetRacePosition() != place) {
				continue;
			}
			int slot = s_drivers[i].slot;
			if (!s_drivers[i].ended) {
				if (!tour) {
					series.points[slot] += s_count - place;
				}
				s_order[s_numOrder++] = slot;
			}
			Log("result: racer %d (player %d) place %d%s, points %d", i + 1, slot + 1, place, s_drivers[i].ended ? " (left)" : "", series.points[slot]);
		}
	}
	if (tour) {
		int before[c_players];
		memcpy(before, series.points, sizeof(before));
		Lobby::Pay(series, s_order, s_numOrder, series.round == series.count - 1);
		for (int slot = 0; slot < c_players; slot++) {
			s_gained[slot] = series.points[slot] - before[slot];
		}
		for (int k = 0; k < s_numOrder; k++) {
			Log("tour: player %d points %d, to spend %d", s_order[k] + 1, series.points[s_order[k]], series.earned[s_order[k]]);
		}
	}
	series.round++;
	s_racesDone++;
}

// /netkeys file: "seconds KEY" (UP DOWN LEFT RIGHT ENTER ESC SPACE FIRE), "seconds QUIT" or "seconds SHOT name", the seconds counted from the
// lobby's first showing, or "seconds PAD A" (B START UP DOWN LEFT RIGHT), "seconds CLICK 0.5/0.4", "seconds RCLICK 0.5/0.4" (parts of the
// window; the pointer is there 0.1 s before); the screenshot is a frame dump (LR2_GFX=sdl, LR2_FRAMEDUMP_DIR).
void RunScript(unsigned int p_now)
{
	struct sStep {
		unsigned int at;
		char what[16], name[32];
	};
	static sStep steps[256];
	static int count = -1, next;
	static unsigned int start, release;
	static int down, pad = -1, button = -1, pressed;
	static float x, y;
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
	if (pad >= 0 && p_now >= release) {
		Platform::SetPad(pad, 0);
		pad = -1;
	}
	if (button >= 0) {
		if (p_now >= release) {
			pressed = !pressed;
			Platform::SetMouse(x, y, button, pressed);
			release = p_now + 100;
			button = pressed ? button : -1;
		}
		return;
	}
	if (!start && gTheGameManager.pMenuManager && (gTheGameManager.pMenuManager->CurrMenuType == tMenuPlusLobby ||
			(s_phase == eOff && gTheGameManager.pMenuManager->CurrMenuType == tMenuMainMenu))) {
		start = p_now;
	}
	if (!start || next >= count || ((down || pad >= 0) && strcmp(steps[next].what, "SHOT")) || shot[0] || p_now - start < steps[next].at) {
		return;
	}
	const sStep& step = steps[next++];
	static const struct {
		const char* name;
		int key;
	} keys[] = {{"UP", 0xc8}, {"DOWN", 0xd0}, {"LEFT", 0xcb}, {"RIGHT", 0xcd}, {"ENTER", 0x1c}, {"ESC", 0x01},
		{"SPACE", 0x39}, {"F1", 0x3b}, {"F2", 0x3c}, {"F4", 0x3e}, {"T", 0x14}, {"C", 0x2e}, {"FIRE", 0x02}};
	if (!strcmp(step.what, "QUIT")) {
		Log("quit");
		cSecondaryManager::RequestExitGame();
		return;
	}
	if (!strcmp(step.what, "PAD")) {
		static const struct {
			const char* name;
			int button;
		} buttons[] = {{"A", 0}, {"B", 1}, {"START", 6}, {"UP", 11}, {"DOWN", 12}, {"LEFT", 13}, {"RIGHT", 14}, {"NONE", 20}};
		for (int i = 0; i < (int) (sizeof(buttons) / sizeof(buttons[0])); i++) {
			if (!strcmp(step.name, buttons[i].name)) {
				pad = buttons[i].button;
				Platform::SetPad(pad, 1);
				release = p_now + 120;
			}
		}
		return;
	}
	if (!strcmp(step.what, "CLICK") || !strcmp(step.what, "RCLICK")) {
		if (sscanf(step.name, "%f/%f", &x, &y) == 2) {
			button = step.what[0] == 'R';
			pressed = 0;
			Platform::SetMouse(x, y, button, 0);
			release = p_now + 100;
		}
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
	const int own = Own();
	cLegoRacer* racer = Racer(own);
	cMobilePhysics* body = racer ? racer->GetCurrentMobile() : 0;
	p_data.SetButton(0, 1.0f);
	// fire now and then, so that pickups are used
	if ((p_tick + own * 37) % 75 < 3) {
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
	const float* target = s_way[(best + 4 + own % 3) % s_numWay];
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
	if (HasCommandLineSwitch("/netshaky")) {
		axis += (float) ((p_tick * 7919 + own * 31) % 23) / 100.0f - 0.11f;
	}
	p_data.SetAxis(0, axis);
}

cControlData Keys()
{
	gpControlInterface->PollInputDevices(1); // reads the devices
	s_previous = s_record->CurrentData;
	s_record->pData[0] = s_previous;
	s_record->CurrentData = cControlData();
	gpControlInterface->PollInputDevice(s_record, 1);
	return s_record->CurrentData;
}

unsigned int Sample(unsigned int p_tick)
{
	cControlData data = Keys();
	const cControlData keys = data; // the pause page listens to these, whoever drives
	if (HasCommandLineSwitch("/netbot")) {
		Bot(data, p_tick);
	}
	// Pause brings up a page and takes it away again; on it, fire twice gives the race up.
	const int held = keys.m_Buttons[0] >> 1 & 1, fire = keys.m_Buttons[1] >> 3 & 1;
	const int may = s_phase == eRace && !s_watch && !s_ownIn && !s_giveUp;
	if (!may) {
		s_paused = 0;
	}
	else if (held && !s_pauseHeld) {
		s_paused = !s_paused;
		s_askedToGiveUp = 0;
		Log("pause page %s at tick %u", s_paused ? "up" : "away", p_tick);
	}
	else if (s_paused && fire && !s_fireHeld) {
		if (s_askedToGiveUp && p_tick - s_askedToGiveUp < c_giveUpTicks) {
			s_giveUp = 1;
			s_paused = 0;
		}
		s_askedToGiveUp = p_tick;
	}
	s_pauseHeld = held;
	s_fireHeld = fire;
	NameTags::HideCards(s_paused);
	if (s_paused) {
		data = cControlData();
	}
	const int after = Switch("/netgiveup", 0); // ticks into the race
	if (after && p_tick == s_first + after) {
		s_giveUp = 1;
	}
	if (s_giveUp) {
		data.SetButton(c_giveUpButton, 1.0f);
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
	s_ticking = 1;
	p_list->StoreOldPQ();
	p_list->MoveAllObjects(p_dt);
	p_list->UpdateAllObjects(p_dt);
	s_ticking = 0;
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

int GaveUp(cLegoRacer* p_racer)
{
	return !p_racer->HasLeftRace() && gTheGameManager.pRaceManager->m_pCheckPointSupervisor->HasWithdrawn(p_racer->m_pRaceProgress);
}

void GiveUpRace(cLegoRacer* p_racer)
{
	if (p_racer->HasLeftRace() || GaveUp(p_racer) || p_racer->m_pRaceProgress->Lap > p_racer->m_pRaceProgress->NumLaps) {
		return;
	}
	gTheGameManager.SetHumanInputRecorded(p_racer, 0);
	p_racer->SetRacerControl(tRacerControlComputer);
	Log("a racer gives the race up");
	gTheGameManager.pRaceManager->m_pCheckPointSupervisor->WithdrawRacer(p_racer->m_pRaceProgress);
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
		if (Unpack(controls).m_Buttons[0] >> (c_giveUpButton - 8) & 1) {
			GiveUpRace(Racer(i));
		}
		if (s_cut && p_tick == s_first + s_cut && (!i || !s_start.finish)) {
			Racer(i)->m_pRaceProgress->Lap = Racer(i)->m_pRaceProgress->NumLaps + 1;
		}
	}
	if (s_desync && !s_watch && p_tick == s_first + s_desync) {
		Racer(s_me)->GetCurrentMobile()->Vel.y += 0.25f;
	}
	RunTick(p_list, p_timer, p_dt);
	Hash(s_hash[p_tick % c_ring], p_tick);
	cRaceManager* race = RaceManager();
	if (!s_finish && race && race->m_State >= tRaceManagerStateFinishing && race->m_State < tRaceManagerStateEnded) {
		s_finish = p_tick;
	}
	if (!s_watch && !s_ownIn && race &&
		(Racer(s_me)->m_pRaceProgress->Lap > Racer(s_me)->m_pRaceProgress->NumLaps || GaveUp(Racer(s_me)))) {
		s_ownIn = p_tick;
	}
	s_stepMs += Ms() - start;
	s_steps++;
}

void HoldView(); // below, with the spectators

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
	HoldView();
	if (s_finish >= from) {
		s_finish = 0;
	}
	if (s_ownIn >= from) {
		s_ownIn = 0;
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

// --- the rating (port/rating.h)
//
// While this player drives, plus.cfg already has what he gets for leaving: the last place. So whoever quits or ends the program
// has it. The finish puts the real number there, always counted from the one at the start: nothing is ever applied twice. A
// connection lost by this player himself puts the old one back.

int OwnRating()
{
	int rating = PlusSettings::Get(PlusSettings::eElo);
	return rating == PlusSettings::c_unset ? (int) Rating::c_start : rating;
}

void Keep(int p_rating)
{
	if (p_rating != OwnRating()) {
		PlusSettings::Set(PlusSettings::eElo, p_rating);
	}
	Log("rating kept: %d, at the start %d", OwnRating(), s_ratingBefore);
}

// The places that count, by racer; 0: none.
void Places(int* p_places)
{
	for (int i = 0; i < s_count; i++) {
		const sDriver& driver = s_drivers[i];
		// The checkpoints have those who left behind all others, and who had finished before he left where he was.
		p_places[i] = Racer(i)->m_pRaceProgress->GetRacePosition();
		if (driver.ended && driver.end < s_first + s_delay) {
			p_places[i] = 0; // never drove
		}
		// Everybody has fallen silent: this player's own connection may be what was lost.
		if (!s_watch && i != s_me && NumActive() < 2 && driver.ended && !driver.bye && Racer(i)->HasLeftRace() &&
			!(s_ownIn && s_ownIn <= driver.end)) {
			p_places[i] = 0;
		}
	}
}

void StartRating()
{
	s_ratingBefore = s_start.rating[s_me];
	s_rated = NumActive() > 1;
	if (!s_rated) {
		return;
	}
	int places[c_players];
	for (int i = 0; i < s_count; i++) {
		places[i] = i == s_me ? 2 : !s_drivers[i].gone;
	}
	Keep(s_ratingBefore + Rating::Change(s_start.rating, places, s_count, s_me));
}

// This player is in, and all controls up to there are here: what comes behind him changes nothing for him.
void SettleOwn()
{
	if (!s_rated || s_ownSettled || !s_ownIn || s_confirmed < s_ownIn || s_phase != eRace) {
		return;
	}
	s_ownSettled = 1;
	int places[c_players];
	Places(places);
	Keep(s_ratingBefore + Rating::Change(s_start.rating, places, s_count, s_me));
}

// The race is over: the same on all sides.
void Rate()
{
	int i, finished = 0;
	Places(s_placed);
	for (i = 0; i < s_count; i++) {
		finished |= Racer(i)->m_pRaceProgress->Lap > Racer(i)->m_pRaceProgress->NumLaps;
	}
	for (i = 0; i < s_count; i++) {
		s_changes[i] = finished ? Rating::Change(s_start.rating, s_placed, s_count, i) : 0;
		Log("rating: racer %d (player %d) place %d, %d %+d", i + 1, s_drivers[i].slot + 1, s_placed[i], s_start.rating[i], s_changes[i]);
		s_placed[i] = Racer(i)->m_pRaceProgress->GetRacePosition(); // to be shown
	}
	s_showChanges = 1;
	if (s_rated) {
		Keep(s_ratingBefore + s_changes[s_me]);
	}
	s_rated = 0;
}

// On the results page, below its box.
void DrawChanges()
{
	const Lobby::sSeries& series = Lobby::State().series;
	if (series.mode == Lobby::eModeTour) { // the tour's standings instead
		TourShop::sStanding rows[c_players];
		for (int i = 0; i < s_count; i++) {
			const int slot = s_drivers[i].slot;
			snprintf(rows[i].name, sizeof(rows[i].name), "%s", RacerName(i));
			rows[i].gained = s_gained[slot];
			rows[i].total = series.points[slot];
			rows[i].mine = i == s_me;
		}
		TourShop::DrawStandings(rows, s_count, 0.52f);
		return;
	}
	const float top = 0.52f, line = 0.042f;
	Screen::Box(0.2f, top - 0.015f, 0.8f, top + line * (float) s_count + 0.01f, 0xb0000060u);
	for (int i = 0; i < s_count; i++) {
		char text[64];
		float y = top + line * (float) (s_placed[i] - 1);
		unsigned int colour = i == s_me ? 0xffffd820u : Racer(i)->HasLeftRace() ? 0xffa0a0a0u : 0xffffffffu;
		snprintf(text, sizeof(text), "%d %s", s_placed[i], RacerName(i));
		Screen::Text(text, 0.225f, y, 0.4f, colour, Screen::eLeft, 0.36f);
		snprintf(text, sizeof(text), "%d", s_start.rating[i] + s_changes[i]);
		Screen::Text(text, 0.69f, y, 0.4f, colour, Screen::eRight);
		snprintf(text, sizeof(text), s_changes[i] ? "%+d" : "%d", s_changes[i]);
		Screen::Text(text, 0.78f, y, 0.4f, s_changes[i] > 0 ? 0xff60e060u : s_changes[i] < 0 ? 0xffff8060u : colour, Screen::eRight);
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
	snprintf(text, sizeof(text), "%s HAS LEFT", RacerName(p_racer));
	Screen::Message(text, 5000);
	if (s_rated && !s_ownSettled && NumActive() < 2) {
		Keep(s_ratingBefore); // nobody is left to be behind of: only the finish counts now
	}
}

// This player is out of the room, or out of step: his race goes on alone.
void Alone(const char* p_why)
{
	if (s_phase != eRace && s_phase != eSync && s_phase != eLoading) {
		return;
	}
	if (s_watch) {
		s_quit = p_why;
		return;
	}
	if (s_rated && !s_ownSettled) {
		Keep(s_ratingBefore); // a lost connection or a fault costs him nothing
	}
	s_rated = 0;
	s_alone = 1;
	s_serves = 0;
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

// /netstates file: a line per tick, the race's own number and its hashes, once the tick is final. tools/netplay_test.py compares the sides' files:
// every tick, not only those whose hash got through.
void WriteStates(unsigned int p_until)
{
	for (; s_states && s_written < p_until; s_written++) {
		unsigned int* hash = s_hash[(s_written + 1) % c_ring];
		fprintf(s_states, "%08x %u %08x %08x %08x %08x\n", s_start.race, s_written + 1 - s_first, hash[0], hash[1], hash[2], hash[3]);
	}
}

// For who comes in to watch: these ticks are final.
void Remember(unsigned int p_until)
{
	for (unsigned int tick = s_first + History::Ticks(); s_serves && tick <= p_until; tick++) {
		unsigned int controls[c_players];
		unsigned short hash[c_hashes];
		int i;
		for (i = 0; i < s_count; i++) {
			controls[i] = s_drivers[i].used[tick % c_ring];
		}
		for (i = 0; i < c_hashes; i++) {
			hash[i] = (unsigned short) Fold(s_hash[tick % c_ring][i]);
		}
		History::Add(controls, hash);
	}
}

void CompareHashes()
{
	unsigned int confirmed = s_next - 1 < s_confirmed ? s_next - 1 : s_confirmed;
	WriteStates(confirmed);
	Remember(confirmed);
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
				snprintf(text, sizeof(text), "WAITING FOR %s", RacerName(i));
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
		p_out.Short(s.rating[i]);
		p_out.Long(s.loadout[i]);
		for (int k = 0; k < tTourCardCount; k++) {
			p_out.Byte(s.cards[i][k]);
		}
	}
	p_out.Bytes(&s.series, sizeof(s.series));
}

// -> 1: one that a race can be made from.
int ReadStart(cIn& p_in, sStart& s)
{
	memset(&s, 0, sizeof(s));
	s.race = p_in.Long();
	s.seed = p_in.Long();
	s.delay = p_in.Byte();
	s.detail = p_in.Byte();
	s.finish = p_in.Byte();
	s.count = p_in.Byte();
	if (s.count < 2 || s.count > c_players) {
		return 0;
	}
	unsigned int slots = 0, places = 0;
	for (int i = 0; i < s.count; i++) {
		s.slot[i] = p_in.Byte();
		s.grid[i] = p_in.Byte();
		s.rating[i] = (int) p_in.Short();
		s.loadout[i] = p_in.Long();
		for (int k = 0; k < tTourCardCount; k++) {
			s.cards[i][k] = p_in.Byte();
		}
		if (s.slot[i] >= c_players || s.grid[i] < 1 || s.grid[i] > s.count || !Lobby::ValidCards(s.cards[i]) ||
			s.rating[i] != Rating::Clamp(s.rating[i]) ||
			(slots >> s.slot[i] & 1)) {
			return 0;
		}
		slots |= 1u << s.slot[i];
		places |= 1u << s.grid[i];
	}
	p_in.Bytes(&s.series, sizeof(s.series));
	return p_in.Done() && s.race && Lobby::ValidSeries(s.series) && s.series.round < s.series.count && s.delay <= 16 &&
		s.detail >= 1 && s.detail <= 10 && places == (2u << s.count) - 2;
}

void OnStart(int p_from, cIn& p_in)
{
	Lobby::sState& lobby = Lobby::State();
	static sStart s;
	if (!ReadStart(p_in, s) || s_phase != eLobby || p_from != Room::Leader() || !Lobby::Mine().ready || !Lobby::FrontEnd() ||
		gTheGameManager.pMenuManager->CurrMenuType != tMenuPlusLobby) {
		return;
	}
	// Everybody in the room, each once, with the car and the cards that he told us himself.
	unsigned int here = 0, slots = 0;
	for (int p = 0; p < c_players; p++) {
		here |= (unsigned int) Room::Member(p).present << p;
	}
	for (int k = 0; k < s.count; k++) {
		slots |= 1u << s.slot[k];
	}
	if (slots != here) {
		return;
	}
	for (int r = 0; r < s.count; r++) {
		const Lobby::sPlayer& player = lobby.players[s.slot[r]];
		if (!player.known || LoadoutHash(player.loadout) != s.loadout[r] || player.rating != s.rating[r] ||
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

// --- spectators
//
// Who comes into the room while a race runs is a member like any other and gets a slot; he drives from the next race on. This
// race he watches: from one of the racers he gets its start, the cars and drivers, and then the controls of all from the first
// tick on. He loads the race and runs its ticks as fast as he can, without a sound, until he is a few ticks behind the last one
// that came; from there he goes with the clock. He runs final ticks only, so nothing is ever rolled back.

struct sServe { // a player who gets the race from this one
	unsigned int askedAt, movedAt, sentAt, backAt, briefAt; // ms
	int acked, sent;           // ticks
	int flight[c_flight], at;  // where the last datagrams ended
	int told;
	unsigned int bytes;
};
sServe s_serve[c_players];

int MayLead(int p_slot)
{
	if (s_phase == eLobby) {
		return (s_here[p_slot].state & Room::eCanJoin) && (unsigned int) Ms() - s_here[p_slot].at < 3000;
	}
	return s_phase != eFree && RacerOf(p_slot) >= 0;
}

int State()
{
	return s_phase == eLobby ? 0 : Room::eAway | (s_phase == eRace && s_serves ? Room::eCanJoin : 0);
}

void OnHere(int p_from, unsigned int p_race, int p_state)
{
	sHere& here = s_here[p_from];
	here.state = p_state;
	here.at = (unsigned int) Ms();
	if (p_state & Room::eCanJoin) {
		here.race = p_race;
	}
	if (s_phase == eLobby) {
		Lobby::State().players[p_from].away = p_state != 0;
	}
}

// The start of the race, or a racer's car and driver, or both, whatever he lacks.
void SendBrief(int p_to, int p_parts)
{
	unsigned int gone = 0;
	for (int i = 0; i < s_count; i++) {
		gone |= (unsigned int) s_drivers[i].gone << i;
	}
	for (int part = 0; part <= s_count; part++) {
		if (p_parts >> part & 1) {
			continue;
		}
		cOut out;
		out.Long(s_start.race);
		out.Byte(part);
		if (part) {
			out.Bytes(&s_loadouts[part - 1], sizeof(s_loadouts[0]));
		}
		else {
			out.Byte(gone);
			WriteStart(out);
		}
		Room::Send(p_to, Room::eBrief, out);
	}
}

void OnWatch(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long(), now = (unsigned int) Ms();
	int parts = p_in.Short(), have = (int) p_in.Long(), gap = p_in.Byte();
	if (!p_in.Done() || !race || !s_serves || race != History::Race() || have < 0 || have > History::Ticks()) {
		return;
	}
	sServe& serve = s_serve[p_from];
	if (parts != (2 << s_count) - 1) {
		if (race == s_start.race && now - serve.briefAt > 150) {
			memset(&serve, 0, sizeof(serve));
			serve.briefAt = now;
			SendBrief(p_from, parts);
		}
		return;
	}
	serve.askedAt = now;
	if (have > serve.acked) {
		serve.acked = have;
		serve.movedAt = now;
	}
	if (gap && now - serve.backAt > (unsigned int) Room::Member(p_from).rtt + 100) {
		serve.backAt = now;
		serve.sent = serve.acked;
	}
}

// Ticks from p_first on, as many as fit; -> where it ended.
int SendHistory(int p_to, int p_first)
{
	cOut out;
	unsigned int ends = 0;
	int i, total = History::Ticks();
	for (i = 0; i < s_count; i++) {
		ends |= (unsigned int) s_drivers[i].ended << i;
	}
	out.Long(History::Race());
	out.Long(total);
	out.Byte(s_over || s_phase == eLobby);
	out.Byte(ends);
	for (i = 0; i < s_count; i++) {
		if (ends >> i & 1) {
			out.Long(s_drivers[i].end - s_first);
		}
	}
	out.Long(p_first);
	cOut body;
	body.size = out.size + 2;
	int count = History::Write(body, p_first, total < p_first + 60000 ? total : p_first + 60000);
	out.Short(count);
	out.Bytes(body.data + out.size, body.size - out.size);
	Room::Send(p_to, Room::eHistory, out);
	s_serve[p_to].bytes += out.size;
	return p_first + count;
}

void Serve(unsigned int p_now)
{
	const int total = History::Ticks();
	for (int to = 0; to < c_players && s_serves; to++) {
		sServe& serve = s_serve[to];
		if (!serve.askedAt || p_now - serve.askedAt > 2000 || !Room::Member(to).present) {
			continue;
		}
		if (serve.sent < serve.acked) {
			serve.sent = serve.acked;
		}
		if (total - serve.acked <= 45) {
			// He is with us: all that he has not said he has, again and again.
			if (!serve.told && total > serve.acked) {
				serve.told = 1;
				Log("player %d watches: %d ticks in %u bytes", to + 1, total, serve.bytes);
			}
			unsigned int since = p_now - serve.sentAt;
			if ((serve.sent < total && since >= 30) || (serve.acked < total && since >= 60) || since > 500) {
				serve.sent = SendHistory(to, serve.acked);
				serve.sentAt = p_now;
			}
			continue;
		}
		if (serve.sent > serve.acked && p_now - serve.movedAt > 400u + Room::Member(to).rtt) {
			serve.sent = serve.acked; // lost, and nothing came after it
			serve.movedAt = p_now;
		}
		for (int k = 0; k < c_atOnce && serve.sent < total; k++) {
			int flying = 0;
			for (int i = 0; i < c_flight; i++) {
				flying += serve.flight[i] > serve.acked && serve.flight[i] <= serve.sent;
			}
			if (flying >= c_flight) {
				break;
			}
			serve.sent = SendHistory(to, serve.sent);
			serve.flight[serve.at++ % c_flight] = serve.sent;
			serve.sentAt = p_now;
		}
	}
}

// --- ... and he who watches

void OnBrief(int p_from, cIn& p_in)
{
	static sStart start;
	static Lobby::sLoadout loadout;
	unsigned int race = p_in.Long();
	int part = p_in.Byte(), size = p_in.left;
	if (s_phase != eLobby || !s_ask.race || race != s_ask.race || part > c_players || (s_ask.parts >> part & 1) || !Lobby::FrontEnd()) {
		return;
	}
	if (!part) {
		unsigned int gone = p_in.Byte();
		if (!ReadStart(p_in, start) || start.race != race) {
			return;
		}
		s_start = start;
		s_ask.gone = gone;
	}
	else {
		p_in.Bytes(&loadout, sizeof(loadout));
		PlayerName::Clean(loadout.name, loadout.name, sizeof(loadout.name));
		if (!p_in.Done() || !Lobby::Valid(loadout)) {
			return;
		}
		memcpy((void*) &s_loadouts[part - 1], (const void*) &loadout, sizeof(loadout));
	}
	s_ask.parts |= 1 << part;
	s_ask.startBytes += size;
}

void OnHistory(int p_from, cIn& p_in)
{
	unsigned int race = p_in.Long();
	int size = p_in.left;
	if (!s_watch || (s_phase != eLoading && s_phase != eRace) || race != s_start.race) {
		return;
	}
	int total = (int) p_in.Long(), over = p_in.Byte(), i;
	unsigned int ended = p_in.Byte();
	int ends[c_players];
	for (i = 0; i < s_count; i++) {
		ends[i] = ended >> i & 1 ? (int) p_in.Long() : -1;
		if (ended >> i & 1 && (ends[i] < -1 || ends[i] > History::c_maxTicks)) {
			return;
		}
	}
	int first = (int) p_in.Long(), count = p_in.Short(), had = History::Ticks();
	if (p_in.bad || total < 0 || total > History::c_maxTicks || first < 0 || first + count > total) {
		return;
	}
	s_ask.heardAt = (unsigned int) Ms();
	s_ask.bytes += size;
	s_ask.news = 1;
	if (first > had) {
		s_ask.gap = 1;
		return;
	}
	if (!History::Read(p_in, first, count)) {
		return;
	}
	if (History::Ticks() > had) {
		s_ask.gap = 0;
	}
	s_ask.total = total > s_ask.total ? total : s_ask.total;
	s_ask.over |= over;
	for (i = 0; i < s_count; i++) {
		// Never for a tick that has run already: who sends this has told the end with the first tick after it.
		if (ended >> i & 1 && !s_drivers[i].ended && (s_phase == eLoading || s_first + ends[i] + 1 >= s_next)) {
			s_drivers[i].gone = s_drivers[i].ended = 1;
			s_ask.ends[i] = ends[i];
		}
	}
}

void SendWatch()
{
	cOut out;
	out.Long(s_ask.race);
	out.Short(s_ask.parts);
	out.Long(s_watch ? History::Ticks() : 0);
	out.Byte(s_ask.gap);
	Room::Send(s_ask.from, Room::eWatch, out);
	s_ask.sentAt = (unsigned int) Ms();
	s_ask.news = 0;
}

// In the lobby: the others race, so this player goes to watch them. -> 1: he is about to
int AskToWatch(unsigned int p_now, int p_onPage)
{
	int from = -1;
	for (int i = c_players - 1; i >= 0; i--) {
		const sHere& here = s_here[i];
		if ((here.state & Room::eCanJoin) && p_now - here.at < 1500 && here.race != s_avoid && Room::Member(i).linked &&
			(from < 0 || from != s_ask.from)) {
			from = i;
		}
	}
	if (from < 0) {
		if (s_ask.race) { // over before he had it all
			memset(&s_ask, 0, sizeof(s_ask));
			s_start.race = 0;
		}
		return 0;
	}
	if (s_ask.race != s_here[from].race) {
		memset(&s_ask, 0, sizeof(s_ask));
		s_ask.race = s_here[from].race;
		s_ask.since = p_now;
		s_start.race = 0;
	}
	s_ask.from = from;
	Room::Note("A RACE IS RUNNING", 1000);
	if (!p_onPage) {
		return 1;
	}
	int complete = (s_ask.parts & 1) && s_ask.parts == (2 << s_start.count) - 1;
	for (int k = 0; complete && k < s_start.count; k++) {
		if (LoadoutHash(s_loadouts[k]) != s_start.loadout[k]) {
			memset(&s_ask, 0, sizeof(s_ask));
			s_start.race = 0;
			return 1;
		}
	}
	if (complete) {
		Log("the start: %u bytes, %u ms after asking", s_ask.startBytes, p_now - s_ask.since);
		for (int k = 0; k < c_players; k++) {
			s_ask.ends[k] = -1;
		}
		s_ask.heardAt = p_now;
		s_watch = 1;
		s_quit = 0;
		Lobby::State().locked = 1;
		StartRace();
		SendWatch();
	}
	else if (p_now - s_ask.sentAt > 100) {
		SendWatch();
	}
	return 1;
}

// While he loads and watches: says what he has, and asks somebody else when nothing comes.
void Follow(unsigned int p_now)
{
	if (s_phase != eLoading && s_phase != eRace) {
		return;
	}
	unsigned int silent = p_now - s_ask.heardAt;
	if (s_phase == eRace && silent > 2000 && p_now - s_loadedAt > 2000) {
		int others = 0, racing = 0, next = -1;
		for (int k = 1; k <= c_players; k++) {
			int slot = (s_ask.from + k) % c_players;
			const sHere& here = s_here[slot];
			if (Room::Member(slot).present && here.race == s_start.race) {
				others++;
				racing |= (here.state & Room::eCanJoin) && p_now - here.at < 3000;
				next = next < 0 ? slot : next;
			}
		}
		if (!others || silent > (racing ? 20000u : 5000u)) {
			s_quit = others ? "LOST THE RACE" : "THE OTHERS HAVE LEFT";
			return;
		}
		static unsigned int s_changed;
		if (next != s_ask.from && p_now - s_changed > 1000) {
			s_changed = p_now;
			Log("player %d sends nothing: asking player %d", s_ask.from + 1, next + 1);
			s_ask.from = next;
			SendWatch();
		}
	}
	if (p_now - s_ask.sentAt > (s_ask.news ? 15u : 100u)) {
		SendWatch();
	}
}

// Nothing is to be heard of a race that runs many times too fast.
void Mute(int p_on)
{
	cSoundInterface* sound = cSoundInterface::GetSoundSystem(0);
	if (!sound || (p_on != 0) == (s_volumes[0] >= 0.0f)) {
		return;
	}
	if (p_on) {
		sound->MasterGetVolume(&s_volumes[0], &s_volumes[1]);
		sound->MasterSetVolume(0.0f, 0.0f);
	}
	else {
		sound->MasterSetVolume(s_volumes[0], s_volumes[1]);
		s_volumes[0] = -1.0f;
	}
}

// The camera to the racer in view, wherever it is: a rollback puts back who had it then.
void HoldView()
{
	for (int i = 0; i < s_count; i++) {
		if (i != s_view && Racer(i)->m_pCamera) {
			Racer(s_view)->TakeCamera(Racer(i));
		}
	}
}

void View(int p_racer)
{
	if (p_racer != s_view) {
		s_view = p_racer;
		HoldView();
		Log("watching racer %d, %s", p_racer + 1, RacerName(p_racer));
	}
}

void ViewNext(int p_step)
{
	for (int k = 1; k < s_count; k++) {
		int racer = (s_view + k * p_step + k * s_count) % s_count;
		if (!Racer(racer)->HasLeftRace()) {
			View(racer);
			return;
		}
	}
}

void OnLeft(int p_slot)
{
	memset(&s_here[p_slot], 0, sizeof(s_here[p_slot]));
	memset(&s_serve[p_slot], 0, sizeof(s_serve[p_slot]));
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
			s_drivers[racer].bye = Room::SaidBye(p_slot);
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
	s_numOrder = 0; // of a room this player is no longer in
	Alone("LOST THE CONNECTION");
	Lobby::State().locked = 0;
	if (!s_watch) { // his race goes on until he is out of it
		s_start.race = 0;
	}
}

// While a race runs, to watch it. Not while one is about to begin: all who are here take part.
int MayOpen() { return s_phase == eLobby ? s_menuSince && !s_start.race : (s_phase == eRace && !s_watch) || s_phase == eFree; }
unsigned int Starting() { return s_start.race; }
int InLobby() { return s_phase == eLobby; }

const Room::sEvents c_events = {MayOpen, OnStart, OnAccept, OnLaunch, OnInput, OnLeft, OnLost, Starting, InLobby,
	MayLead, State, OnHere, OnWatch, OnBrief, OnHistory};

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
	if (c_grid == eGridWinnerFirst && !s_numOrder) {
		// The best at the back; the same rating: as drawn.
		for (i = 1; i < p_start.count; i++) {
			int racer = line[i], k = i;
			for (; k > 0 && p_start.rating[line[k - 1]] > p_start.rating[racer]; k--) {
				line[k] = line[k - 1];
			}
			line[k] = racer;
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
		// (In a tour nobody can be ready before he has left the shop.)
		if (!player.known || !player.ready || player.round != round || player.away) {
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
		s.rating[s.count] = lobby.players[i].rating;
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
	static const eLegoCheats c_lasting[] = {tLegoCheatBeMartian, tLegoCheatTopDown, tLegoCheatMirrorMode, tLegoCheatWideAngleCam, tLegoCheatSuperSpeed};
	for (int i = 0; (what & 64) && i < 5; i++) {
		PlusCheats::Set(c_lasting[i], !PlusCheats::On(c_lasting[i]));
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
	s_finish = s_over = s_ownIn = 0;
	s_giveUp = s_pauseHeld = s_paused = s_fireHeld = 0;
	s_askedToGiveUp = 0;
	s_ownSettled = 0;
	s_at = -1;
	s_slow = s_back = 0;
	s_rollbacks = s_rollbackTicks = s_deepest = s_stalls = s_compared = s_steps = s_restores = 0;
	s_stepMs = s_restoreMs = s_rollbackMs = s_worstRollback = 0;
	Input::SetLocalPlayer(s_watch ? (int) c_players : s_me); // nobody's: no pad shakes for him
	MakeRecord();
	if (s_watch) {
		s_phase = eRace;
		s_loadedAt = s_raceMs = (unsigned int) Ms();
		s_sentAtStart = Room::Link() ? Room::Link()->m_sent : 0;
		s_bytesAtStart = Room::Link() ? Room::Link()->m_sentBytes : 0;
		s_ticksAtStart = 0;
		s_catchingUp = 1;
		Mute(1);
		Log("loaded to watch after %u ms: first tick %u, %d ticks are here", s_loadedAt - s_ask.since, s_first, History::Ticks());
		return;
	}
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
	Log("loaded: first tick %u, laps %d, %d of %u objects", s_first, gpRaceData->NumberOfLaps, cObjectList::NumOfWorldObjects, cObjectList::MaxObjects);
	Log("own cheats: %x of %x", gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated, PlusCheats::Chosen());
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
	StartRating();
}

void Detach(cGameLoopTimeController* p_timer)
{
	Log("left the race");
	Input::SetLocalPlayer(-1);
	Mute(0);
	if (!s_alone) { // who lost the others may come back and watch the rest
		s_avoid = s_start.race;
	}
	s_watch = 0;
	memset(&s_ask, 0, sizeof(s_ask));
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
	PlusCheats::Restore();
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

// The last tick in lockstep has run: the result is everybody's.
void RaceOver()
{
	s_phase = eFree;
	s_over = s_next - 1;
	WriteStates(s_over);
	Remember(s_over);
	RecordResult();
	Rate();
	Log("finish: tick %u hash %08x %08x %08x %08x", s_finish, s_hash[s_finish % c_ring][0], s_hash[s_finish % c_ring][1],
		s_hash[s_finish % c_ring][2], s_hash[s_finish % c_ring][3]);
	Stats("race over");
}

void Leave()
{
	Stats("end");
	cSecondaryManager::RequestExitGame();
	s_end = 0;
}

// After every tick.
void TestSwitches()
{
	if (s_vanish && s_next - s_first >= s_vanish) {
		Log("vanishing at tick %u", s_next);
		NetSystem::Vanish();
	}
	if (s_bye && s_next - s_first >= s_bye) {
		Log("leaving at tick %u", s_next);
		s_bye = 0;
		Leave();
	}
	const Lobby::sSeries& series = Lobby::State().series;
	if (s_end && (s_next - s_first >= s_end || (s_over && s_next > s_over + 90 + 10 * (s_watch ? s_count : s_me) &&
					 (s_racesWanted ? s_racesDone >= s_racesWanted : series.round >= series.count)))) {
		Leave();
	}
}

// A tick of the race that he watches. The controls are here.
void WatchTick(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	const int at = (int) (s_next - s_first);
	const unsigned int* controls = History::Controls(at);
	for (int i = 0; i < s_count; i++) {
		sDriver& driver = s_drivers[i];
		driver.input[s_next % c_ring] = controls[i];
		driver.have = s_next;
		if (driver.ended) {
			driver.end = s_first + s_ask.ends[i];
			if (s_next == driver.end + 1 && !s_catchingUp) {
				char text[64];
				snprintf(text, sizeof(text), "%s HAS LEFT", RacerName(i));
				Screen::Message(text, 5000);
			}
		}
	}
	Step(p_list, p_timer, p_dt, s_next);
	s_confirmed = s_next;
	WriteStates(s_next);
	const unsigned short* hash = History::Hash(at);
	if (hash) {
		const unsigned int* own = s_hash[s_next % c_ring];
		int same = 1;
		for (int k = 0; k < c_hashes; k++) {
			same &= Fold(own[k]) == hash[k];
		}
		s_compared++;
		if (!same) {
			Log("DESYNC with player %d at tick %u: random %04x/%04x cosmetic %04x/%04x racers %04x/%04x objects %04x/%04x",
				s_ask.from + 1, s_next, Fold(own[0]), hash[0], Fold(own[1]), hash[1], Fold(own[2]), hash[2], Fold(own[3]), hash[3]);
			s_quit = "OUT OF STEP WITH THE RACE";
		}
	}
	s_next++;
	if (Racer(s_view)->HasLeftRace()) {
		ViewNext(1);
	}
	TestSwitches();
}

// He is where the others are.
void CaughtUp()
{
	s_catchingUp = 0;
	Mute(0);
	Screen::Message("", 0);
	int ticks = (int) (s_next - s_first) - s_ticksAtStart;
	unsigned int now = (unsigned int) Ms();
	Log("caught up at tick %u, %u ms after asking, %u ms after loading: %d ticks of %d racers in %u bytes (%u as they are), %.2f ms each",
		s_next, now - s_ask.since, now - s_loadedAt, ticks, s_count, s_ask.bytes, ticks * s_count * 4,
		s_steps ? s_stepMs / s_steps : 0.0);
	cRaceManager* race = RaceManager();
	if (race && race->m_State == tRaceManagerStateRacing) {
		gTheGameManager.PlayMusic(tMusicWorld, (gpRaceData->TrackID != 5 ? -2 : 0) + 4); // Race Control's, at the start
	}
	for (int i = 0; i < s_count; i++) {
		if (Racer(i)->m_pRaceProgress->GetRacePosition() == 1 && !Racer(i)->HasLeftRace()) {
			View(i);
			break;
		}
	}
	s_clockStart = Ms() - (s_next - s_first) * 1000.0 / cAtomPhysics::PhysicsFPS / s_speed;
}

// The keys of who watches: another player, or out (not for who has finished a race and looks on: pause is the menu's).
void WatchKeys(int p_mayQuit)
{
	cControlData data = Keys(), next, previous, pause;
	next.SetButton(7, 1.0f);
	previous.SetButton(8, 1.0f);
	pause.SetButton(9, 1.0f);
	unsigned int buttons = Pack(data), now = 0;
	// Keys steer little by little: a tap does not get far, and it takes a while to go back.
	now |= buttons & Pack(next) || data.m_D[0] > (s_keysBefore & 1 ? 4 : 16) ? 1 : 0;
	now |= buttons & Pack(previous) || data.m_D[0] < (s_keysBefore & 2 ? -4 : -16) ? 2 : 0;
	now |= buttons & Pack(pause) ? 4 : 0;
	unsigned int pressed = now & ~s_keysBefore;
	s_keysBefore = now;
	if (pressed & 3) {
		ViewNext(pressed & 1 ? 1 : -1);
	}
	if (pressed & 4 && p_mayQuit) {
		s_quit = "";
	}
}

// Who has finished looks on until the race ends. Only once the finish is final: a rollback must not take it back.
void Spectate()
{
	const int may = s_phase == eRace && s_ownIn && s_confirmed >= s_ownIn && !gPauseMode.m_Paused;
	if (may) {
		WatchKeys(0);
		if (Racer(s_view)->HasLeftRace()) {
			ViewNext(1);
		}
	}
	else {
		s_keysBefore = ~0u; // what is held at the finish is for the car
		if (s_phase != eRace || !s_ownIn) {
			View(s_me);
		}
	}
}

void WatchTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt)
{
	if (s_quit) {
		Log("no longer watching: %s", s_quit[0] ? s_quit : "the player's wish");
		static char s_why[64];
		snprintf(s_why, sizeof(s_why), "%s", s_quit);
		s_quit = 0;
		s_alone = 0;
		Mute(0);
		RaceManager()->QuitRace(1); // RunTicks sees it: Detach
		if (s_why[0]) {
			Room::Note(s_why, 6000);
		}
		return;
	}
	const double start = Ms(), perTick = 1000.0 / cAtomPhysics::PhysicsFPS / s_speed;
	WatchKeys(1);
	int here = History::Ticks();
	if (s_catchingUp) {
		s_resim = 1;
		while ((int) (s_next - s_first) < here && !s_finish && !s_quit && Ms() - start < c_catchUpMs) {
			WatchTick(p_list, p_timer, p_tickTime);
		}
		s_resim = 0;
		int at = (int) (s_next - s_first);
		if (s_finish || (here - at <= c_buffer && s_ask.total - here <= 2 * c_buffer * s_speed && here)) {
			CaughtUp();
		}
		else {
			char text[64];
			snprintf(text, sizeof(text), "JOINING THE RACE: %d%%", s_ask.total ? (int) (100.0 * at / s_ask.total) : 0);
			Screen::Message(text, 1000);
		}
	}
	else {
		int behind = here - (int) (s_next - s_first), ran = 0;
		if (behind > c_farBehind * s_speed) {
			Log("far behind at tick %u: %d ticks", s_next, behind);
			s_catchingUp = 1;
			s_ticksAtStart = s_next - s_first;
			Mute(1);
		}
		unsigned int target = s_first + (unsigned int) ((start - s_clockStart) / perTick) + 1;
		while (s_next < target && ran < 4 && !s_finish && !s_quit) {
			if (behind <= 0) {
				// Nothing to run: start again with a few in hand.
				s_stalls++;
				s_clockStart = start - ((s_next - s_first) - c_buffer) * perTick;
				if (Ms() - s_ask.heardAt > 1500.0) {
					Screen::Message("WAITING FOR THE RACE", 300);
				}
				break;
			}
			WatchTick(p_list, p_timer, p_tickTime);
			behind--;
			ran++;
		}
		if (behind > c_hurry * s_speed) {
			s_clockStart -= perTick * 0.1 * ran;
		}
	}
	if (s_finish) {
		RaceOver();
	}
	if (Room::Link()) {
		Room::Link()->Pump();
	}
	double elapsed = (Ms() - s_clockStart) / perTick;
	float dt = (float) ((s_next - s_first) - elapsed);
	p_dt = s_catchingUp ? 0.0f : dt < 0.0f ? 0.0f : dt > 1.0f ? 1.0f : dt;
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
		if (::Lobby::State().solo && OnPage()) { // a tour's setup is the lobby's page, without the room
			gTheGameManager.pDemoManager->ResetTimer();
			::Lobby::Refresh(gTheGameManager.pMenuManager);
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
		else if (s_watch) {
			Follow(now);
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
		if (s_phase >= eLoading) {
			unsigned int racers = 0;
			for (int i = 0; i < c_players; i++) {
				racers |= (unsigned int) (!s_watch && RacerOf(i) >= 0) << i;
			}
			Room::RaceFrame(now, racers);
		}
		Serve(now);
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
		if (s_releaseEnter && p_now > s_releaseEnter) { // here too: the race goes on behind the menus
			Platform::SetKey(0x1c, 0);
			s_releaseEnter = 0;
		}
		cMenuManager* menu = gTheGameManager.pMenuManager;
		const int shop = menu && menu->CurrMenuType == tMenuTourCard; // a tour: the shop comes before the lobby
		if (!menu || (menu->CurrMenuType != tMenuPostRace && !shop) || menu->FadeMode != tMenuFadeModeNormal) {
			s_continueAt = 0;
			return;
		}
		if (shop) {
			::Lobby::Shop();
			menu->Selected(menu->MenuDepth) = TourShop::c_doneRow;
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
		if (lobby.wish == ::Lobby::eWishCancel) {
			lobby.wish = ::Lobby::eWishNothing;
			if (!s_setup.byCode) {
				lobby.leave = 1;
				return;
			}
			if (!lobby.connected) {
				Log("called off");
				ToDoor(0);
				return;
			}
		}
		::Lobby::Mine().rating = OwnRating();
		Room::Frame(p_now);
		if (s_setup.byCode && Room::Failed()) {
			ToDoor(lobby.note ? lobby.note : ""); // where the code is entered, with the reason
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
		if (AskToWatch(p_now, onPage)) {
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
			::Lobby::Shop();
			return;
		}
		// A script (/netkeys) gets to see the final standings: no new series by itself.
		int shown = lobby.series.count > 1 && lobby.series.round >= lobby.series.count &&
			HasCommandLineSwitch("/netkeys");
		int expected = Room::Count() >= s_players || s_racesDone;
		if (lobby.autoReady && !shown && expected && !::Lobby::Mine().ready && !::Lobby::Picking() && p_now - s_menuSince > 1500) {
			::Lobby::Mine().ready = 1;
			::Lobby::Mine().round = lobby.series.round < lobby.series.count ? lobby.series.round : 0;
		}
		if (Room::Leads()) {
			Offer(p_now);
		}
	}

	void ToDoor(const char* p_why)
	{
		static char s_why[64], s_detail[128];
		snprintf(s_why, sizeof(s_why), "%s", p_why ? p_why : "");
		snprintf(s_detail, sizeof(s_detail), "%s", p_why ? Room::Readout() : "");
		Room::Close(1);
		::Lobby::Door();
		::Lobby::State().note = p_why ? s_why : 0;
		::Lobby::State().detail = *s_detail ? s_detail : 0;
		if (OnPage()) {
			::Lobby::Refresh(gTheGameManager.pMenuManager);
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

	int BackToLobby()
	{
		if (s_phase != eLobby || !s_defaulted) {
			return 0;
		}
		Log("lobby");
		return 1;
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

	int PageInUse() { return s_phase == eLobby || ::Lobby::State().solo; }
	int WantsText() { return PageInUse() && (::Lobby::Typing() || ::Lobby::Naming()); }
	void Typed(unsigned int p_char) { ::Lobby::Typed(p_char); }
	wchar_t* NameToEnter() { return PageInUse() ? ::Lobby::NameToEnter() : 0; }
	void NameEntered(const wchar_t* p_name) { ::Lobby::NameEntered(p_name); }
	const char* RacerName(int p_racer) { return p_racer >= 0 && p_racer < s_count ? ::RacerName(p_racer) : ""; }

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
	int LocalRacer() { return s_inRace ? s_view : -1; }
	int Racers() { return s_inRace ? s_count : 0; }
	int GridPlace(int p_racer) { return p_racer >= 0 && p_racer < s_count ? s_start.grid[p_racer] : p_racer + 1; }
	float FinishLimit() { return s_inRace ? (float) s_start.finish : 0.0f; }
	void MenuText(cMenuManager* p_menu) { ::Lobby::MenuText(p_menu); }
	void MenuLayout(cMenuManager* p_menu) { ::Lobby::MenuLayout(p_menu); }
	int MenuSelect(cMenuManager* p_menu, int p_item)
	{
		return PageInUse() ? ::Lobby::MenuSelect(p_menu, p_item) : 0;
	}
	int MenuSide(cMenuManager* p_menu, int p_item, int p_step)
	{
		return PageInUse() ? ::Lobby::MenuSide(p_menu, p_item, p_step) : 0;
	}
	int MenuBack(cMenuManager* p_menu) { return PageInUse() ? ::Lobby::MenuBack(p_menu) : 0; }
	int MenuVertical(int p_item, int p_step) { return PageInUse() ? ::Lobby::MenuVertical(p_item, p_step) : -1; }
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
		else if (s_phase == eLobby && ::Lobby::Choosing() && ::Lobby::State().room && ::Lobby::State().room[0]) {
			char text[48]; // the others may be waiting to be told
			snprintf(text, sizeof(text), "ROOM %s", ::Lobby::State().room);
			Screen::Text(text, 0.02f, 0.955f, 0.36f, 0xffffffffu, Screen::eLeft);
		}
		// The first is in: how long the others have.
		int left = -1;
		cRaceManager* race = s_inRace ? RaceManager() : 0;
		if ((s_phase == eRace || s_phase == eFree) && race && race->m_State == tRaceManagerStateRacing && race->m_SinceWinner >= 0.0f &&
			s_start.finish) {
			left = (int) ((float) s_start.finish - race->m_SinceWinner + 0.999f);
		}
		Screen::Countdown(left);
		cMenuManager* pages = gTheGameManager.pMenuManager;
		if (s_phase == eFree && race && s_showChanges && pages && pages->CurrMenuType == tMenuPostRace && pages->FadeMode == tMenuFadeModeNormal) {
			DrawChanges();
		}
		if (page || s_phase >= eSync) {
			Screen::Draw(page);
		}
		if (s_phase == eRace && (s_watch ? !s_catchingUp : s_view != s_me)) {
			char text[64];
			snprintf(text, sizeof(text), "WATCHING %s", RacerName(s_view));
			Screen::Text(text, 0.5f, 0.88f, 0.45f, 0xffffffffu, Screen::eCentre);
		}
		if (s_phase == eRace && s_paused) {
			const int asked = s_askedToGiveUp && (int) (s_next - s_askedToGiveUp) < c_giveUpTicks;
			TourShop::Panel(0.24f, 0.22f, 0.74f, 0.39f, 1);
			Screen::Text("PAUSED", 0.49f, 0.235f, 0.75f, 0xffffffa0u, Screen::eCentre);
			Screen::Text(asked ? "FIRE AGAIN TO GIVE UP THE RACE" : "FIRE: GIVE UP THE RACE", 0.49f, 0.32f, 0.34f,
				asked ? 0xffff6868u : 0xff8890b8u, Screen::eCentre, 0.46f);
			TourShop::DrawCards(LocalRacer(), 0.16f, 0.42f, 0.82f, 0.95f, 2);
		}
	}

	int RunTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt)
	{
		if (s_phase != eSync && s_phase != eRace && s_phase != eFree) {
			s_frameAt = 0;
			return 0;
		}
		// For the test: no frame of a race or of its results may hang.
		unsigned int frame = (unsigned int) Ms();
		if (s_frameAt && frame - s_frameAt > 1000) {
			Log("stood still for %u ms before tick %u", frame - s_frameAt, s_next);
		}
		s_frameAt = frame;
		if (RaceGone()) {
			if (s_phase == eRace && !s_watch) {
				s_rated = 0; // he left: what is kept stands
				Alone("THE RACE ENDED");
			}
			Detach(p_timer);
			return 0;
		}
		p_dt = 0.0f;
		if (s_phase == eSync) {
			return 1;
		}

		if (s_watch && s_phase == eRace) {
			WatchTicks(p_list, p_timer, p_tickTime, p_dt);
			return 1;
		}

		if (s_hitch > 0) {
			Platform::Delay(s_hitch);
		}
		double now = Ms();
		if (s_phase == eRace && s_rollback < s_next) {
			Rollback(p_list, p_timer, p_tickTime);
		}
		s_rollback = c_never;

		sDriver& me = s_drivers[Own()];
		const double perTick = 1000.0 / cAtomPhysics::PhysicsFPS / s_speed;
		const int paused = gPauseMode.m_Paused && !Active(); // nobody waits for him; ticks would take the menu's keys
		if (paused) {
			s_clockStart = now - (s_next - s_first) * perTick;
		}
		unsigned int target = paused ? s_next : s_first + (unsigned int) ((now - s_clockStart) / perTick) + 1;
		int ran = 0;
		while (s_next < target && ran < 4 && !RaceGone()) { // gone: Detach, in the next frame
			if (s_phase == eRace && s_finish) {
				if (s_confirmed < s_finish) {
					break; // the end of the race is a guess until the controls up to it are here
				}
				View(s_me); // the results are the own
				RaceOver();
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
					SetInput(i, s_next, i == Own() ? me.input[s_next % c_ring] : 0);
				}
				RunTick(p_list, p_timer, p_tickTime);
			}
			s_next++;
			ran++;
			if (s_next % 300 == 0) {
				Stats("race");
			}
			TestSwitches();
		}
		if (s_phase == eRace) {
			SettleOwn();
			CompareHashes();
		}
		Spectate();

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
		if (!s_watch && (ran || (unsigned int) now - s_lastSent > 50)) {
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
	int Ticking() { return s_ticking; }

	int Hold(void* p_unknown)
	{
		if (s_phase != eRace || s_watch) {
			return 0;
		}
		return HoldPointer(p_unknown);
	}

	// No pause while several machines run one race; once this one runs it alone, the pause menu is the way out.
	int Active() { return s_phase > eOff && s_phase != eFree && !(s_phase == eRace && !s_watch && NumActive() < 2); }
} s_netplay;

struct cRegister {
	cRegister() { gpNetplay = &s_netplay; }
} s_register;
} // namespace
