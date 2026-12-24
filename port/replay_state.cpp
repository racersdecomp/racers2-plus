// The game state of one frame for a replay run (platform/Replay.h), read through the classes' members so that 32- and
// 64-bit builds write the same words. The fields are those the harness compares (tools/rtstate.py): game mode, race state,
// the random generators, and per racer its progress and body. tools/port_replay.py names the columns in the same order.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define private public // the state is read, never written
#define protected public
#include "Engine/Core/Random.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Game Code/Foyer/foyer.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Plus Plane.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Race Control.h"
#undef private
#undef protected

#include "platform/Replay.h"

extern cRandom* g_pRandomMade;

namespace
{
void Word(FILE* p_file, const void* p_value)
{
	unsigned int word;
	memcpy(&word, p_value, 4);
	fprintf(p_file, " %x", word);
}

void Words(FILE* p_file, const void* p_value, int p_count)
{
	for (int i = 0; i < p_count; i++) {
		Word(p_file, (const char*) p_value + i * 4);
	}
}

// --- The driver: what hook/hookmain.cpp's autosteer and scripted actions do to the original, through the classes.
// Its decisions are a function of the state at the end of a frame only.

struct sWaypoint {
	float x, z;
};
sWaypoint s_waypoints[2048];
int s_numWaypoints, s_look = 4, s_at = -1, s_backDir;
float s_dead = 0.06f;
unsigned int s_from, s_slow, s_backUntil, s_steerFrames;

struct sAction {
	unsigned int m_at;
	float m_x, m_y, m_z;
	int m_world; // -1 any; for a weapon: its type
	int m_weapon, m_done;
};
sAction s_actions[16];
int s_numActions;

void ReadSteer()
{
	const char* path = getenv("LR2_REPLAY_STEER");
	FILE* file = path ? fopen(path, "r") : 0;
	char line[128];
	while (file && fgets(line, sizeof(line), file)) {
		char a[32], b[32];
		if (sscanf(line, "%31s %31s", a, b) != 2 || a[0] == '#') {
			continue;
		}
		if (!strcmp(a, "look")) {
			s_look = atoi(b);
		}
		else if (!strcmp(a, "dead")) {
			s_dead = atoi(b) / 1000.0f;
		}
		else if (!strcmp(a, "from")) {
			s_from = atoi(b);
		}
		else if (s_numWaypoints < 2048) {
			s_waypoints[s_numWaypoints].x = atoi(a) / 100.0f;
			s_waypoints[s_numWaypoints++].z = atoi(b) / 100.0f;
		}
	}
	if (file) {
		fclose(file);
	}
	else if (path) {
		Replay::Fail("cannot read LR2_REPLAY_STEER");
	}
}

void ReadActions()
{
	const char* path = getenv("LR2_REPLAY_ACTIONS");
	FILE* file = path ? fopen(path, "r") : 0;
	char line[128];
	while (file && s_numActions < 16 && fgets(line, sizeof(line), file)) {
		sAction& a = s_actions[s_numActions];
		int x, y, z, world = -1;
		if (sscanf(line, "teleport %u %d %d %d %d", &a.m_at, &x, &y, &z, &world) >= 4) {
			a.m_x = x / 100.0f;
			a.m_y = y / 100.0f;
			a.m_z = z / 100.0f;
			a.m_world = world;
			s_numActions++;
		}
		else if (sscanf(line, "weapon %u %d", &a.m_at, &a.m_world) == 2) {
			a.m_weapon = 1;
			s_numActions++;
		}
	}
	if (file) {
		fclose(file);
	}
	else if (path) {
		Replay::Fail("cannot read LR2_REPLAY_ACTIONS");
	}
}

void Steer(cRaceManager* p_race)
{
	unsigned int now = Replay::KeyTime(), keys = 0;
	cCheckPointSupervisor* supervisor = p_race ? p_race->m_pCheckPointSupervisor : 0;
	if (s_numWaypoints >= 3 && now >= s_from && gTheGameManager.GameState == 4 && p_race && p_race->m_State == 2 &&
		supervisor && supervisor->m_RacerCount) {
		cMobilePhysics* body = supervisor->m_Racers[0].pObject;
		float px = body->Pos.x, pz = body->Pos.z, vx = body->Vel.x, vz = body->Vel.z;
		s_steerFrames++;
		int best = -1;
		float bestDistance = 0;
		int from = s_at < 0 ? 0 : s_at, n = s_at < 0 ? s_numWaypoints : 40;
		for (int k = 0; k < n; k++) {
			int i = (from + k) % s_numWaypoints;
			float dx = s_waypoints[i].x - px, dz = s_waypoints[i].z - pz, d = dx * dx + dz * dz;
			if (best < 0 || d < bestDistance) {
				best = i;
				bestDistance = d;
			}
		}
		s_at = best;
		const sWaypoint& target = s_waypoints[(best + s_look) % s_numWaypoints];
		float dx = target.x - px, dz = target.z - pz;
		float v2 = vx * vx + vz * vz;
		if (now < s_backUntil) {
			keys = 8 | (s_backDir > 0 ? 4 : 2);
		}
		else {
			if (v2 >= 1.0f) {
				s_slow = 0;
			}
			else if (!s_slow) {
				s_slow = now;
			}
			else if (now - s_slow > 2000 && s_steerFrames > 300) {
				s_backUntil = now + 1500;
				s_backDir = vx * dz - vz * dx > 0 ? -1 : 1;
				s_slow = 0;
			}
			keys = 1;
			if (v2 >= 4.0f) {
				float cross = vx * dz - vz * dx, dot = vx * dx + vz * dz;
				float limit = (s_dead < 0 ? -s_dead : s_dead) * (dot > 0 ? dot : -dot);
				if (dot < 0 || cross > limit || cross < -limit) {
					keys |= cross > 0 ? 2 : 4;
				}
				if (s_dead < 0 && (keys & 6)) {
					keys ^= 6;
				}
			}
		}
	}
	Replay::HoldKeys(keys);
}

void Act(cRaceManager* p_race)
{
	unsigned int now = Replay::KeyTime();
	int mode = gTheGameManager.GameState;
	for (int i = 0; i < s_numActions; i++) {
		sAction& a = s_actions[i];
		if (a.m_done || now < a.m_at) {
			continue;
		}
		if (a.m_weapon) {
			cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
			cLegoRacer* racer = gTheGameManager.RaceData.m_pRacer[0];
			if (mode != 4 || !p_race || (p_race->m_State != 2 && p_race->m_State != 3) || !weapons || !racer) {
				continue;
			}
			if (!weapons->RacerDemandsAWeapon(racer, a.m_world)) {
				a.m_at = now + 1000; // still holds one: the next waits for this one
				return;
			}
			a.m_done = 1;
			continue;
		}
		cFoyerManager* foyer = gTheGameManager.pFoyerManager;
		if (mode != 3 || !foyer || foyer->m_State != 1 || !foyer->m_pRacer ||
			(a.m_world >= 0 && gTheGameManager.RaceData.WorldID != a.m_world)) {
			return;
		}
		Vector pos;
		pos.x = a.m_x;
		pos.y = a.m_y;
		pos.z = a.m_z;
		foyer->m_pRacer->SetPosition(pos, 1);
		a.m_done = 1;
	}
}

// Outside races: the game's choice of world and track, the foyer's state and the player's car in the world and the
// bonus game.
void WritePlayer(FILE* p_file)
{
	const sRaceData& data = gTheGameManager.RaceData;
	int mode = gTheGameManager.GameState;
	cFoyerManager* foyer = gTheGameManager.pFoyerManager;
	int state = mode == 3 && foyer ? (int) foyer->m_State : -1;
	// The foyer keeps its racer's address after deleting it: while a world loads, only the state says that there is none.
	int inFoyer = mode == 3 && foyer && foyer->m_State != tFoyerStateNone;
	cLegoRacer* racer = inFoyer ? foyer->m_pRacer : mode == 6 ? data.m_pRacer[0] : 0;
	cLegoCar* car = racer ? static_cast<cLegoNormalRacer*>(racer)->m_pCar : 0;

	fputs(" P", p_file);
	Word(p_file, &data.RaceType);
	Word(p_file, &data.WorldID);
	Word(p_file, &data.TrackID);
	Word(p_file, &state);
	int done = 0;
	for (int i = 0; i < s_numActions; i++) {
		done += s_actions[i].m_done;
	}
	Word(p_file, &done);
	if (car) {
		cMobilePhysics* body = car;
		Words(p_file, &body->Rot, 4);
		Words(p_file, &body->Pos, 3);
		Words(p_file, &body->Vel, 3);
		Words(p_file, &body->w, 3);
	}
}

// PLUS: LR2_REPLAY_PLANE=<file>: the hidden plane (Plus Plane.h), a line a frame while a world has one: the foyer's state, the
// plane's mode, what PlusPlane::State has of it, and the car's place. tools/planes_test.py.
void WritePlane()
{
	static FILE* s_file;
	static int s_asked;
	if (!s_asked) {
		s_asked = 1;
		const char* path = getenv("LR2_REPLAY_PLANE");
		s_file = path ? fopen(path, "w") : 0;
	}
	float state[8];
	cFoyerManager* foyer = gTheGameManager.pFoyerManager;
	if (!s_file || gTheGameManager.GameState != 3 || !foyer || foyer->m_State == tFoyerStateNone || !foyer->m_pRacer) {
		return;
	}
	int mode = PlusPlane::State(state);
	const Vector& car = *foyer->m_pRacer->GetPosition();
	fprintf(s_file, "%u %d %d", Replay::KeyTime(), (int) foyer->m_State, mode);
	for (int i = 0; i < 8; i++) {
		fprintf(s_file, " %.3f", mode < 0 ? 0.0f : state[i]);
	}
	fprintf(s_file, " %.3f %.3f %.3f\n", car.x, car.y, car.z);
	fflush(s_file);
}

void WriteState(FILE* p_file)
{
	int mode = gTheGameManager.GameState;
	Word(p_file, &mode);

	cRaceManager* race = gTheGameManager.pRaceManager;
	cCheckPointSupervisor* supervisor = race ? race->m_pCheckPointSupervisor : 0;
	int raceState = race ? race->m_State : -1;
	Word(p_file, &raceState);

	cRandom* random = g_pRandomMade;
	if (random) {
		Word(p_file, &random->m_Float0.ran);
		Word(p_file, &random->m_Float1.ran);
		Word(p_file, &random->m_Int0.m_Seed);
		Word(p_file, &random->m_Int1.m_Seed);
	}
	else {
		fputs(" - - - -", p_file);
	}

	int count = supervisor ? supervisor->m_RacerCount : 0;
	Word(p_file, &count);
	for (int i = 0; i < count && i < 8; i++) {
		const cCheckPointObjectInfo& info = supervisor->m_Racers[i];
		Words(p_file, &info.ObjWorldPos, 3);
		Word(p_file, &info.CurrentCPIndex);
		Word(p_file, &info.NearestCPIndex);
		Word(p_file, &info.NearestCPDist);
		Words(p_file, &info.NearestCPDir, 3);
		Word(p_file, &info.NearestCPDirNormalised);
		Word(p_file, &info.Lap);
		Word(p_file, &info.NumLaps);
		Word(p_file, &info.LapLinePos);
		Word(p_file, &info.StateFlags);
		Word(p_file, &info.RacePosition);
		cMobilePhysics* body = info.pObject;
		Words(p_file, &body->Rot, 4);
		Words(p_file, &body->Pos, 3);
		Words(p_file, &body->Vel, 3);
		Words(p_file, &body->w, 3);
	}

	WritePlayer(p_file);
	WritePlane();
	Steer(race);
	Act(race);
}

struct cRegister {
	cRegister()
	{
		ReadSteer();
		ReadActions();
		Replay::SetStateWriter(WriteState);
	}
} s_register;
} // namespace
