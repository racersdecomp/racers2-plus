#ifndef FILE_H
#define FILE_H

#include <windows.h>

#include "platform/Platform.h"

// cFile access modes. UNSURE-NAME (enumerators)
enum FileAccessType { tFileRead = 0, tFileWrite = 1, tFileAll = 2, tFileAppend = 3 }; // OpenFile dispatches on these

// Values of cFile::UserFunc_GetFileSysMode() (always 3 in the game). From 2 up the compressed data archive is read
// through the chunk cache; 3 is the CD build, which writes no error log and runs the boot CD check. cFileCat also
// tests modes 0 and 1. UNSURE-NAME
enum eFileSysMode { tFileSysModeCompressed = 2, tFileSysModeCD = 3 };

// File handle (0x18 bytes). The open / read methods route through cFileCat (so a file can live inside
// GAMEDATA.DAT); the Internal and raw methods talk to the platform layer (PORT: were Win32 calls).
// SIZE 0x18
class cFile {
public:
	static int UserFunc_GetFileSysMode(); // 0x49ada0 (PS2 cFile::UserFunc_GetFileSysMode)
	cFile()
	{
		m_Handle = 0;
		m_Size = -1;
		m_Offset = 0;
		m_Pos = 0;
		m_CatIndex = -1;
		m_Compressed = 0;
	}

	// 0x4a21b0 - 0x4a2300 (File Support Generic.cpp)
	cFile(const char* p_name, FileAccessType p_mode, int* p_result); // 0x4a21b0
	~cFile();                                              // 0x4a22d0, a jmp to CloseFile

	void OpenFile(const char* p_name, FileAccessType p_mode, int* p_result); // Open
	int Read(void* p_buf, int p_size, int p_flag);
	void CloseFile();
	int Size();
	int SeekCurrent(int p_delta); // relative
	static int FileExists(const char* p_name);                      // Exists

	// 0x4a4570 - 0x4a4b60 (File Support.cpp)
	BOOL OpenFileForReading(const char* p_name);                                     // 0x4a4570
	BOOL OpenFileForWriting(const char* p_name);                                   // 0x4a4620
	BOOL OpenFileForAll(const char* p_name);                                   // 0x4a46a0
	DWORD GetToEndOfFile(); // 0x4a4720, PS2 name (dead there: inlined)
	DWORD Seek(int p_offset);                                              // 0x4a4740
	DWORD InternalSeekCurrent(LONG p_offset);                                      // 0x4a4790
	BOOL OpenFileForAppending(const char* p_name);                                   // 0x4a47b0
	BOOL ReadCompressed(void* p_buf, int p_size, int p_offset, int p_mode); // 0x4a49f0
	BOOL InternalRead(void* p_buf, DWORD p_size, int p_offset, int p_mode);         // 0x4a4a90
	BOOL ReadRaw(void* p_buf, DWORD p_size, int p_offset, int p_mode);      // 0x4a4ac0
	BOOL Write(const void* p_buf, int p_size);                          // 0x4a4b00
	DWORD InternalSize();                                                       // 0x4a4b40
	void InternalCloseFile();                                                          // 0x4a4b60

	static int FindFileExists(const char* p_name); // FindFirstFileA test, outside the file cat. UNSURE-NAME

	Platform::sFile* m_Handle; // 0x00 null when closed
	int m_Size;        // 0x04 size inside the archive, -1 for a loose file
	int m_Offset;      // 0x08 offset of the file inside the archive
	int m_Pos;         // 0x0c read position relative to m_offset
	int m_CatIndex;     // 0x10 UNSURE-NAME
	BOOL m_Compressed; // 0x14 set when GameData.dat is redirected to GameData.gtc
	static char* ChangeFileExtension(const char* p_name, const char* p_extension); // PS2; dead on PC, see File Support Generic.cpp
	// 1 when the file lives inside the archive, 0 for a loose file (PS2 declaration; return type assumed).
	int IsCatFile()
	{
		if (m_Size == -1) {
			return 0;
		}

		return 1;
	}
	// Offset of the file inside the archive. UNSURE-NAME
	int GetFileOffset() const { return m_Offset; }
};

// One record of Compress.Inf
// SIZE 0x14
struct sCompressedChunkInfo {
	int m_Offset;     // 0x00 offset of the chunk in GameData.gtc
	int m_CompSize;   // 0x04 compressed size
	int m_PaddedSize; // 0x08 size on disk; >= 0x20000 means stored uncompressed
	int m_Checksum;    // 0x0c UNSURE-NAME
	int m_Flags;    // 0x10 UNSURE-NAME
};

// Cache of the most recently decompressed 0x20000-byte chunk of GameData.gtc. UNSURE-NAME
// SIZE 0x14
class cCompressedChunkCache {
public:
	cCompressedChunkCache();  // 0x4a4820
	~cCompressedChunkCache(); // 0x4a48e0

	void LoadChunk(int p_index); // 0x4a4930

	int m_CurrentChunk;             // 0x00
	int m_numChunks;                // 0x04
	int m_FilePos;                  // 0x08
	sCompressedChunkInfo* m_pChunks; // 0x0c
	unsigned char* m_pBuffer;        // 0x10 0x20080 bytes
};

#endif // FILE_H
