// One compilation unit: the .data layout (0x549b58 flag, then the "GameData.gtc", "GameData.dat",
// "Compressed data buffer", "sCompressedChunkInfo array" literals) and the dynamic initialiser for
// g_chunkCache at 0x4a47e0-0x4a4810 sit in source order between OpenFileForAppending and the cache constructor.
#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/File Support.h"

#include "Engine/Core/File Support Generic.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Load World.h"
#include "Engine/Core/Unpack.h"
#include "platform/Platform.h"

#include <string.h>

// GLOBAL: LEGORACERS2 0x549b58
int g_firstGameDataOpen = 1; // set until GameData.dat has been redirected once. UNSURE-NAME

// FUNCTION: LEGORACERS2 0x4a4570
BOOL cFile::OpenFileForReading(const char* p_name)
{
	const char* name = p_name;

	if (g_firstGameDataOpen && !cApplication::GetApp()->IsEditor() && !StrCompareNoCase("GameData.dat", p_name)) { // PORT: stricmp
		m_Compressed = TRUE;
		name = "GameData.gtc";
		g_firstGameDataOpen = 0;
	}

	m_Handle = Platform::FileOpen(name, Platform::eOpen_Read);
	return m_Handle != NULL;
}

// FUNCTION: LEGORACERS2 0x4a4620
BOOL cFile::OpenFileForWriting(const char* p_name)
{
	m_Handle = Platform::FileOpen(p_name, Platform::eOpen_Create);
	return m_Handle != NULL;
}

// FUNCTION: LEGORACERS2 0x4a46a0
BOOL cFile::OpenFileForAll(const char* p_name)
{
	m_Handle = Platform::FileOpen(p_name, Platform::eOpen_Update);
	return m_Handle != NULL;
}

// What SetFilePointer gave: the new position, 0 on failure.
static DWORD SeekTo(Platform::sFile* p_file, int p_offset, Platform::eSeek p_from)
{
	long long pos = Platform::FileSeek(p_file, p_offset, p_from);
	return pos != -1 ? (DWORD) pos : 0;
}

// FUNCTION: LEGORACERS2 0x4a4720
DWORD cFile::GetToEndOfFile()
{
	return SeekTo(m_Handle, 0, Platform::eSeek_End);
}

// FUNCTION: LEGORACERS2 0x4a4740
DWORD cFile::Seek(int p_offset)
{
	int size = Size();

	if (p_offset < -size) {
		p_offset = -size;
	}
	if (p_offset > size) {
		p_offset = size;
	}

	return SeekTo(m_Handle, p_offset, p_offset >= 0 ? Platform::eSeek_Set : Platform::eSeek_End);
}

// FUNCTION: LEGORACERS2 0x4a4790
DWORD cFile::InternalSeekCurrent(LONG p_offset)
{
	return SeekTo(m_Handle, p_offset, Platform::eSeek_Current);
}

// FUNCTION: LEGORACERS2 0x4a47b0
BOOL cFile::OpenFileForAppending(const char* p_name)
{
	if (!OpenFileForAll(p_name)) {
		return FALSE;
	}

	if (m_Handle) {
		GetToEndOfFile();
	}

	return TRUE;
}

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x578ca8
cCompressedChunkCache g_chunkCache;

// FUNCTION: LEGORACERS2 0x4a4820
cCompressedChunkCache::cCompressedChunkCache()
{
	m_CurrentChunk = -1;
	m_numChunks = -1;
	m_FilePos = -1;
	m_pChunks = NULL;
	m_pBuffer = NULL;

	if (cFile::UserFunc_GetFileSysMode() >= tFileSysModeCompressed) {
		cFile file(gCompressInfName, tFileRead, 0);
		m_numChunks = file.Size() / sizeof(sCompressedChunkInfo);
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		m_pChunks = (sCompressedChunkInfo*) mm->GetMemory(file.Size(), "sCompressedChunkInfo array");
		file.Read(m_pChunks, file.Size(), 1);
		m_pBuffer = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemory(0x20080, "Compressed data buffer");
	}
}

// FUNCTION: LEGORACERS2 0x4a48e0
cCompressedChunkCache::~cCompressedChunkCache()
{
	if (m_pBuffer) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pBuffer);
		m_pBuffer = NULL;
	}

	if (m_pChunks) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pChunks);
		m_pChunks = NULL;
	}
}

static bool s_chunkBad; // PORT: the cached chunk could not be had, and holds zeros

// FUNCTION: LEGORACERS2 0x4a4930
void cCompressedChunkCache::LoadChunk(int p_index)
{
	if (m_CurrentChunk != p_index) {
		m_CurrentChunk = p_index;

		// PORT: a damaged or cut off GameData.gtc / Compress.Inf gives zeros, not what the buffer held before
		if (p_index < 0 || p_index >= m_numChunks || m_pChunks[p_index].m_PaddedSize < 0 ||
			(m_pChunks[p_index].m_PaddedSize < 0x20000 &&
			 (m_pChunks[p_index].m_CompSize < 0 || m_pChunks[p_index].m_CompSize > m_pChunks[p_index].m_PaddedSize))) {
			memset(m_pBuffer, 0, 0x20000);
			m_FilePos = -1;
			s_chunkBad = true;
			return;
		}

		if (m_FilePos != m_pChunks[p_index].m_Offset) {
			cFileCat* cat = cFileCat::GetFileCat();
			cat->m_DataFile.Seek(m_pChunks[p_index].m_Offset);
		}

		BOOL read; // PORT
		if (m_pChunks[p_index].m_PaddedSize < 0x20000) {
			cFileCat* cat = cFileCat::GetFileCat();
			read = cat->m_DataFile.ReadRaw(
				m_pBuffer + 0x20040 - m_pChunks[p_index].m_PaddedSize,
				m_pChunks[p_index].m_PaddedSize,
				m_pChunks[p_index].m_Offset,
				1
			);
			if (read) { // PORT
				Decompress(m_pBuffer + 0x20040 - m_pChunks[p_index].m_CompSize, m_pBuffer, 0);
			}
		}
		else {
			cFileCat* cat = cFileCat::GetFileCat();
			read = cat->m_DataFile.ReadRaw(m_pBuffer, 0x20000, m_pChunks[p_index].m_Offset, 1);
		}

		m_FilePos = m_pChunks[p_index].m_PaddedSize + m_pChunks[p_index].m_Offset;

		s_chunkBad = !read; // PORT
		if (!read) {
			memset(m_pBuffer, 0, 0x20000);
			m_FilePos = -1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a49f0
BOOL cFile::ReadCompressed(void* p_buf, int p_size, int p_offset, int p_mode)
{
	int chunk = p_offset >> 17;
	int chunkOffset = p_offset & 0x1ffff;
	int avail = 0x20000 - chunkOffset;
	int remaining = p_size;
	unsigned char* dst = (unsigned char*) p_buf;

	BOOL ok = TRUE; // PORT: as a loose file's read, false when the data was not all there
	while (remaining > 0) {
		g_chunkCache.LoadChunk(chunk);
		if (s_chunkBad) {
			ok = FALSE;
		}

		// The parameters are reused as the copy's count and source.
		p_size = remaining < avail ? remaining : avail;
		p_buf = g_chunkCache.m_pBuffer + chunkOffset;
		memcpy(dst, p_buf, p_size); // PORT: was rep movs

		remaining -= p_size;
		dst += p_size;
		if (remaining <= 0) {
			break;
		}

		avail = 0x20000;
		chunk++;
		chunkOffset = 0;
	}

	return ok;
}

// FUNCTION: LEGORACERS2 0x4a4a90
BOOL cFile::InternalRead(void* p_buf, DWORD p_size, int p_offset, int p_mode)
{
	if (m_Compressed) {
		ReadCompressed(p_buf, p_size, p_offset, p_mode);
		return TRUE;
	}

	return ReadRaw(p_buf, p_size, p_offset, p_mode);
}

// FUNCTION: LEGORACERS2 0x4a4ac0
BOOL cFile::ReadRaw(void* p_buf, DWORD p_size, int p_offset, int p_mode)
{
	int done = Platform::FileRead(m_Handle, p_buf, p_size);
	if (done != (int) p_size) {
		// PORT: every reader gets zeros for what a short read did not fill, not what its buffer held before
		memset((char*) p_buf + (done > 0 ? done : 0), 0, p_size - (done > 0 ? done : 0));
	}
	return done == (int) p_size;
}

// FUNCTION: LEGORACERS2 0x4a4b00
BOOL cFile::Write(const void* p_buf, int p_size)
{
	return Platform::FileWrite(m_Handle, p_buf, p_size) == p_size;
}

// FUNCTION: LEGORACERS2 0x4a4b40
DWORD cFile::InternalSize()
{
	long long size = Platform::FileSize(m_Handle);
	return size != -1 ? (DWORD) size : 0;
}

// FUNCTION: LEGORACERS2 0x4a4b60
void cFile::InternalCloseFile()
{
	Platform::FileClose(m_Handle);
	m_Handle = NULL;
}

// FUNCTION: LEGORACERS2 0x4a4b80
int cFile::FindFileExists(const char* p_name)
{
	return Platform::PathExists(p_name);
}

// Drive type of the drive p_path starts with ("X:\").
// FUNCTION: LEGORACERS2 0x4a4bc0
int GetPathDriveType(const char* p_path)
{
	char root[12];
	memcpy(root, p_path, 3); // PORT: was rep movs
	root[3] = '\0';

	return Platform::DriveType(root);
}
