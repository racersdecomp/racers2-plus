// Rollback experiment (NETWORKING.md "Rollback"): in a race, snapshot the simulation, let the game play n ticks, restore, run the
// same ticks twice more without rendering, and compare. Not a feature.
//
// LR2_ROLLBACK="n=30,every=300,cont=a,set=all,dir=DIR"
//   n      ticks of a window            every  a window starts at each multiple of this many ticks of the race
//   cont   a: go on from the state the normal play reached; c: go on from the re-simulated state
//   set    all: heap and the game units' .data/.bss; heap: the heap only
//   skip   text: leave out the .data/.bss of units whose path contains it (several skip= allowed)
//   dry    1: snapshot and restore only, nothing is run again (a control: does the restore alone leave a trace?)
//   dir    where rollback.log is written
// The ranges of the game units' .data/.bss are read from rollback_ranges.txt beside the exe (tools/rollback.py).
#include "rollback_test.h"

#include "Engine/Core/Net Sim.h"
#include "Engine/Core/Memory.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Windows/Platform Support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

extern sMemBlock* gpHeaders;
extern sMemBlock* gpHeapStart;
extern unsigned int gHeapSize;

namespace {

struct sRange {
	unsigned char* addr;
	unsigned int size;
};

enum { c_maxRanges = 4096, c_records = 12, c_history = 0x4000, c_maxDiffLines = 4000 };

struct sImage {
	unsigned char* heap;
	unsigned char* data;
	unsigned int randSeed;
};

// Recorded input: kept across a restore, so the ticks that are run again read what the first run read.
struct sInput {
	unsigned int frame;
	int count;
	unsigned char* history[c_records];
	unsigned int high[c_records];
	cControlData current[c_records];
};

int s_state = -1; // -1 not read yet, 0 off, 1 waiting for a window, 2 inside one
int s_n = 30, s_every = 300, s_cont = 'a', s_heapOnly = 0, s_dry = 0;
char s_dir[512];
FILE* s_log;
sRange s_ranges[c_maxRanges];
int s_nRanges;
unsigned int s_dataSize;
sImage s_start, s_a, s_b, s_c;
sInput s_input;
unsigned int s_raceTick, s_startTick;
int s_window, s_diffLines;
LARGE_INTEGER s_freq, s_tickStart;

// The C runtime's rand(), which the game's own units do not hold: wrapped at link time (--wrap=rand) with the same
// generator (Microsoft's), so that the seed is part of a snapshot. Each new caller is logged once.
unsigned int s_randSeed = 1;
void* s_randCallers[64];
int s_nRandCallers;

double Us(const LARGE_INTEGER& p_from)
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (now.QuadPart - p_from.QuadPart) * 1000000.0 / s_freq.QuadPart;
}

LARGE_INTEGER Now()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return now;
}

unsigned char* Alloc(unsigned int p_size)
{
	return (unsigned char*) VirtualAlloc(0, p_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

void ReadConfig()
{
	s_state = 0;
	const char* env = getenv("LR2_ROLLBACK");
	if (!env) {
		return;
	}

	char text[1024];
	strncpy(text, env, sizeof(text) - 1);
	text[sizeof(text) - 1] = 0;
	const char* skips[16];
	int nSkips = 0;
	for (char* item = strtok(text, ","); item; item = strtok(0, ",")) {
		char* value = strchr(item, '=');
		if (!value) {
			continue;
		}

		*value++ = 0;
		if (!strcmp(item, "n")) {
			s_n = atoi(value);
		}
		else if (!strcmp(item, "every")) {
			s_every = atoi(value);
		}
		else if (!strcmp(item, "cont")) {
			s_cont = value[0];
		}
		else if (!strcmp(item, "dry")) {
			s_dry = atoi(value);
		}
		else if (!strcmp(item, "set")) {
			s_heapOnly = !strcmp(value, "heap");
		}
		else if (!strcmp(item, "skip") && nSkips < 16) {
			skips[nSkips++] = value;
		}
		else if (!strcmp(item, "dir")) {
			strncpy(s_dir, value, sizeof(s_dir) - 1);
		}
	}

	char path[600];
	snprintf(path, sizeof(path), "%s\\rollback.log", s_dir);
	s_log = fopen(path, "w");
	if (!s_log) {
		return;
	}

	DWORD len = GetModuleFileNameA(0, path, sizeof(path) - 32);
	while (len && path[len - 1] != '\\') {
		len--;
	}
	strcpy(path + len, "rollback_ranges.txt");
	FILE* ranges = fopen(path, "r");
	if (!ranges) {
		fprintf(s_log, "ERROR no %s\n", path);
		fflush(s_log);
		return;
	}

	unsigned int addr, size;
	char unit[400];
	unsigned int skipped = 0;
	while (s_nRanges < c_maxRanges && fscanf(ranges, "%x %x %399[^\n]", &addr, &size, unit) == 3) {
		int skip = 0;
		for (int i = 0; i < nSkips; i++) {
			skip |= strstr(unit, skips[i]) != 0;
		}

		if (skip) {
			skipped += size;
		}
		else if (!s_heapOnly) {
			s_ranges[s_nRanges].addr = (unsigned char*) addr;
			s_ranges[s_nRanges].size = size;
			s_nRanges++;
			s_dataSize += size;
		}
	}

	fclose(ranges);
	QueryPerformanceFrequency(&s_freq);
	fprintf(s_log, "CONFIG n %d every %d cont %c data %u in %d ranges skipped %u heap %u at %08x\n", s_n, s_every, s_cont,
		s_dataSize, s_nRanges, skipped, gHeapSize, (unsigned int) gpHeapStart);
	sImage* images[4] = {&s_start, &s_a, &s_b, &s_c};
	for (int i = 0; i < 4; i++) {
		images[i]->heap = Alloc(gHeapSize);
		images[i]->data = Alloc(s_dataSize + 1);
	}

	for (int r = 0; r < c_records; r++) {
		s_input.history[r] = Alloc(c_history * sizeof(cControlData));
	}

	s_state = 1;
}

void Save(sImage& p_image)
{
	memcpy(p_image.heap, gpHeapStart, gHeapSize);
	p_image.randSeed = s_randSeed;
	unsigned char* to = p_image.data;
	for (int i = 0; i < s_nRanges; i++) {
		memcpy(to, s_ranges[i].addr, s_ranges[i].size);
		to += s_ranges[i].size;
	}
}

void Load(const sImage& p_image)
{
	memcpy(gpHeapStart, p_image.heap, gHeapSize);
	s_randSeed = p_image.randSeed;
	const unsigned char* from = p_image.data;
	for (int i = 0; i < s_nRanges; i++) {
		memcpy(s_ranges[i].addr, from, s_ranges[i].size);
		from += s_ranges[i].size;
	}
}

void SaveInput()
{
	s_input.frame = gpControlInterface->m_Frame;
	s_input.count = gpControlInterface->m_numRecords;
	for (int i = 0; i < s_input.count; i++) {
		cController* record = gpControlInterface->m_Records[i];
		if (record->pData) { // a record that is only read live has none
			memcpy(s_input.history[i], record->pData, c_history * sizeof(cControlData));
		}
		s_input.high[i] = record->m_HighInputFrame;
		s_input.current[i] = record->CurrentData;
	}
}

void LoadInput()
{
	gpControlInterface->m_Frame = s_input.frame;
	for (int i = 0; i < s_input.count && i < gpControlInterface->m_numRecords; i++) {
		cController* record = gpControlInterface->m_Records[i];
		if (record->pData) {
			memcpy(record->pData, s_input.history[i], c_history * sizeof(cControlData));
		}
		record->m_HighInputFrame = s_input.high[i];
		record->CurrentData = s_input.current[i];
	}
}

// Allocated bytes of the heap, what a snapshot that skips free blocks would copy; and the time of that copy.
void Used(unsigned int& p_bytes, unsigned int& p_blocks, double& p_us)
{
	LARGE_INTEGER t = Now();
	unsigned char* end = (unsigned char*) gpHeapStart + gHeapSize;
	sMemBlock* free = gpHeaders;
	p_bytes = 0;
	p_blocks = 0;
	for (sMemBlock* block = gpHeapStart; (unsigned char*) block < end && block->m_Size; block += block->m_Size) {
		if (block == free) {
			free = free->m_pNext;
			continue;
		}

		unsigned int bytes = block->m_Size * sizeof(sMemBlock);
		memcpy(s_c.heap + ((unsigned char*) block - (unsigned char*) gpHeapStart), block, bytes);
		p_bytes += bytes;
		p_blocks++;
	}

	p_us = Us(t);
}

// How much of the snapshot the ticks since it was taken have changed: 4 KB pages and bytes, heap and .data/.bss.
void Changed(const char* p_what, const unsigned char* p_data)
{
	unsigned int pages = 0, bytes = 0, dataBytes = 0;
	const unsigned char* heap = (const unsigned char*) gpHeapStart;
	for (unsigned int off = 0; off < gHeapSize; off += 4096) {
		unsigned int size = gHeapSize - off < 4096 ? gHeapSize - off : 4096;
		if (memcmp(s_start.heap + off, heap + off, size)) {
			pages++;
			for (unsigned int i = off; i < off + size; i++) {
				bytes += s_start.heap[i] != heap[i];
			}
		}
	}

	for (int r = 0; r < s_nRanges; r++) {
		for (unsigned int k = 0; k < s_ranges[r].size; k++) {
			dataBytes += p_data[k] != s_ranges[r].addr[k];
		}

		p_data += s_ranges[r].size;
	}

	fprintf(s_log, "CHANGED %s pages %u bytes %u data %u\n", p_what, pages, bytes, dataBytes);
}

// Differences of one stretch of memory. The line names up to 12 differing dword offsets with both values.
void Report(const char* p_pair, char p_region, const unsigned char* p_at, unsigned int p_size, unsigned int p_tag,
	unsigned int p_head, const unsigned char* p_x, const unsigned char* p_y)
{
	unsigned int bytes = 0;
	for (unsigned int i = 0; i < p_size; i++) {
		bytes += p_x[i] != p_y[i];
	}

	if (!bytes || s_diffLines++ >= c_maxDiffLines) {
		return;
	}

	fprintf(s_log, "DIFF %d %s %c %08x %u %08x %08x %u", s_window, p_pair, p_region, (unsigned int) p_at, p_size, p_tag,
		p_head, bytes);
	int shown = 0;
	for (unsigned int k = 0; k + 4 <= p_size && shown < 12; k += 4) {
		if (memcmp(p_x + k, p_y + k, 4)) {
			fprintf(s_log, " %x:%08x:%08x", k, *(const unsigned int*) (p_x + k), *(const unsigned int*) (p_y + k));
			shown++;
		}
	}

	fprintf(s_log, "\n");
}

// Allocated blocks as the first image lays them out, then the .data/.bss ranges.
void Compare(const char* p_pair, const sImage& p_x, const sImage& p_y)
{
	s_diffLines = 0;
	if (memcmp(p_x.heap, p_y.heap, gHeapSize)) {
		// A block is free if the first image's free list has it; the list's head is in .bss, so walk the saved headers
		// and mark free blocks by their links (allocated blocks have both null).
		unsigned int off = 0;
		while (off < gHeapSize) {
			const sMemBlock* block = (const sMemBlock*) (p_x.heap + off);
			unsigned int size = block->m_Size * sizeof(sMemBlock);
			if (!size || size > gHeapSize - off) {
				fprintf(s_log, "DIFF %d %s heapwalk broken at %x\n", s_window, p_pair, off);
				break;
			}

			if (!block->m_pNext && !block->m_pPrev) {
				const unsigned char* at = (const unsigned char*) gpHeapStart + off;
				Report(p_pair, 'h', at + sizeof(sMemBlock), size - sizeof(sMemBlock), block->m_pTag,
					*(const unsigned int*) (block + 1), p_x.heap + off + sizeof(sMemBlock),
					p_y.heap + off + sizeof(sMemBlock));
				Report(p_pair, 'H', at, sizeof(sMemBlock), block->m_pTag, 0, p_x.heap + off, p_y.heap + off);
			}

			off += size;
		}
	}

	unsigned int off = 0;
	for (int i = 0; i < s_nRanges; i++) {
		if (memcmp(p_x.data + off, p_y.data + off, s_ranges[i].size)) {
			Report(p_pair, 'd', s_ranges[i].addr, s_ranges[i].size, 0, 0, p_x.data + off, p_y.data + off);
		}

		off += s_ranges[i].size;
	}

	fprintf(s_log, "SUMMARY %d %s %d\n", s_window, p_pair, s_diffLines);
}

void Tick(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	p_list->DoNetworkStoreRecall(&p_timer->m_Ticks);
	if (cObjectList::PhysicalAndCollidablesValid != 1) {
		p_list->ValidatePhysicalAndCollidables();
	}

	p_list->StoreOldPQ();
	p_list->MoveAllObjects(p_dt);
	p_list->UpdateAllObjects(p_dt);
	if (NetSim()) {
		NetSimSettle();
	}

	p_timer->m_Ticks++;
}

void Resimulate(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt, const char* p_name)
{
	LARGE_INTEGER t = Now();
	if (s_dry) {
		Load(s_a);
		return;
	}
	Load(s_start);
	LoadInput();
	double restore = Us(t);
	fprintf(s_log, "RESIM %d %s restore_us %.0f ticks_us", s_window, p_name, restore);
	for (int i = 0; i < s_n; i++) {
		LARGE_INTEGER tick = Now();
		Tick(p_list, p_timer, p_dt);
		fprintf(s_log, " %.0f", Us(tick));
		if (*p_name == 'c' && i == 0) { // the second re-run is also measured
			fprintf(s_log, "\n");
			Changed("1", s_start.data);
			fprintf(s_log, "RESIM %d c2 restore_us 0 ticks_us", s_window);
		}
	}

	fprintf(s_log, "\n");
	if (*p_name == 'c') {
		Changed("n", s_start.data);
	}

	fflush(s_log);
}

} // namespace

extern "C" int __wrap_rand()
{
	void* caller = __builtin_return_address(0);
	int i = 0;
	while (i < s_nRandCallers && s_randCallers[i] != caller) {
		i++;
	}

	if (i == s_nRandCallers && i < 64 && s_log) {
		s_randCallers[s_nRandCallers++] = caller;
		fprintf(s_log, "RAND %08x\n", (unsigned int) caller);
	}

	s_randSeed = s_randSeed * 214013 + 2531011;
	return (s_randSeed >> 16) & 0x7fff;
}

void RollbackBeforeTick(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt)
{
	if (s_state < 0) {
		ReadConfig();
	}

	if (!s_state) {
		return;
	}

	int racing = gTheGameManager.GameState == tGSRace && gTheGameManager.pRaceManager != 0 &&
		(gTheGameManager.pRaceManager->m_State == tRaceManagerStateRacing ||
			gTheGameManager.pRaceManager->m_State == tRaceManagerStateDemo);
	if (!racing) {
		if (s_state == 2) {
			fprintf(s_log, "ABANDON %d the race ended\n", s_window);
			s_state = 1;
		}
		s_raceTick = 0;
		s_tickStart.QuadPart = 0;
		return;
	}

	if (s_state == 2 && p_timer->m_Ticks - s_startTick >= (unsigned int) s_n) {
		if (p_timer->m_Ticks - s_startTick == (unsigned int) s_n) {
			LARGE_INTEGER t = Now();
			Save(s_a);
			double save = Us(t);
			SaveInput();
			Resimulate(p_list, p_timer, p_dt, "b");
			Save(s_b);
			Resimulate(p_list, p_timer, p_dt, "c");
			Save(s_c);
			Compare("ab", s_a, s_b);
			Compare("bc", s_b, s_c);
			if (s_cont == 'a') {
				Load(s_a);
			}

			unsigned int bytes, blocks;
			double used;
			Used(bytes, blocks, used);
			fprintf(s_log, "SIZE %d save_us %.0f used %u blocks %u used_copy_us %.0f\n", s_window, save, bytes, blocks, used);
			fflush(s_log);
		}
		else {
			fprintf(s_log, "ABANDON %d ticks skipped\n", s_window);
		}

		s_state = 1;
		s_window++;
	}

	if (s_state == 1 && s_raceTick % s_every == 0) {
		LARGE_INTEGER t = Now();
		Save(s_start);
		fprintf(s_log, "START %d racetick %u tick %u save_us %.0f\n", s_window, s_raceTick, p_timer->m_Ticks, Us(t));
		fflush(s_log);
		s_startTick = p_timer->m_Ticks;
		s_state = 2;
	}

	s_raceTick++;
	s_tickStart = Now();
}

void RollbackAfterTick()
{
	if (s_state > 0 && s_tickStart.QuadPart) {
		fprintf(s_log, "TICK %.0f\n", Us(s_tickStart));
	}
}
