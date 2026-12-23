#ifndef PLATFORM_CABINET_H
#define PLATFORM_CABINET_H

// PLUS: the archives that InstallShield 5 to 9 keeps a disc's files in: data1.hdr (what is in them), data1.cab, data2.cab ...
// (not Microsoft's .cab, which only shares the name). Reading only. Written for this program; the format is not published,
// what is known of it is in the comments of Cabinet.cpp. Memory is SDL's, as in GameFiles.cpp.

namespace Cabinet
{

// Where the bytes come from: volume 0 is data1.hdr, n is data<n>.cab.
struct sSource {
	void* m_pUser;
	long long (*m_pSize)(void* p_user, int p_volume); // -1: there is no such file
	int (*m_pRead)(void* p_user, int p_volume, long long p_at, void* p_out, unsigned int p_size); // all of it, or 0
};

struct sCabinet;
enum eOpen {
	eOpen_Ok,
	eOpen_Other,  // not InstallShield's, or damaged
	eOpen_Version // of a version that is not known here
};
eOpen Open(const sSource* p_source, sCabinet** p_cabinet); // p_source is copied
void Close(sCabinet* p_cabinet);
int Version(const sCabinet* p_cabinet); // 5, 6 ...
int Count(const sCabinet* p_cabinet);

struct sFile {
	char m_Folder[260]; // with '/' or '\\' between, or empty
	char m_Name[260];
	long long m_Size; // unpacked
};
int Get(sCabinet* p_cabinet, int p_index, sFile* p_file); // 0: a place without a file
int Complete(sCabinet* p_cabinet, int p_index); // its bytes are all in the volumes that are there

// Unpacking, piece by piece.
struct sUnpack;
sUnpack* Begin(sCabinet* p_cabinet, int p_index);
// 1: p_data has p_size bytes, until the next call; 0: that was all, and length and checksum are right; -1: damaged
int Next(sUnpack* p_unpack, const unsigned char** p_data, unsigned int* p_size);
void End(sUnpack* p_unpack);

} // namespace Cabinet

#endif // PLATFORM_CABINET_H
