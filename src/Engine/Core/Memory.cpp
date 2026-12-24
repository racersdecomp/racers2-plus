#include "Engine/Core/Memory.h"
#include "Engine/Windows/Platform Support.h"
#include "Game Code/Load World.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Debug Handling.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Engine/Render/Limits.h" // PLUS

// Free list, sorted by address.
// GLOBAL: LEGORACERS2 0x578c58
sMemBlock* gpHeaders;

// GLOBAL: LEGORACERS2 0x578c5c
sMemBlock* gpHighHeaders;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x578c64
sMemBlock* gpHeapStart;

// GLOBAL: LEGORACERS2 0x578c68
unsigned int gHeapSize;

// Next-fit search position in the free list.
// GLOBAL: LEGORACERS2 0x578c98
sMemBlock* gpCurr;

// GLOBAL: LEGORACERS2 0x578c9c
int cMemorySystem::MemorySystemOK = 0;

// PORT: for the address sanitizer (tools/port_asan.py) every block is the C runtime's, whatever the sound code asks for.
#ifdef LR2_ASAN
#define USE_CRT 1
#else
#define USE_CRT m_UseCrt
#endif

// PLUS: netplay: every block starts zeroed, so that a member read before it is written reads the same on both sides.
int g_netZeroHeap = 0;
int g_netSim = 0; // PLUS: Net Sim.h

// FUNCTION: LEGORACERS2 0x4a3ed0
cMemorySystem* cMemorySystem::GetMemorySys()
{
	static cMemorySystem* pMemSys = 0;

	if (pMemSys)
		return pMemSys;

	// PORT: the constructor calls GetApp(), which can come back here (LoadConfigFile reads LR2.cfg through cFileCat).
	// Build the application first, so that the heap is built once, inside it: VC6 sets the guard before the
	// constructor, clang after it.
	cApplication::GetApp();
	if (pMemSys)
		return pMemSys;

	static cMemorySystem MemSys;
	pMemSys = &MemSys;
	return pMemSys;
}

// 0x4a3f20: compiler-generated destructor thunk for MemSys, registered with atexit.

// FUNCTION: LEGORACERS2 0x4a3f30
void cMemorySystem::EnterFunction()
{
	if (m_Busy == 1) {
		Fatal("Thread overlap, make this wait till its ok");
	}

	m_Busy = 1;
}

// FUNCTION: LEGORACERS2 0x4a3f60
void cMemorySystem::ExitFunction()
{
	if (m_Busy == 0) {
		Fatal("Exiting function without entering???");
	}

	m_Busy = 0;
}

// STAND-IN, size fitted: PS2 cMemorySystem::ReadAllMemory is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
void cMemorySystem::ReadAllMemory()
{
}

// FUNCTION: LEGORACERS2 0x4a3f80
cMemorySystem::cMemorySystem()
{
	m_EngineShutDown = 0;
	m_Busy = 0;
	m_UseCrt = 0;
	gpCurr = NULL;

	unsigned int size = cApplication::GetApp()->memGetHeapSize();

	m_pHeap = NULL;
	sMemBlock* mem;
	do {
		mem = (sMemBlock*) AllocAligned(size, 16);
		m_pHeap = mem;
		if (!mem) {
			size -= 0x2000;
		}
	} while (!mem);

	gpHeapStart = mem;
	gHeapSize = size;
	m_HeapSize = size;
	m_pHeapStart = m_pHeap;
	m_numFreeBlocks = 1;
	m_pHeapEnd = (char*) m_pHeap + size;
	InternalBlockInit(m_pHeap, m_pHeapEnd, size);

	sMemBlock* block = m_pHeap;
	gpHeaders = block;
	gpHighHeaders = block;
	gpCurr = block;
	block->m_pNext = NULL;
	block->m_pPrev = NULL;
	m_FreeUnits = block->m_Size;

	void* test = InternalMalloc(size - 0x810, 1);
	if (test) {
		InternalFree(test);
		MemorySystemOK = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4a4040
void cMemorySystem::SetEngineShutDown()
{
	m_EngineShutDown = 1;
}

// PORT: a full heap (or one in pieces) gave null, which most callers write to: in a browser address 0 is memory like any other, and
// the program went on with its variables overwritten. The C runtime has room; FreeMemory knows such a block by its address.
// PLUS: it is not in netplay's snapshots: a race that needs it can go apart, where it stopped before.
static void* FromCrt(size_t p_size, const char* p_tag)
{
	static int s_said = 0;
	if (s_said < 8) {
		s_said++;
		fprintf(stderr, "the game's heap has no %u bytes in one piece (%s): from the C runtime\n", (unsigned int) p_size, p_tag ? p_tag : "");
	}
	return malloc(p_size);
}

// FUNCTION: LEGORACERS2 0x4a4050
void* cMemorySystem::GetMemory(size_t p_size, char* p_tag)
{
	if (USE_CRT) {
		return malloc(p_size);
	}

	EnterFunction();

	size_t size = (p_size + 15) & ~15;
	void* ptr = InternalMalloc(size, 1);

	if (cApplication::GetApp()->IsEditor()) {
		if (!ptr) {
			Fatal("Out of memory");
		}
	}

	if (!ptr) {
		MyPrintf("Out of memory mallocing:%d bytes", size);
		ptr = FromCrt(size, p_tag); // PORT
	}
	if (ptr && g_netZeroHeap) {
		memset(ptr, 0, size); // PLUS
	}
	else if (ptr && Limits::HeapFill() >= 0) {
		memset(ptr, Limits::HeapFill(), size); // PLUS: tests
	}

	ExitFunction();
#ifdef LR2_ROLLBACK_TEST
	if (ptr >= (void*) m_pHeap && ptr < (void*) m_pHeapEnd) { // PORT: rollback experiment: who allocated the block, in the header's unused word
		((sMemBlock*) ptr - 1)->m_pTag = (int) __builtin_return_address(0);
	}
#endif
	return ptr;
}

// FUNCTION: LEGORACERS2 0x4a40d0
void* cMemorySystem::GetMemoryHigh(size_t p_size, char* p_tag)
{
	if (USE_CRT) {
		return malloc(p_size);
	}

	EnterFunction();

	size_t size = (p_size + 15) & ~15;
	void* ptr = InternalMalloc(size, 0);

	if (cApplication::GetApp()->IsEditor()) {
		if (!ptr) {
			Fatal("Out of memory");
		}
	}

	if (!ptr) {
		MyPrintf("Out of memory mallocing:%d bytes", size);
		ptr = FromCrt(size, p_tag); // PORT
	}
	if (ptr && g_netZeroHeap) {
		memset(ptr, 0, size); // PLUS
	}
	else if (ptr && Limits::HeapFill() >= 0) {
		memset(ptr, Limits::HeapFill(), size); // PLUS: tests
	}

	ExitFunction();
	return ptr;
}

// FUNCTION: LEGORACERS2 0x4a4150
void cMemorySystem::FreeMemory(void* p_ptr)
{
	// PORT: a block goes back to the heap it came from, whatever m_UseCrt says now (movies and sound set it for a while): the
	// device of a pad plugged in later is malloc's, and so is what found no place (FromCrt)
	if ((char*) p_ptr < (char*) m_pHeap || (char*) p_ptr >= m_pHeapEnd) {
		free(p_ptr);
		return;
	}

	SubFrame::Forget(p_ptr, ((sMemBlock*) p_ptr - 1)->m_Size * sizeof(sMemBlock)); // PLUS
	EnterFunction();
	InternalFree(p_ptr);
	ExitFunction();
}

#ifndef LR2_ASAN // PORT: the sanitizer has its own
// FUNCTION: LEGORACERS2 0x4a4190
void* operator new(size_t p_size)
{
#ifdef LR2_ROLLBACK_TEST
	void* ptr = cMemorySystem::GetMemorySys()->GetMemory(p_size, "Memory for New");
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	if (ptr >= (void*) mm->m_pHeap && ptr < (void*) mm->m_pHeapEnd) { // PORT: rollback experiment
		((sMemBlock*) ptr - 1)->m_pTag = (int) __builtin_return_address(0);
	}
	return ptr;
#else
	return cMemorySystem::GetMemorySys()->GetMemory(p_size, "Memory for New");
#endif
}

// FUNCTION: LEGORACERS2 0x4a41b0
void operator delete(void* p_ptr)
{
	cMemorySystem::GetMemorySys()->FreeMemory(p_ptr);
}
#ifdef __EMSCRIPTEN__ // PORT: names of their own (web_compat.h), so the library's arrays do not lead to the two above
void* operator new[](size_t p_size) { return operator new(p_size); }
void operator delete[](void* p_ptr) noexcept { operator delete(p_ptr); }
#endif
#endif

// FUNCTION: LEGORACERS2 0x4a41d0
void* cMemorySystem::InternalMalloc(unsigned int p_size, unsigned int p_front)
{
	unsigned int units = (p_size + sizeof(sMemBlock) - 1) / sizeof(sMemBlock) + 1; // PORT: was >> 4
	sMemBlock* block;

	if (p_front) {
		block = FindBestBlock(&gpCurr, units);
	}
	else {
		block = FindBestBlockHigh(&gpHighHeaders, units);
	}

	if (!block) {
		return NULL;
	}

	unsigned int blockSize = block->m_Size;
	unsigned int remain = blockSize - units;

	if (remain <= 1) {
		// Use the whole block.
		if (p_front) {
			gpCurr = gpCurr->m_pNext;
			if (!gpCurr) {
				gpCurr = gpHeaders;
			}
		}
		else {
			InternalFixgpCurr();
		}

		if (block->m_pPrev) {
			block->m_pPrev->m_pNext = block->m_pNext;
		}
		else {
			gpHeaders = block->m_pNext;
		}

		if (block->m_pNext) {
			block->m_pNext->m_pPrev = block->m_pPrev;
		}
		else {
			gpHighHeaders = block->m_pPrev;
		}

		block->m_pNext = NULL;
		block->m_pPrev = NULL;

		if (block == gpCurr) {
			InternalFixgpCurr();
		}

		m_numFreeBlocks--;
		m_FreeUnits -= blockSize;
		return block + 1;
	}

	sMemBlock* alloc;

	if (p_front) {
		// Take the front of the block, the rest stays in the free list.
		alloc = block;
		block += units;
		block->m_Size = alloc->m_Size - units;
		block->m_pNext = alloc->m_pNext;
		block->m_pPrev = alloc->m_pPrev;
		alloc->m_Size = units;
		alloc->m_pNext = NULL;
		alloc->m_pPrev = NULL;

		if (!block->m_pPrev) {
			gpHeaders = block;
		}
		else {
			block->m_pPrev->m_pNext = block;
		}

		if (block->m_pNext) {
			block->m_pNext->m_pPrev = block;
		}
		else {
			gpHighHeaders = block;
		}

		gpCurr = block;
		gpCurr = gpCurr->m_pNext;
		if (!gpCurr) {
			gpCurr = gpHeaders;
		}
	}
	else {
		// Take the end of the block.
		alloc = block + remain;
		block->m_Size = remain;
		alloc->m_Size = units;
		alloc->m_pNext = NULL;
		alloc->m_pPrev = NULL;
	}

	m_FreeUnits -= units;
	return alloc + 1;
}

// STAND-IN, size fitted: PS2 cMemorySystem::ShrinkBlock is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (96 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cMemorySystem::ShrinkBlock(void* p_ptr, unsigned int p_size)
{
	volatile int fill;

	fill++; fill++; fill++; fill++;

	if (USE_CRT) {
		return;
	}

	EnterFunction();
	InternalShrinkBlock(p_ptr, p_size, 0);
	ExitFunction();
}

// STAND-IN, size fitted: PS2 cMemorySystem::ShrinkBlockHigh is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cMemorySystem::ShrinkBlockHigh(void* p_ptr, unsigned int p_size)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4a4350
void cMemorySystem::InternalFree(void* p_ptr)
{
	sMemBlock* block = (sMemBlock*) p_ptr - 1;
	sMemBlock* prev = gpHeaders;
	sMemBlock* next = prev->m_pNext;
	sMemBlock** link = &gpHeaders;

	m_FreeUnits += block->m_Size;

	while (1) {
		if (block >= next && next) {
			link = &prev->m_pNext;
			prev = prev->m_pNext;
			next = prev->m_pNext;
		}
		else {
			break;
		}
	}

	if (block > prev) {
		block->m_pPrev = prev;
		block->m_pNext = next;
		prev->m_pNext = block;

		if (next) {
			next->m_pPrev = block;
		}
		else {
			gpHighHeaders = block;
		}
	}
	else {
		block->m_pPrev = prev->m_pPrev;
		block->m_pNext = prev;
		*link = block;
		prev->m_pPrev = block;
	}

	m_numFreeBlocks++;

	sMemBlock* prevEnd = prev + prev->m_Size;
	sMemBlock* blockEnd = block + block->m_Size;

	if (prevEnd == block) {
		if (blockEnd == next) {
			prev->m_pNext = next->m_pNext;
			if (next->m_pNext) {
				next->m_pNext->m_pPrev = prev;
			}

			prev->m_Size += next->m_Size + block->m_Size;
			m_numFreeBlocks -= 2;
			if (!prev->m_pNext) {
				gpHighHeaders = prev;
				InternalFixgpCurr();
				return;
			}
		}
		else {
			prev->m_pNext = block->m_pNext;
			if (block->m_pNext) {
				block->m_pNext->m_pPrev = prev;
			}

			prev->m_Size += block->m_Size;
			m_numFreeBlocks--;
			if (!prev->m_pNext) {
				gpHighHeaders = prev;
				InternalFixgpCurr();
				return;
			}
		}
	}
	else if (blockEnd == next) {
		block->m_pNext = next->m_pNext;
		if (next->m_pNext) {
			next->m_pNext->m_pPrev = block;
		}
		else {
			gpHighHeaders = block;
		}

		block->m_Size += next->m_Size;
		m_numFreeBlocks--;
	}
	else if (blockEnd == prev) {
		block->m_pNext = prev->m_pNext;
		if (prev->m_pNext) {
			prev->m_pNext->m_pPrev = block;
		}
		else {
			gpHighHeaders = block;
		}

		block->m_Size += prev->m_Size;
		m_numFreeBlocks--;
	}

	InternalFixgpCurr();
}

// FUNCTION: LEGORACERS2 0x4a4480
void cMemorySystem::InternalFixgpCurr()
{
	sMemBlock* block = gpHeaders;
	sMemBlock* last;

	do {
		if (block->m_pNext) {
			if (gpCurr >= block && gpCurr < block->m_pNext) {
				gpCurr = block;
				return;
			}
		}
		else if (block >= gpCurr) {
			gpCurr = block;
			return;
		}

		last = block;
		block = block->m_pNext;
	} while (block);

	gpCurr = last;
}

// FUNCTION: LEGORACERS2 0x4a44c0
sMemBlock* cMemorySystem::FindBestBlock(sMemBlock** p_start, unsigned int p_units)
{
	sMemBlock* block = *p_start;

	do {
		if (block->m_Size < p_units) {
			block = block->m_pNext;
			if (!block) {
				block = gpHeaders;
			}
		}
		else {
			return block;
		}
	} while (block != *p_start);

	return NULL;
}

// STAND-IN, size fitted: PS2 cMemorySystem::InternalShrinkBlock is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (208 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cMemorySystem::InternalShrinkBlock(void* p_ptr, unsigned int p_size, unsigned int p_high)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++;

	sMemBlock* block = (sMemBlock*) p_ptr - 1;
	unsigned int units = (p_size + sizeof(sMemBlock) - 1) / sizeof(sMemBlock) + 1;

	if (units + 1 >= block->m_Size) {
		return;
	}

	sMemBlock* rest = block + units;
	if (p_high) {
		rest = block;
		block += block->m_Size - units;
		block->m_Size = units;
		rest->m_Size -= units;
	}
	else {
		rest->m_Size = block->m_Size - units;
		block->m_Size = units;
	}

	InternalFree(rest + 1);
}

// FUNCTION: LEGORACERS2 0x4a44f0
sMemBlock* cMemorySystem::FindBestBlockHigh(sMemBlock** p_start, unsigned int p_units)
{
	sMemBlock* block = *p_start;

	do {
		if (block->m_Size < p_units) {
			block = block->m_pPrev;
		}
		else {
			break;
		}
	} while (block);

	return block;
}

// FUNCTION: LEGORACERS2 0x4a4510
void cMemorySystem::InternalBlockInit(sMemBlock* p_block, void* p_end, unsigned int p_size)
{
	p_block->m_Size = p_size / sizeof(sMemBlock); // PORT: was >> 4
	p_block->m_pNext = NULL;
	p_block->m_pPrev = NULL;
}

// Walks the heap forwards and backwards twice, touching every byte. The original body tested
// each byte with both arms advancing the pointer: that keeps the pointer increments in the
// counted loops (a plain p++ is folded to a closed form), and the test itself is merged away.
// FUNCTION: LEGORACERS2 0x4a4530
int cMemorySystem::FreeSpaceRemaining()
{
	char* p;

	for (int pass = 0; pass < 2; pass++) {
		p = (char*) m_pHeap + 1;
		for (unsigned int i = 1; i < m_HeapSize; i++) {
			if (*p) {
				p++;
			}
			else {
				p++;
			}
		}

		p = m_pHeapEnd - 1;
		for (unsigned int j = 1; j < m_HeapSize; j++) {
			if (*p) {
				p--;
			}
			else {
				p--;
			}
		}
	}

	return (int) (intptr_t) p; // PORT
}

// Makes this list a copy of p_other with storage of its own. Nothing calls it, so the link drops the
// code; its allocation tag stays in this unit's pooled strings.
void cSimpleList::CopyElements(const cSimpleList& p_other)
{
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	if (m_data != 0) {
		mm->FreeMemory(m_data);
	}

	m_elemSize = p_other.m_elemSize;
	m_count = p_other.m_count;
	m_capacity = p_other.m_capacity;
	m_data = (char*) mm->GetMemory(m_elemSize * m_capacity, "Elements in a cSimpleList");

	int bytes = m_elemSize * m_count;
	for (int i = 0; i < bytes; i++) {
		m_data[i] = p_other.m_data[i];
	}
}
