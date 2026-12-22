#ifndef FILECAT_H
#define FILECAT_H

#include "Engine/Core/File Support.h"
#include "Engine/Core/Misc.h"

// FILELIST.INF record
struct sFileEntry : public sFileName {
	int m_Offset; // 0x80 - offset into GAMEDATA.DAT
	int m_Size;   // 0x84
};

// File catalogue: FILELIST.INF index over GAMEDATA.DAT.
class cFileCat {
public:
	cFileCat();

	static cFileCat* GetFileCat(); // GetMemorySys

	void Initialise(int p_force);
	void RegisterFileForReading(const char* p_name, cFile* p_file);
	int OpenReleaseFile(const char* p_name, int& p_found, cFile* p_file);
	int ReadData(cFile* p_file, void* p_buf, int p_size, int p_flag);
	void CloseFile(cFile* p_file);
	int GetFileSize(cFile* p_file);
	int FileExists(const char* p_name);
	int SeekCurrent(cFile* p_file, int p_delta);
	void SetFlags(unsigned int p_mask, int p_set); // PS2 name

	int m_Mode;                 // 0x00
	const char* m_pDataName;     // 0x04
	const char* m_pListName;     // 0x08
	const char* m_pCompressName; // 0x0c
	int m_CatHandle;              // 0x10 UNSURE-NAME
	int m_DataSize;             // 0x14
	sFileName* m_pUniqueNames;   // 0x18
	int m_numUniqueNames;       // 0x1c
	sFileEntry* m_pEntries;      // 0x20
	int m_numEntries;           // 0x24
	int m_LastIndex;            // 0x28
	cFile m_DataFile;           // 0x2c
	int m_DataPos;              // 0x44
	unsigned int m_Flags;       // 0x48
	void AddFileToConcatBuild(const char*, int); // PS2 (no PC body; return type assumed)
	void ConvertMipToNomip(char*); // PS2, dead-stripped; STAND-IN body
	void ConvertNomipToMip(char*); // PS2, dead-stripped; STAND-IN body
	int IsMipFile(char*); // PS2, dead-stripped; STAND-IN body
	int IsNomipFile(char*); // PS2, dead-stripped; STAND-IN body
	void ReadFlags(); // PS2, dead-stripped; STAND-IN body
	void RemoveFileFromConcatBuild(const char*); // PS2 (no PC body; return type assumed)
	void StartANewConcatBuild(); // PS2 (no PC body; return type assumed)
};

extern const char* gCompressInfName; // "Compress.Inf"

#endif // FILECAT_H
