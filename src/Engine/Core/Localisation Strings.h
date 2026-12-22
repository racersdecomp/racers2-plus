#ifndef LOCALISATION_H
#define LOCALISATION_H

#include "Engine/Core/Misc.h"

#include <stddef.h>

// Entry of the sorted key lookup table ("Localisation strings order lookup").
// SIZE 0x08
struct sLocalisationLookup {
	const char* m_pKey; // 0x00 points into the record table
	int m_Index;       // 0x04 string index
};

// Localised string table, loaded from one file per language ("Game Data\Text\Lego Strings" with
// the language's extension appended). File layout (all ints little endian):
//   int numChars; int charTable[numChars]; int header0; int header1; int numStrings;
//   records[numStrings] of m_StringLookupEntrySize bytes: key (m_StringLookupEntrySize - 4 chars) + int byte offset;
//   UTF-16 text.
// The record offsets are converted to UTF-16 character indices into m_strings by LoadLocalisationFile.
// SIZE 0xd4
class cLocalisationStringsManager {
public:
	cLocalisationStringsManager();
	~cLocalisationStringsManager();      // empty (FOLDED 0x479030)
	void Initialise(const sFileName& p_name, const char* p_extensions, int p_numLanguages); // Init
	void Destroy();                                                               // Release
	void LoadLocalisationFile(int p_language, void* p_data, int p_recordSize);                  // Load
	int GetString(int p_index, wchar_t*& p_string);                                 // GetString by index
	int GetString(const String24& p_key, wchar_t*& p_string);                           // GetString by key
	void SetFileExtension(int p_language);                                                 // set m_fileName's extension
	void SetUpOrderLookupTable();                                                               // build m_lookup

	char (*m_pFileExtensions)[4];       // 0x00 "Localisation - File extension array space"
	int m_NumFiles;            // 0x04
	sFileName m_FileName;          // 0x08
	int m_MaxFileSize;             // 0x88 largest file over all languages
	int* m_pBufferSpace;           // 0x8c "Localisation strings buffer", the whole file (PS2 m_pBufferSpace)
	int m_NumStrings;              // 0x90
	char* m_pOffsets;               // 0x94
	int m_StringLookupEntrySize;              // 0x98
	wchar_t* m_Strings;            // 0x9c
	wchar_t m_NotAString[0x18];    // 0xa0 "Not A String", returned for bad indices
	sLocalisationLookup* m_pOrderLookupTable; // 0xd0 sorted by key
};

#endif // LOCALISATION_H
