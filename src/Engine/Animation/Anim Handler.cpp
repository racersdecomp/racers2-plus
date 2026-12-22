#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Animation/Anim Handler.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"

#include <string.h>

// Compilation unit 0x4f63a0 - 0x4f6820. 0x4f63a0 (jmp thunk) / 0x4f63b0: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI (0x6e4e94), from maths.h. Not annotated.

// GLOBAL: LEGORACERS2 0x6e4e98
int cAnimHandler::m_ActiveHandlers;

// GLOBAL: LEGORACERS2 0x6e4e9c
cAnimHandler* cAnimHandler::m_pHandler = 0;

// FUNCTION: LEGORACERS2 0x4f63c0
cAnimHandler* cAnimHandler::GetHandler()
{
	if (!cAnimHandler::m_ActiveHandlers) {
		cAnimHandler::m_pHandler = new cAnimHandler();
		cAnimHandler::m_ActiveHandlers++;
		return cAnimHandler::m_pHandler;
	}

	cAnimHandler::m_ActiveHandlers++;
	return cAnimHandler::m_pHandler;
}

// FUNCTION: LEGORACERS2 0x4f6410
void cAnimHandler::FreeHandler()
{
	if (--cAnimHandler::m_ActiveHandlers == 0) {
		delete cAnimHandler::m_pHandler;
	}
}

// FUNCTION: LEGORACERS2 0x4f6440
cAnimHandler::cAnimHandler()
{
	m_Count = 0;
	for (int i = 0; i < 0x80; i++) {
		m_Entries[i].m_Used = 0;
		m_Entries[i].m_RefCount = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f6490
cAnimHandler::~cAnimHandler()
{
	for (int i = 0x80; i > 0; i--) {
		if (m_Entries[i - 1].m_Used && m_Entries[i - 1].m_RefCount) {
			FreeAnim(i - 1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4f64d0
int cAnimHandler::SetupAnimation(char* p_path, String24* p_name, int p_load)
{
	int i;
	sAnimLoaderEntry* entry = m_Entries;
	for (i = 0; i < 0x80; i++, entry++) {
		if (entry->m_Used && !strcmp(p_path, entry->m_Path) && *p_name == entry->m_Name) {
			if (p_load) {
				ActivateAnim(i);
			}
			return i;
		}
	}

	entry = m_Entries;
	for (i = 0; i < 0x80; i++, entry++) {
		if (!entry->m_Used) {
			goto found;
		}
	}

	return -1;

found:
	entry->m_Name = *p_name;
	strcpy(entry->m_Path, p_path);
	entry->m_Used = 1;
	entry->m_RefCount = 0;

	if (p_load) {
		ActivateAnim(i);
	}

	m_Count++;
	return i;
}

// FUNCTION: LEGORACERS2 0x4f6610
void cAnimHandler::ActivateAnim(int p_index)
{
	sAnimLoaderEntry* entry = &m_Entries[p_index];
	if (entry->m_RefCount) {
		entry->m_RefCount++;
		return;
	}

	entry->m_RefCount = 1;

	char fileName[0x100];
	strcpy(fileName, entry->m_Path);
	strcpy(fileName + strlen(fileName), entry->m_Name.Name);
	strcpy(fileName + strlen(fileName), ".bsa");

	cFile file(fileName, tFileRead, 0);
	int size = file.Size();

	sAnmHeader* header = (sAnmHeader*) cMemorySystem::GetMemorySys()->GetMemoryHigh(0x20, "ANM Header");
	entry->m_pData = cMemorySystem::GetMemorySys()->GetMemory(size - 0x20, "ANM Body");
	file.Read(header, 0x20, 1);
	file.Read(entry->m_pData, size - 0x20, 1);

	entry->m_numFrames = header->m_numFrames;
	entry->m_Flags = header->m_Flags;
	int tracks = header->m_numBones;
	entry->m_numBones = tracks;
	float rate = header->m_FrameRate;
	entry->m_FrameRate = rate;
	float headerValue = header->m_HeaderValue;
	entry->m_HeaderValue = headerValue;
	entry->m_Length = (float) entry->m_numFrames;
	entry->m_FrameSize = entry->m_numBones * 16 + 0x18;
	entry->m_FrameTime = 1.0f / entry->m_FrameRate;
	entry->m_Duration = entry->m_FrameTime * entry->m_Length;

	cMemorySystem::GetMemorySys()->FreeMemory(header);
}

// FUNCTION: LEGORACERS2 0x4f67e0
void cAnimHandler::FreeAnim(int p_index)
{
	sAnimLoaderEntry* entry = &m_Entries[p_index];
	if (--entry->m_RefCount == 0) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(entry->m_pData);
	}
}
