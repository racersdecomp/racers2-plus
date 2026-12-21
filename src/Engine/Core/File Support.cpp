// One compilation unit: the .data layout (0x549b58 flag, then the "GameData.gtc", "GameData.dat",
// "Compressed data buffer", "sCompressedChunkInfo array" literals) and the dynamic initialiser for
// g_chunkCache at 0x4a47e0-0x4a4810 sit in source order between OpenFileForAppending and the cache constructor.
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

	if (g_firstGameDataOpen && !cApplication::GetApp()->IsEditor() && !stricmp("GameData.dat", p_name)) {
		m_Compressed = TRUE;
		name = "GameData.gtc";
		g_firstGameDataOpen = 0;
	}

	m_Handle = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	while (m_Handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Platform::Delay(500);
		m_Handle = CreateFileA(p_name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	}

	return m_Handle != INVALID_HANDLE_VALUE;
}

// FUNCTION: LEGORACERS2 0x4a4620
BOOL cFile::OpenFileForWriting(const char* p_name)
{
	m_Handle = CreateFileA(p_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	while (m_Handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Platform::Delay(500);
		m_Handle = CreateFileA(p_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	}

	return m_Handle != INVALID_HANDLE_VALUE;
}

// FUNCTION: LEGORACERS2 0x4a46a0
BOOL cFile::OpenFileForAll(const char* p_name)
{
	m_Handle = CreateFileA(p_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	while (m_Handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Platform::Delay(500);
		m_Handle = CreateFileA(p_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	}

	return m_Handle != INVALID_HANDLE_VALUE;
}

// FUNCTION: LEGORACERS2 0x4a4720
DWORD cFile::GetToEndOfFile()
{
	DWORD pos = SetFilePointer(m_Handle, 0, NULL, FILE_END);
	return pos != 0xffffffff ? pos : 0;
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

	DWORD pos;
	if (p_offset >= 0) {
		pos = SetFilePointer(m_Handle, p_offset, NULL, FILE_BEGIN);
	}
	else {
		pos = SetFilePointer(m_Handle, p_offset, NULL, FILE_END);
	}

	return pos != 0xffffffff ? pos : 0;
}

// FUNCTION: LEGORACERS2 0x4a4790
DWORD cFile::InternalSeekCurrent(LONG p_offset)
{
	DWORD pos = SetFilePointer(m_Handle, p_offset, NULL, FILE_CURRENT);
	return pos != 0xffffffff ? pos : 0;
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

// FUNCTION: LEGORACERS2 0x4a4930
void cCompressedChunkCache::LoadChunk(int p_index)
{
	if (m_CurrentChunk != p_index) {
		m_CurrentChunk = p_index;

		if (m_FilePos != m_pChunks[p_index].m_Offset) {
			cFileCat* cat = cFileCat::GetFileCat();
			cat->m_DataFile.Seek(m_pChunks[p_index].m_Offset);
		}

		if (m_pChunks[p_index].m_PaddedSize < 0x20000) {
			cFileCat* cat = cFileCat::GetFileCat();
			cat->m_DataFile.ReadRaw(
				m_pBuffer + 0x20040 - m_pChunks[p_index].m_PaddedSize,
				m_pChunks[p_index].m_PaddedSize,
				m_pChunks[p_index].m_Offset,
				1
			);
			Decompress(m_pBuffer + 0x20040 - m_pChunks[p_index].m_CompSize, m_pBuffer, 0);
		}
		else {
			cFileCat* cat = cFileCat::GetFileCat();
			cat->m_DataFile.ReadRaw(m_pBuffer, 0x20000, m_pChunks[p_index].m_Offset, 1);
		}

		m_FilePos = m_pChunks[p_index].m_PaddedSize + m_pChunks[p_index].m_Offset;
	}
}

// FUNCTION: LEGORACERS2 0x4a49f0
BOOL cFile::ReadCompressed(void* p_buf, int p_size, int p_offset, int p_unk)
{
	int chunk = p_offset >> 17;
	int chunkOffset = p_offset & 0x1ffff;
	int avail = 0x20000 - chunkOffset;
	int remaining = p_size;
	unsigned char* dst = (unsigned char*) p_buf;

	while (remaining > 0) {
		g_chunkCache.LoadChunk(chunk);

		// The parameters are reused as the copy's count and source.
		p_size = remaining < avail ? remaining : avail;
		p_buf = g_chunkCache.m_pBuffer + chunkOffset;
		__asm {
			mov edx, p_size
			mov edi, dst
			mov ecx, edx
			mov esi, p_buf
			shr ecx, 2
			jecxz copy_bytes
			rep movsd
		copy_bytes:
			mov ecx, edx
			and ecx, 3
			je copy_done
			rep movsb
		copy_done:
		}

		remaining -= p_size;
		dst += p_size;
		if (remaining <= 0) {
			break;
		}

		avail = 0x20000;
		chunk++;
		chunkOffset = 0;
	}

	return TRUE;
}

// FUNCTION: LEGORACERS2 0x4a4a90
BOOL cFile::InternalRead(void* p_buf, DWORD p_size, int p_offset, int p_unk)
{
	if (m_Compressed) {
		ReadCompressed(p_buf, p_size, p_offset, p_unk);
		return TRUE;
	}

	return ReadRaw(p_buf, p_size, p_offset, p_unk);
}

// FUNCTION: LEGORACERS2 0x4a4ac0
BOOL cFile::ReadRaw(void* p_buf, DWORD p_size, int p_offset, int p_unk)
{
	DWORD read;

	if (!ReadFile(m_Handle, p_buf, p_size, &read, NULL)) {
		return FALSE;
	}

	return read == p_size;
}

// FUNCTION: LEGORACERS2 0x4a4b00
BOOL cFile::Write(const void* p_buf, int p_size)
{
	DWORD written;

	if (!WriteFile(m_Handle, p_buf, (DWORD) p_size, &written, NULL)) {
		return FALSE;
	}

	return written == (DWORD) p_size;
}

// FUNCTION: LEGORACERS2 0x4a4b40
DWORD cFile::InternalSize()
{
	DWORD size = GetFileSize(m_Handle, NULL);
	if (size == 0xffffffff) {
		size = 0;
	}
	return size;
}

// FUNCTION: LEGORACERS2 0x4a4b60
void cFile::InternalCloseFile()
{
	if (m_Handle != INVALID_HANDLE_VALUE) {
		CloseHandle(m_Handle);
	}
	m_Handle = INVALID_HANDLE_VALUE;
}

// FUNCTION: LEGORACERS2 0x4a4b80
int cFile::FindFileExists(const char* p_name)
{
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA(p_name, &data);
	if (find == INVALID_HANDLE_VALUE) {
		return 0;
	}

	FindClose(find);
	return 1;
}

// Drive type of the drive p_path starts with ("X:\").
// FUNCTION: LEGORACERS2 0x4a4bc0
int GetPathDriveType(const char* p_path)
{
	char root[12];
	char* dst = root;
	__asm {
		mov edx, 3
		mov edi, dst
		mov ecx, edx
		mov esi, p_path
		shr ecx, 2
		jecxz copy_bytes
		rep movsd
	copy_bytes:
		mov ecx, edx
		and ecx, 3
		je copy_done
		rep movsb
	copy_done:
	}
	root[3] = '\0';

	switch (GetDriveTypeA(root)) {
	case DRIVE_REMOVABLE:
		return 0;
	case DRIVE_FIXED:
		return 1;
	case DRIVE_REMOTE:
		return 2;
	case DRIVE_CDROM:
		return 4;
	case DRIVE_RAMDISK:
		return 3;
	default:
		return 5;
	}
}
