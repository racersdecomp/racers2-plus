// The game state of one frame for a replay run (platform/Replay.h), read through the classes' members so that 32- and
// 64-bit builds write the same words. The fields are those the harness compares (tools/rtstate.py): game mode, race state,
// the random generators, and per racer its progress and body. tools/port_replay.py names the columns in the same order.

#include <stdio.h>
#include <string.h>

#define private public // the state is read, never written
#define protected public
#include "Engine/Core/Random.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Physics/Rigid Physics.h"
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
}

struct cRegister {
	cRegister() { Replay::SetStateWriter(WriteState); }
} s_register;
} // namespace
