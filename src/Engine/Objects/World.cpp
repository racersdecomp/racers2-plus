// Unit 0x4e6390 - 0x4e64c0, between D3D Render States.cpp and Layers.cpp: the object-file loader of the world
// base class. Like every includer of maths.h it starts with the 2 pi initialiser 0x4e6390 / 0x4e63a0
// (compiler-generated, not annotated), reading this unit's pi 0x536bd0 and writing its 2 pi copy 0x67dd14. Its one
// string ("Load Temp Buffer ...", 0x54aed4) is followed in .data by Layers.cpp's pRegisterLayerManager.

#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Layers.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/ClassRegister.h"

#include <string.h>

// match-only GUARD-PAD (rules D35, D37): 1 unused class-static declaration moves the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00;
};

// FUNCTION: LEGORACERS2 0x4e63b0
void cWorld::InitialiseObject()
{
	int size;
	int header0;
	int header1;

	cObject::InitialiseObject();

	cFile file(FileName.Name, tFileRead, 0);

	file.Read(&header0, 4, 1);
	file.Read(&header1, 4, 1);

	sObjectRecordHeader header;
	while (file.Read(&header, 0x20, 0)) {
		file.Read(&size, 4, 1);

		// UNSURE-TYPE: not sObjectDesc* (its .bss key would sort after the unit's 2 pi constant)
		static void* pTempBuffer = cMemorySystem::GetMemorySys()->GetMemory(
			0x20000,
			"Load Temp Buffer this memory can be reclaimed with double ended memory system"
		);

		file.Read(pTempBuffer, size, 1);

		if ((unsigned char) ((sObjectDesc*) pTempBuffer)->State.LayerNumber != 0xff) {
			g_objectFactoryList.ObjectFactory(header.m_Name, size, pTempBuffer, 1);
		}
	}
}
