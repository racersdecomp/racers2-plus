#ifndef MEMMANAGER_H
#define MEMMANAGER_H

#include <stddef.h>

// Header of a heap block. Sizes are counted in 16-byte units and include the header.
// The free list is kept sorted by address.
struct sMemBlock {
	sMemBlock* m_pNext;    // 0x00
	sMemBlock* m_pPrev;    // 0x04
	unsigned int m_Size;  // 0x08
	int m_unk0x0c;        // 0x0c
#ifdef _WIN64 // PORT: the heap counts in blocks of sizeof(sMemBlock): 32 bytes keeps the payload 16-byte aligned
	char m_pad[8];
#endif
};

// size 0x24
class cMemorySystem {
public:
	cMemorySystem();
	~cMemorySystem() {}

	static cMemorySystem* GetMemorySys();
	void EnterFunction();
	void ExitFunction();
	void SetEngineShutDown();
	void* GetMemory(size_t p_size, char* p_tag);
	void* GetMemoryHigh(size_t p_size, char* p_tag);
	void FreeMemory(void* p_ptr);
	void* InternalMalloc(unsigned int p_size, unsigned int p_front);
	void InternalFree(void* p_ptr);
	void InternalFixgpCurr();
	sMemBlock* FindBestBlock(sMemBlock** p_start, unsigned int p_units);
	sMemBlock* FindBestBlockHigh(sMemBlock** p_start, unsigned int p_units);
	void InitBlock(sMemBlock* p_block, void* p_end, unsigned int p_size);
	int FreeSpaceRemaining();

	// Set by the constructor when the whole heap could be allocated in one block.
	static int MemorySystemOK;

	sMemBlock* m_pHeap;          // 0x00
	char* m_pHeapEnd;            // 0x04
	sMemBlock* m_pHeapStart;     // 0x08
	int m_EngineShutDown;              // 0x0c
	unsigned int m_HeapSize;    // 0x10
	unsigned int m_FreeUnits;   // 0x14
	int m_numFreeBlocks;        // 0x18
	volatile int m_Busy;        // 0x1c
	int m_UseCrt;               // 0x20
	void ShrinkBlock(void* p_ptr, unsigned int p_size); // PS2, dead-stripped; STAND-IN body
	void InternalShrinkBlock(void* p_ptr, unsigned int p_size, unsigned int p_high); // PS2, dead-stripped; STAND-IN body
	void ShrinkBlockHigh(void* p_ptr, unsigned int p_size); // PS2, dead-stripped; STAND-IN body
	void InternalBlockInit(unsigned char*, unsigned char*, unsigned int); // PS2 name and parameter types of InitBlock (0x4a4510)
	void ReadAllMemory(); // PS2 (empty there); STAND-IN body
};

// Growable list of fixed-size elements (the renderer's shadow terrain list holds 4-byte pointers).
// Element storage comes from the memory system, tagged "Elements in a cSimpleList".
// SIZE 0x10
class cSimpleList {
public:
	cSimpleList() : m_data(0), m_elemSize(4), m_count(0), m_capacity(0) {}
	~cSimpleList()
	{
		if (m_data != 0) {
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_data);
			m_data = 0;
		}
	}

	// Allocates room for p_maxElements elements. UNSURE-NAME
	void Initialise(int p_maxElements); // inline, Renderer.cpp
	void CopyElements(const cSimpleList& p_other); // PS2 name; nothing calls it

	char* m_data;   // 0x00
	int m_elemSize; // 0x04
	int m_count;    // 0x08
	int m_capacity; // 0x0c
};

#endif
