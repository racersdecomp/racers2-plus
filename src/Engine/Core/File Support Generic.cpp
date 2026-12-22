// cFile methods that route through cFileCat, the out-of-line sFileName methods, and cFileCat.
//
// One compilation unit (0x4a2190 - 0x4a2da0). It starts with the compiler-generated dynamic
// initialiser of maths.h's TWOPI (0x4a2190 jmp -> 0x4a21a0: this unit's copy at 0x578b08, pi at
// 0x535230); the next initialiser pair (start of the next unit) is at 0x4a2db0. The data shows the
// cFile/sFileName part and cFileCat are one file: the "~" literal used by 0x4a2380 (0x549900) sits
// between gCompressInfName/"Compress.Inf" (0x5498ec) and "FileList.Inf", and the TWOPI copy
// (0x578b08) lies between cFileCat's TempFileName and its instance (0x578b10).
#include "Engine/Core/maths.h"
#include "Engine/Core/File Support.h"

#include "Engine/Core/File Support Generic.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Misc.h"
#include "Engine/Core/Debug Handling.h"

#include <string.h>

// GLOBAL: LEGORACERS2 0x5498ec
const char* gCompressInfName = "Compress.Inf";

// FUNCTION: LEGORACERS2 0x4a21b0
cFile::cFile(const char* p_name, FileAccessType p_mode, int* p_result)
{
	m_Handle = 0;
	m_Size = -1;
	m_Offset = 0;
	m_Pos = 0;
	m_unk0x10 = -1;
	m_Compressed = 0;
	OpenFile(p_name, p_mode, p_result);
}

// FUNCTION: LEGORACERS2 0x4a21f0
void cFile::OpenFile(const char* p_name, FileAccessType p_mode, int* p_result)
{
	int result;

	switch (p_mode) {
	case tFileRead:
		if (!cFileCat::GetFileCat()->OpenReleaseFile(p_name, result, this)) {
			result = OpenFileForReading(p_name);
			if (result) {
				cFileCat::GetFileCat()->RegisterFileForReading(p_name, this);
			}
		}
		break;
	case tFileWrite:
		result = OpenFileForWriting(p_name);
		break;
	case tFileAll:
		result = OpenFileForAll(p_name);
		break;
	case tFileAppend:
		result = OpenFileForAppending(p_name);
		break;
	}

	if (p_result) {
		*p_result = result;
	}
}

// FUNCTION: LEGORACERS2 0x4a2290
int cFile::Read(void* p_buf, int p_size, int p_flag)
{
	return cFileCat::GetFileCat()->ReadData(this, p_buf, p_size, p_flag);
}

// FUNCTION: LEGORACERS2 0x4a22b0
void cFile::CloseFile()
{
	cFileCat::GetFileCat()->CloseFile(this);
}

// FUNCTION: LEGORACERS2 0x4a22c0
int cFile::Size()
{
	return cFileCat::GetFileCat()->GetFileSize(this);
}

// FUNCTION: LEGORACERS2 0x4a22d0
cFile::~cFile()
{
	CloseFile();
}

// FUNCTION: LEGORACERS2 0x4a22e0
int cFile::SeekCurrent(int p_delta)
{
	return cFileCat::GetFileCat()->SeekCurrent(this, p_delta);
}

// FUNCTION: LEGORACERS2 0x4a2300
int cFile::FileExists(const char* p_name)
{
	return cFileCat::GetFileCat()->FileExists(p_name);
}

// FUNCTION: LEGORACERS2 0x4a2320
sFileName::sFileName(const char* p_name)
{
	memset(Name, 0, sizeof(Name));
	strcpy(Name, p_name);
}

// FUNCTION: LEGORACERS2 0x4a2360
sFileName::sFileName()
{
	memset(Name, 0, sizeof(Name));
}

// FUNCTION: LEGORACERS2 0x4a2380
void sFileName::MakeNameTemporary()
{
	strcat(Name, "~");
}

// FUNCTION: LEGORACERS2 0x4a23c0
char* sFileName::GetFileExtension() const
{
	int i;
	for (i = 0; i < 0x80; i++) {
		if (Name[i] == '.') {
			break;
		}
	}

	if (i == 0x80) {
		return NULL;
	}

	return const_cast<char*>(&Name[i + 1]);
}

// FUNCTION: LEGORACERS2 0x4a23e0
void sFileName::SetName(char* p_name)
{
	memset(Name, 0, sizeof(Name));
	strcpy(Name, p_name);
}

// FUNCTION: LEGORACERS2 0x4a2420
void sFileName::GetSmallerName(String24& p_out)
{
	char* name = strrchr(Name, '\\');
	if (!name) {
		name = Name;
	}
	else {
		name++;
	}

	strncpy(p_out.Name, name, 0x11);
	p_out.Name[0x11] = '\0';

	char* ext = strrchr(p_out.Name, '.');
	if (ext) {
		*ext = '\0';
	}
}

// FUNCTION: LEGORACERS2 0x4a2460
void sFileName::ConvertToUpperCase()
{
	for (int i = 0; i < 0x80; i++) {
		if (Name[i] >= 'a' && Name[i] <= 'z') {
			Name[i] &= 0xdf;
		}
	}
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class sDirectoryName {
public:
	void GetSmallerName(String24& p_out);
	void SetName(const char* p_name);
};

// STAND-IN, size fitted: PS2 sDirectoryName::GetSmallerName is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void sDirectoryName::GetSmallerName(String24& p_out)
{
	rand();
}

// STAND-IN, size fitted: PS2 sDirectoryName::SetName is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 6 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void sDirectoryName::SetName(const char* p_name)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++;
}

// FUNCTION: LEGORACERS2 0x4a2480
void sFileName::GetFileName(sFileName& p_out, const char* p_name)
{
	strcpy(p_out.Name, Name);
	strcat(p_out.Name, "\\");
	strcat(p_out.Name, p_name);
}

// FUNCTION: LEGORACERS2 0x4a2500
cFileCat* cFileCat::GetFileCat()
{
	static cFileCat* pFileCat = 0;

	if (pFileCat)
		return pFileCat;

	static cFileCat FileCat;
	pFileCat = &FileCat;
	return pFileCat;
}

// STAND-IN, size fitted: PS2 cFileCat::StartANewConcatBuild is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::StartANewConcatBuild()
{
	volatile int fill;

	rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
}

// STAND-IN, size fitted: PS2 cFileCat::AddFileToConcatBuild is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (96 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::AddFileToConcatBuild(const char*, int)
{
	volatile int fill;

	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4a2560
cFileCat::cFileCat()
	: m_DataSize(0), m_pUniqueNames(0), m_numUniqueNames(0), m_pEntries(0), m_numEntries(0), m_LastIndex(0),
	  m_DataPos(-1), m_Flags(0)
{
	m_Mode = cFile::UserFunc_GetFileSysMode();
	m_pDataName = "GameData.Dat";
	m_pListName = "FileList.Inf";
	m_pCompressName = gCompressInfName;
}

// FUNCTION: LEGORACERS2 0x4a25c0
void cFileCat::Initialise(int p_force)
{
	static int Inited = 0;
	int i;

	if (!p_force) {
		if (Inited) {
			return;
		}

		Inited = 1;
	}

	m_Flags = 0;

	switch (m_Mode) {
	case 0:
		return;
	case 1: {
		m_pUniqueNames = (sFileName*) cMemorySystem::GetMemorySys()->GetMemory(0x400000, "cFileCat: Unique file list");

		int exists = FileExists(m_pDataName) && FileExists(m_pListName);
		if (!exists) {
			cFile data(m_pDataName, tFileWrite, 0);
			cFile list(m_pListName, tFileWrite, 0);
		}
		else {
			cFile list(m_pListName, tFileRead, 0);
			int size = list.Size();
			m_pEntries = (sFileEntry*) cMemorySystem::GetMemorySys()->GetMemory(size, "cFileCat: File entry list");
			list.Read(m_pEntries, size, 1);
			m_numEntries = size / 0x88;

			for (i = 0; i < m_numEntries; i++) {
				m_pEntries[i].ConvertToUpperCase();
			}

			sFileEntry* entry = m_pEntries;
			m_numUniqueNames = m_numEntries;

			for (i = 0; i < m_numUniqueNames; i++, entry++) {
				m_pUniqueNames[i] = *entry;
			}

			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_pEntries);

			cFile data(m_pDataName, tFileRead, 0);
			m_DataSize = data.Size();

			if (m_DataSize & 0x7ff) {
				Fatal("offset misaligned");
			}
		}
		break;
	}
	case tFileSysModeCompressed:
	case tFileSysModeCD: {
		cFile list(m_pListName, tFileRead, 0);
		int size = list.Size();
		m_pEntries = (sFileEntry*) cMemorySystem::GetMemorySys()->GetMemory(size, "cFileCat: File entry list");
		list.Read(m_pEntries, size, 1);
		m_numEntries = size / 0x88;

		for (i = 0; i < m_numEntries; i++) {
			m_pEntries[i].ConvertToUpperCase();
		}

		m_DataFile.OpenFile(m_pDataName, tFileRead, 0);
		break;
	}
	}
}

// STAND-IN, size fitted: PS2 cFileCat::RemoveFileFromConcatBuild is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::RemoveFileFromConcatBuild(const char*)
{
}

// FUNCTION: LEGORACERS2 0x4a2810
void cFileCat::RegisterFileForReading(const char* p_name, cFile* p_file)
{
	static char TempFileName[0x200];

	Initialise(0);

	switch (m_Mode) {
	case 0:
		return;
	case 1:
		if (p_name == m_pDataName || p_name == m_pListName) {
			return;
		}

		strcpy(TempFileName, p_name);
		sFileName name(TempFileName);

		int i;
		for (i = 0; i < m_numUniqueNames; i++) {
			if (name.FUN_inline_EqualsNoCase(m_pUniqueNames[i])) {
				break;
			}
		}

		if (i == m_numUniqueNames) {
			if (m_numUniqueNames >= 0x8000) {
				Fatal("cFileCat: Too many files");
			}

			m_pUniqueNames[m_numUniqueNames] = name;
			m_numUniqueNames++;

			int size = p_file->Size();
			sFileEntry entry;
			entry.sFileName::operator=(name);
			entry.m_Offset = m_DataSize;
			entry.m_Size = size;

			cFile list(m_pListName, tFileAppend, 0);
			list.Write(&entry, sizeof(entry));

			int padded = (size + 0x7ff) & ~0x7ff;
			void* buf = cMemorySystem::GetMemorySys()->GetMemory(padded, "cFileCat: File transfer buffer");
			if (padded > 0) {
				memset(buf, 0xc7, padded);
			}

			int pos = p_file->SeekCurrent(0);
			p_file->Read(buf, size, 1);
			p_file->Seek(pos);

			cFile data(m_pDataName, tFileAppend, 0);
			data.Write(buf, padded);
			cMemorySystem::GetMemorySys()->FreeMemory(buf);
			m_DataSize += padded;
		}
		break;
	}
}

// FUNCTION: LEGORACERS2 0x4a2a30
int cFileCat::OpenReleaseFile(const char* p_name, int& p_found, cFile* p_file)
{
	if (m_Mode < tFileSysModeCompressed) {
		return 0;
	}

	if (p_name == m_pDataName) {
		return 0;
	}

	if (p_name == m_pListName) {
		return 0;
	}

	if (p_name == m_pCompressName) {
		return 0;
	}

	if (m_Flags & 1) {
		return 0;
	}

	Initialise(0);

	sFileName name(p_name);
	int start = m_LastIndex;
	if (start) {
		start--;
	}

	name.ConvertToUpperCase();

	sFileEntry* entry = 0;
	for (int i = 0; i < m_numEntries; i++) {
		int index = (i + start) % m_numEntries;
		if (name == m_pEntries[index]) {
			m_LastIndex = index;
			entry = &m_pEntries[index];
			break;
		}
	}

	if (!entry) {
		p_found = 0;
		return 1;
	}

	p_file->m_Size = entry->m_Size;
	p_file->m_Offset = entry->m_Offset;
	p_file->m_Pos = 0;
	p_found = 1;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4a2ba0
int cFileCat::ReadData(cFile* p_file, void* p_buf, int p_size, int p_flag)
{
	int pos = p_file->GetFileOffset() + p_file->m_Pos;

	if (!p_file->IsCatFile()) {
		return p_file->InternalRead(p_buf, p_size, pos, p_flag);
	}

	if (pos != m_DataPos && m_DataFile.m_Compressed == 0) {
		m_DataFile.Seek(pos);
	}

	int result = m_DataFile.InternalRead(p_buf, p_size, pos, p_flag);
	p_file->m_Pos += p_size;
	m_DataPos = p_file->GetFileOffset() + p_file->m_Pos;
	return result;
}

// FUNCTION: LEGORACERS2 0x4a2c20
void cFileCat::CloseFile(cFile* p_file)
{
	if (!p_file->IsCatFile()) {
		p_file->InternalCloseFile();
	}
}

// FUNCTION: LEGORACERS2 0x4a2c40
int cFileCat::GetFileSize(cFile* p_file)
{
	if (!p_file->IsCatFile()) {
		return p_file->InternalSize();
	}

	return p_file->m_Size;
}

// FUNCTION: LEGORACERS2 0x4a2c60
int cFileCat::FileExists(const char* p_name)
{
	if (m_Mode < tFileSysModeCompressed || m_Flags & 1) {
		return cFile::FindFileExists(p_name);
	}

	Initialise(0);

	sFileName name(p_name);
	name.ConvertToUpperCase();

	for (int i = 0; i < m_numEntries; i++) {
		if (name == m_pEntries[i]) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4a2d20
int cFileCat::SeekCurrent(cFile* p_file, int p_delta)
{
	if (!p_file->IsCatFile()) {
		return p_file->InternalSeekCurrent(p_delta);
	}

	int pos = p_delta + (p_file->GetFileOffset() + p_file->m_Pos);
	if (pos != m_DataPos && m_DataFile.m_Compressed == 0) {
		m_DataFile.Seek(pos);
	}

	int newPos = p_file->m_Pos + p_delta;
	p_file->m_Pos += p_delta;
	m_DataPos = p_file->GetFileOffset() + p_file->m_Pos;
	return newPos;
}

// FUNCTION: LEGORACERS2 0x4a2d80
void cFileCat::SetFlags(unsigned int p_mask, int p_set)
{
	if (p_set) {
		m_Flags |= p_mask;
	}
	else {
		m_Flags &= ~p_mask;
	}
}

// PS2 cFile::ChangeFileExtension (File Support Generic.cpp): returns the name with its extension replaced, in a
// static buffer. Nothing calls it, so the function is gone at link time; its buffer stays in this unit's .bss
// (0x578888, the head of the unit's .bss; the static char* return puts its key first, D10). Size from that layout (one sFileName). UNSURE-SIZE
char* cFile::ChangeFileExtension(const char* p_name, const char* p_extension)
{
	static char OutFileName[0x80];
	char* dot;

	strcpy(OutFileName, p_name);
	dot = strrchr(OutFileName, '.');
	if (dot) {
		strcpy(dot + 1, p_extension);
	}

	return OutFileName;
}

// STAND-IN, size fitted: PS2 cFileCat::ReadFlags is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::ReadFlags()
{
	rand();
}

// STAND-IN, size fitted: PS2 cFileCat::IsMipFile is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cFileCat::IsMipFile(char*)
{
	volatile int fill;

	fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 cFileCat::IsNomipFile is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cFileCat::IsNomipFile(char* p_name)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 cFileCat::ConvertNomipToMip is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (96 bytes, 12 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::ConvertNomipToMip(char*)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cFileCat::ConvertMipToNomip is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFileCat::ConvertMipToNomip(char*)
{
	volatile int fill;

	rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++;
}
