#include "port/plus_text.h"
#include "Engine/Core/Localisation Strings.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/maths.h"

#include <stdio.h>
#include <string.h>

// LIBRARY: LEGORACERS2 0x519f9f
// _sprintf

// 0x4b7530 / 0x4b7540: dynamic initialiser of this unit's copy of TWOPI (0x679d28, maths.h).

// FUNCTION: LEGORACERS2 0x4b7550
cLocalisationStringsManager::cLocalisationStringsManager()
	: m_pFileExtensions(NULL), m_NumFiles(0)
{
	m_MaxFileSize = 0;
	m_pBufferSpace = NULL;
	m_NumStrings = 0;
	m_pOffsets = NULL;
	m_Strings = NULL;
	m_pOrderLookupTable = NULL;

	String24 notAString("Not A String");
	char* src = notAString.Name;
	wchar_t* dst = m_NotAString;
	char c;
	do {
		c = *src;
		*dst++ = c;
		src++;
	} while (c);
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cLocalisationStringsManager::~cLocalisationStringsManager()
{
}

// FUNCTION: LEGORACERS2 0x4b75c0
void cLocalisationStringsManager::Initialise(const sFileName& p_name, const char* p_extensions, int p_numLanguages)
{
	m_FileName = p_name;
	m_NumFiles = p_numLanguages;
	m_pFileExtensions = (char(*)[4]) cMemorySystem::GetMemorySys()->GetMemory(
		p_numLanguages * 4,
		"Localisation - File extension array space"
	);

	int i;
	const char* src = p_extensions;
	char* dst = (char*) m_pFileExtensions;
	for (i = 0; i < p_numLanguages; i++) {
		strcpy(dst, src);
		src += 4;
		dst += 4;
	}

	m_MaxFileSize = 0;
	for (i = 0; i < p_numLanguages; i++) {
		SetFileExtension(i);
		cFile file(m_FileName.Name, tFileRead, NULL);
		int size = file.Size();
		if (size > m_MaxFileSize) {
			m_MaxFileSize = size;
		}
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	// PORT: whole dwords: LoadLocalisationFile copies the file by dwords (up to 3 bytes over; FIXES.md)
	m_pBufferSpace = (int*) mm->GetMemory((m_MaxFileSize + 3) & ~3, "Localisation strings buffer");

	SetFileExtension(0);
	cFile file(m_FileName.Name, tFileRead, NULL);
	int offset;
	file.Read(&offset, 4, 1);
	offset = offset * 4 + 8;
	file.Read(m_pBufferSpace, offset + 4, 1);
	file.CloseFile();

	int count = *(int*) ((char*) m_pBufferSpace + offset);
	m_pOrderLookupTable = (sLocalisationLookup*) cMemorySystem::GetMemorySys()->GetMemory(
		count * sizeof(sLocalisationLookup), // PORT: not the original's 8, for 64-bit
		"Localisation strings order lookup"
	);
}

// FUNCTION: LEGORACERS2 0x4b7740
void cLocalisationStringsManager::Destroy()
{
	if (m_pOrderLookupTable) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pOrderLookupTable);
		m_pOrderLookupTable = NULL;
	}

	if (m_pBufferSpace) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pBufferSpace);
		m_pBufferSpace = NULL;
	}

	if (m_pFileExtensions) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pFileExtensions);
		m_pFileExtensions = NULL;
	}

	m_NumFiles = 0;
	m_NumStrings = 0;
}

// FUNCTION: LEGORACERS2 0x4b77b0
void cLocalisationStringsManager::LoadLocalisationFile(int p_language, void* p_data, int p_recordSize)
{
	m_StringLookupEntrySize = p_recordSize;

	if (p_data) {
		int* src = (int*) p_data;
		int* dst = m_pBufferSpace;
		int i = 0;
		while (i < (m_MaxFileSize + 3) >> 2) {
			i++;
			*dst = *src;
			src++;
			dst++;
		}
	}
	else {
		SetFileExtension(p_language);
		cFile file(m_FileName.Name, tFileRead, NULL);
		int size = file.Size();
		file.Read(m_pBufferSpace, size, 1);
		file.CloseFile();
	}

	int* p = m_pBufferSpace;
	p += *p + 3;
	m_NumStrings = *p++;
	m_pOffsets = (char*) p;

	for (int i = 0; i < m_NumStrings; i++) {
		p = (int*) ((char*) p + m_StringLookupEntrySize - 4);
		*p -= (m_NumStrings - i) * m_StringLookupEntrySize;
		*p = (*p + m_StringLookupEntrySize - 4) >> 1;
		p++;
	}

	m_Strings = (wchar_t*) p;
	SetUpOrderLookupTable();
}

// FUNCTION: LEGORACERS2 0x4b78c0
int cLocalisationStringsManager::GetString(int p_index, wchar_t*& p_string)
{
	if (p_index >= 0 && p_index < m_NumStrings) {
		p_string = m_Strings + *(int*) (m_pOffsets + m_StringLookupEntrySize * (p_index + 1) - 4);
		return 1;
	}

	if (PlusText::Get(p_index)) { // PLUS
		p_string = (wchar_t*) PlusText::Get(p_index);
		return 1;
	}
	p_string = m_NotAString;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b7910
int cLocalisationStringsManager::GetString(const String24& p_key, wchar_t*& p_string)
{
	int lo = 0;
	int hi = m_NumStrings - 1;
	int index = -1;

	while (index == -1) {
		if (lo > hi) {
			break;
		}

		int mid = ((hi - lo) >> 1) + lo;
		sLocalisationLookup* entry = &m_pOrderLookupTable[mid];
		int cmp = strcmp(p_key.Name, entry->m_pKey);
		if (cmp == 0) {
			index = entry->m_Index;
		}
		else if (cmp < 0) {
			hi = mid - 1;
		}
		else {
			lo = mid + 1;
		}
	}

	return GetString(index, p_string);
}

// FUNCTION: LEGORACERS2 0x4b79c0
void cLocalisationStringsManager::SetFileExtension(int p_language)
{
	char* ext = m_FileName.GetFileExtension();
	if (ext) {
		strcpy(ext, m_pFileExtensions[p_language]);
		return;
	}

	char buffer[12];
	sprintf(buffer, ".%s", m_pFileExtensions[p_language]);
	strcat(m_FileName.Name, buffer);
}

// FUNCTION: LEGORACERS2 0x4b7a60
void cLocalisationStringsManager::SetUpOrderLookupTable()
{
	char* key = m_pOffsets;
	for (int i = 0; i < m_NumStrings; i++, key += m_StringLookupEntrySize) {
		int lo = 0;
		int hi = i;
		while (lo < hi) {
			int mid = ((hi - lo) >> 1) + lo;
			int cmp = strcmp(m_pOrderLookupTable[mid].m_pKey, key);
			if (cmp == 0) {
				lo = mid;
				break;
			}
			else if (cmp < 0) {
				lo = mid + 1;
			}
			else {
				hi = mid;
			}

			if (lo >= hi) {
				break;
			}
		}

		for (int j = i - 1; j >= lo; j--) {
			m_pOrderLookupTable[j + 1] = m_pOrderLookupTable[j];
		}

		m_pOrderLookupTable[lo].m_pKey = key;
		m_pOrderLookupTable[lo].m_Index = i;
	}
}
