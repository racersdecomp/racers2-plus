#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/ClassRegister.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Debug Handling.h"

#include <string.h>

// Unit 0x4bd090 - 0x4bd242. The 2 pi dynamic initialiser from maths.h is at 0x4bd090/0x4bd0a0
// (TWOPI at 0x67a310); the empty one at 0x4bd0b0/0x4bd0c0 is g_objectFactoryList's.

// GLOBAL: LEGORACERS2 0x67a1cc
cObjectFactoryList g_objectFactoryList;

// GLOBAL: LEGORACERS2 0x67a1d0
cObjectFactory* cObjectFactoryList::S_factories[80];

// GLOBAL: LEGORACERS2 0x67a314
unsigned int cObjectFactoryList::S_count;

// FUNCTION: LEGORACERS2 0x4bd0d0
void cObjectFactoryList::Register(cObjectFactory* p_factory)
{
	unsigned int i;

	for (i = 0; i < S_count; i++) {
		if (StrCompareNoCase(p_factory->GetName(), S_factories[i]->GetName()) < 0) { // PORT: stricmp
			break;
		}
	}

	for (unsigned int j = S_count; j > i; j--) {
		S_factories[j] = S_factories[j - 1];
	}

	S_factories[i] = p_factory;
	S_count++;
}

// FUNCTION: LEGORACERS2 0x4bd150
cObjectFactory* cObjectFactoryList::GetClassRegistration(const char* p_name)
{
	unsigned int lo = 0;
	unsigned int hi = S_count - 1;

	do {
		unsigned int mid = (lo + hi) >> 1;
		int cmp = StrCompareNoCase(p_name, S_factories[mid]->GetName()); // PORT: stricmp
		if (cmp < 0) {
			hi = mid - 1;
		}
		else if (cmp != 0) {
			lo = mid + 1;
		}
		else {
			return S_factories[mid];
		}
	} while (lo <= hi);

	return 0;
}

// FUNCTION: LEGORACERS2 0x4bd1b0
cObject* cObjectFactoryList::ObjectFactory(const String24& p_name, int p_a, void* p_desc, int p_fatal)
{
	cObjectFactory* factory = g_objectFactoryList.GetClassRegistration(p_name.Name);
	if (factory) {
		return factory->MakeGameObj(p_a, p_desc);
	}

	if (p_fatal) {
		Fatal("Unknown object class name '%s'", p_name.Name);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4bd200
cObjectFactory::cObjectFactory(const char* p_name)
{
	m_Name = String24(p_name);
	g_objectFactoryList.Register(this);
}

// PS2 cClassRegistration::InsertSpace(char*, unsigned int, char*, unsigned int&, unsigned int), dead-stripped there and
// uncalled here, so /OPT:REF discards it.
// RECONSTRUCTION: the name and the parameter types are PS2's; the body and the parameter names are inferred. It makes
// room inside init data that ConvertInitDataToNewFormat grows (p_size and p_bufferSize as there).
void cObjectFactory::InsertSpace(char* p_at, unsigned int p_numBytes, char* p_buffer, unsigned int& p_size, unsigned int p_bufferSize)
{
	if (p_size + p_numBytes <= p_bufferSize) {
		memmove(p_at + p_numBytes, p_at, p_buffer + p_size - p_at);
		p_size += p_numBytes;
	}
}
