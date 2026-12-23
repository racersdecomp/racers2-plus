// PLUS: Cabinet.h.
//
// Every file starts with "ISc(", the version, and where the description is (only the .hdr has one, or data1.cab if there is
// no .hdr). The description has a table of offsets, for the folders' names and (version 5) the files' records; from
// version 6 the records lie in a row of their own. A volume's head says which file is its first and which its last, and how
// much of them it has: a large file goes on in the next volume. A packed file is a row of pieces, each with its length in two
// bytes and then raw deflate that starts afresh. All numbers have the low byte first.
#include "platform/Cabinet.h"

#include <SDL3/SDL.h>

#include <string.h>

namespace Cabinet
{
namespace
{
typedef unsigned char Byte;

unsigned int Get16(const Byte* p_at)
{
	return p_at[0] | p_at[1] << 8;
}

unsigned int Get32(const Byte* p_at)
{
	return Get16(p_at) | Get16(p_at + 2) << 16;
}

long long Get64(const Byte* p_at)
{
	return (long long) (Get32(p_at) | (unsigned long long) Get32(p_at + 4) << 32);
}

// --- Deflate (RFC 1951)

struct sBits {
	const Byte* m_pIn;
	unsigned int m_At, m_Size;
	unsigned long long m_Hold;
	int m_Count;
	int m_Beyond; // bytes taken that are not there
};

void Fill(sBits* p_bits)
{
	while (p_bits->m_Count <= 48) {
		unsigned long long next = 0;
		if (p_bits->m_At < p_bits->m_Size) {
			next = p_bits->m_pIn[p_bits->m_At];
		}
		else {
			p_bits->m_Beyond++;
		}
		p_bits->m_At++;
		p_bits->m_Hold |= next << p_bits->m_Count;
		p_bits->m_Count += 8;
	}
}

unsigned int Take(sBits* p_bits, int p_count) // up to 32
{
	Fill(p_bits);
	unsigned int value = (unsigned int) (p_bits->m_Hold & ((1ULL << p_count) - 1));
	p_bits->m_Hold >>= p_count;
	p_bits->m_Count -= p_count;
	return value;
}

int Left(const sBits* p_bits) // bits that are really there
{
	return ((int) p_bits->m_Size - (int) p_bits->m_At) * 8 + p_bits->m_Count;
}

enum { c_longest = 15 };
struct sCodes {
	int m_Bits; // the longest code's: how large the table is
	unsigned short m_Table[1 << c_longest]; // by the next bits: the symbol << 4 | its length; 0: no code
};

int MakeCodes(sCodes* p_codes, const Byte* p_lengths, int p_count)
{
	int counts[c_longest + 1] = {0};
	unsigned int next[c_longest + 2];
	int i;
	for (i = 0; i < p_count; i++) {
		counts[p_lengths[i]]++;
	}
	counts[0] = 0;
	p_codes->m_Bits = 1;
	unsigned int code = 0;
	for (i = 1; i <= c_longest; i++) {
		code = (code + counts[i - 1]) << 1;
		next[i] = code;
		if (code + counts[i] > 1u << i) {
			return 0; // more codes than there can be
		}
		if (counts[i]) {
			p_codes->m_Bits = i;
		}
	}
	memset(p_codes->m_Table, 0, sizeof(p_codes->m_Table[0]) << p_codes->m_Bits);
	for (i = 0; i < p_count; i++) {
		int length = p_lengths[i];
		if (!length) {
			continue;
		}
		unsigned int forward = next[length]++;
		unsigned int reversed = 0;
		for (int bit = 0; bit < length; bit++) {
			reversed |= (forward >> bit & 1) << (length - 1 - bit);
		}
		for (unsigned int at = reversed; at < 1u << p_codes->m_Bits; at += 1u << length) {
			p_codes->m_Table[at] = (unsigned short) (i << 4 | length);
		}
	}
	return 1;
}

int Symbol(sBits* p_bits, const sCodes* p_codes) // -1: no code
{
	Fill(p_bits);
	unsigned int entry = p_codes->m_Table[p_bits->m_Hold & ((1u << p_codes->m_Bits) - 1)];
	if (!entry) {
		return -1;
	}
	p_bits->m_Hold >>= entry & 15;
	p_bits->m_Count -= entry & 15;
	return entry >> 4;
}

struct sInflate {
	sCodes m_Letters, m_Distances;
};

int ReadCodes(sBits* p_bits, sInflate* p_inflate)
{
	static const Byte c_order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
	Byte lengths[320] = {0};
	int letters = Take(p_bits, 5) + 257;
	int distances = Take(p_bits, 5) + 1;
	int count = Take(p_bits, 4) + 4;
	for (int i = 0; i < count; i++) {
		lengths[c_order[i]] = (Byte) Take(p_bits, 3);
	}
	if (letters > 286 || distances > 30 || !MakeCodes(&p_inflate->m_Letters, lengths, 19)) {
		return 0;
	}
	memset(lengths, 0, sizeof(lengths));
	for (int at = 0; at < letters + distances;) {
		int symbol = Symbol(p_bits, &p_inflate->m_Letters);
		if (symbol < 0) {
			return 0;
		}
		if (symbol < 16) {
			lengths[at++] = (Byte) symbol;
			continue;
		}
		if (symbol == 16 && !at) {
			return 0;
		}
		Byte value = symbol == 16 ? lengths[at - 1] : 0;
		int repeat = symbol == 16 ? 3 + Take(p_bits, 2) : symbol == 17 ? 3 + Take(p_bits, 3) : 11 + Take(p_bits, 7);
		if (at + repeat > letters + distances) {
			return 0;
		}
		memset(lengths + at, value, repeat);
		at += repeat;
	}
	return MakeCodes(&p_inflate->m_Letters, lengths, letters) && MakeCodes(&p_inflate->m_Distances, lengths + letters, distances);
}

void FixedCodes(sInflate* p_inflate)
{
	Byte lengths[288];
	memset(lengths, 8, 144);
	memset(lengths + 144, 9, 112);
	memset(lengths + 256, 7, 24);
	memset(lengths + 280, 8, 8);
	MakeCodes(&p_inflate->m_Letters, lengths, 288);
	memset(lengths, 5, 30);
	MakeCodes(&p_inflate->m_Distances, lengths, 30);
}

// -> how many bytes came out; -1: damaged. A piece may end without a last block, and without the end of an empty one.
int Inflate(sInflate* p_inflate, const Byte* p_in, unsigned int p_size, Byte* p_out, unsigned int p_room)
{
	static const unsigned short c_lengths[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99,
		115, 131, 163, 195, 227, 258};
	static const Byte c_lengthBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
	static const unsigned short c_distances[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
		1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
	static const Byte c_distanceBits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
	sBits bits = {p_in, 0, p_size, 0, 0, 0};
	unsigned int out = 0;
	int last = 0;
	while (!last && Left(&bits) >= 3) {
		last = Take(&bits, 1);
		int kind = Take(&bits, 2);
		if (kind == 0) {
			Take(&bits, bits.m_Count & 7); // to the next whole byte
			if (Left(&bits) < 32) {
				break;
			}
			unsigned int size = Take(&bits, 16);
			unsigned int inverse = Take(&bits, 16);
			unsigned int at = bits.m_At - bits.m_Count / 8;
			if ((size ^ inverse) != 0xffff || at > p_size || size > p_size - at || size > p_room - out) {
				return -1;
			}
			memcpy(p_out + out, p_in + at, size);
			out += size;
			bits.m_At = at + size;
			bits.m_Hold = 0;
			bits.m_Count = 0;
			bits.m_Beyond = 0;
			continue;
		}
		if (kind == 1) {
			FixedCodes(p_inflate);
		}
		else if (kind == 3 || !ReadCodes(&bits, p_inflate)) {
			return -1;
		}
		for (;;) {
			int symbol = Symbol(&bits, &p_inflate->m_Letters);
			if (symbol < 0 || bits.m_Beyond > 16) {
				return -1;
			}
			if (symbol < 256) {
				if (out >= p_room) {
					return -1;
				}
				p_out[out++] = (Byte) symbol;
				continue;
			}
			if (symbol == 256) {
				break;
			}
			symbol -= 257;
			if (symbol >= 29) {
				return -1;
			}
			unsigned int length = c_lengths[symbol] + Take(&bits, c_lengthBits[symbol]);
			symbol = Symbol(&bits, &p_inflate->m_Distances);
			if (symbol < 0 || symbol >= 30) {
				return -1;
			}
			unsigned int distance = c_distances[symbol] + Take(&bits, c_distanceBits[symbol]);
			if (distance > out || length > p_room - out) {
				return -1;
			}
			for (; length; length--, out++) {
				p_out[out] = p_out[out - distance];
			}
		}
	}
	return (int) out;
}

// --- MD5 (RFC 1321): what the files are checked against

struct sSum {
	unsigned int m_State[4];
	unsigned long long m_Size;
	Byte m_Block[64];
};

void SumBlock(sSum* p_sum, const Byte* p_block)
{
	static const Byte c_turns[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
	static const unsigned int c_sines[64] = {
		0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
		0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
		0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
		0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
		0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
		0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
		0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
		0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
	unsigned int a = p_sum->m_State[0];
	unsigned int b = p_sum->m_State[1];
	unsigned int c = p_sum->m_State[2];
	unsigned int d = p_sum->m_State[3];
	for (int i = 0; i < 64; i++) {
		unsigned int f;
		int word;
		switch (i / 16) {
		case 0:
			f = (b & c) | (~b & d);
			word = i;
			break;
		case 1:
			f = (d & b) | (~d & c);
			word = (5 * i + 1) & 15;
			break;
		case 2:
			f = b ^ c ^ d;
			word = (3 * i + 5) & 15;
			break;
		default:
			f = c ^ (b | ~d);
			word = (7 * i) & 15;
			break;
		}
		f += a + c_sines[i] + Get32(p_block + word * 4);
		a = d;
		d = c;
		c = b;
		int turn = c_turns[i / 16][i & 3];
		b += f << turn | f >> (32 - turn);
	}
	p_sum->m_State[0] += a;
	p_sum->m_State[1] += b;
	p_sum->m_State[2] += c;
	p_sum->m_State[3] += d;
}

void SumBegin(sSum* p_sum)
{
	p_sum->m_State[0] = 0x67452301;
	p_sum->m_State[1] = 0xefcdab89;
	p_sum->m_State[2] = 0x98badcfe;
	p_sum->m_State[3] = 0x10325476;
	p_sum->m_Size = 0;
}

void SumAdd(sSum* p_sum, const Byte* p_data, unsigned int p_size)
{
	unsigned int have = (unsigned int) (p_sum->m_Size & 63);
	p_sum->m_Size += p_size;
	while (p_size) {
		if (!have && p_size >= 64) {
			SumBlock(p_sum, p_data);
			p_data += 64;
			p_size -= 64;
			continue;
		}
		unsigned int part = SDL_min(64 - have, p_size);
		memcpy(p_sum->m_Block + have, p_data, part);
		p_data += part;
		p_size -= part;
		have = (have + part) & 63;
		if (!have) {
			SumBlock(p_sum, p_sum->m_Block);
		}
	}
}

void SumEnd(sSum* p_sum, Byte* p_out)
{
	static const Byte c_end[64] = {0x80};
	Byte size[8];
	int i;
	for (i = 0; i < 8; i++) {
		size[i] = (Byte) (p_sum->m_Size * 8 >> i * 8);
	}
	SumAdd(p_sum, c_end, 1 + (unsigned int) ((119 - p_sum->m_Size % 64) % 64));
	SumAdd(p_sum, size, 8);
	for (i = 0; i < 16; i++) {
		p_out[i] = (Byte) (p_sum->m_State[i / 4] >> i % 4 * 8);
	}
}

// --- The description

enum { eFlag_Split = 1, eFlag_Scrambled = 2, eFlag_Packed = 4, eFlag_Invalid = 8, c_volumes = 99 };

struct sRecord {
	unsigned int m_Flags;
	long long m_Size, m_PackedSize, m_Offset;
	unsigned int m_Name, m_Folder; // the name's place in the table; the folder's number
	int m_Volume; // 0: to be looked for
	int m_SameAs; // the file with the bytes, or -1
	Byte m_Sum[16];
	int m_HasSum;
};

struct sVolume {
	int m_Read; // 0: not yet, 1: yes, -1: it is not there
	long long m_Length;
	unsigned int m_First, m_Last;
	long long m_FirstOffset, m_FirstSize, m_FirstPacked;
	long long m_LastOffset, m_LastSize, m_LastPacked;
};
} // namespace

struct sCabinet {
	sSource m_Source;
	int m_Version;
	Byte* m_pData; // the description
	unsigned int m_Length;
	unsigned int m_Table; // of the offsets
	unsigned int m_Records; // version 6: the files' records, from the table
	unsigned int m_Folders, m_Files;
	sVolume m_Volumes[c_volumes + 1];
};

namespace
{
// p_size bytes of the table's part, or a row of zeros if they are not all there.
const Byte* At(const sCabinet* p_cabinet, unsigned long long p_offset, unsigned int p_size)
{
	static const Byte c_nothing[128] = {0};
	unsigned long long at = p_cabinet->m_Table + p_offset;
	return at + p_size <= p_cabinet->m_Length ? p_cabinet->m_pData + at : c_nothing;
}

void Text(const sCabinet* p_cabinet, unsigned int p_offset, char* p_out, unsigned int p_room)
{
	unsigned int length = 0;
	for (char letter; length + 1 < p_room && (letter = (char) *At(p_cabinet, (unsigned long long) p_offset + length, 1)) != 0;) {
		p_out[length++] = letter;
	}
	p_out[length] = 0;
}

int ReadRecord(const sCabinet* p_cabinet, int p_index, sRecord* p_record)
{
	SDL_zerop(p_record);
	p_record->m_SameAs = -1;
	if (p_index < 0 || (unsigned int) p_index >= p_cabinet->m_Files) {
		return 0;
	}
	if (p_cabinet->m_Version <= 5) {
		unsigned int offset = Get32(At(p_cabinet, ((unsigned long long) p_cabinet->m_Folders + p_index) * 4, 4));
		const Byte* record = At(p_cabinet, offset, 0x3a);
		p_record->m_Name = Get32(record);
		p_record->m_Folder = Get32(record + 4);
		p_record->m_Flags = Get16(record + 8);
		p_record->m_Size = Get32(record + 10);
		p_record->m_PackedSize = Get32(record + 14);
		p_record->m_Offset = Get32(record + 38);
	}
	else {
		const Byte* record = At(p_cabinet, p_cabinet->m_Records + (unsigned long long) p_index * 0x57, 0x57);
		p_record->m_Flags = Get16(record);
		p_record->m_Size = Get64(record + 2);
		p_record->m_PackedSize = Get64(record + 10);
		p_record->m_Offset = Get64(record + 18);
		memcpy(p_record->m_Sum, record + 26, 16);
		p_record->m_Name = Get32(record + 58);
		p_record->m_Folder = Get16(record + 62);
		p_record->m_Volume = Get16(record + 85);
		if (record[84] & 1) {
			p_record->m_SameAs = (int) Get32(record + 76);
		}
		for (int i = 0; i < 16; i++) {
			p_record->m_HasSum |= p_record->m_Sum[i];
		}
	}
	// A file that the disc has loose beside the archives is listed too, as beginning at 0, where a volume's head is.
	int here = p_record->m_Offset || !p_record->m_Size || p_record->m_SameAs >= 0;
	return here && !(p_record->m_Flags & eFlag_Invalid) && p_record->m_Name && p_record->m_Size >= 0 && p_record->m_PackedSize >= 0 &&
		   p_record->m_Offset >= 0;
}

// The record with the bytes of the file: several may share them.
int ReadContents(const sCabinet* p_cabinet, int* p_index, sRecord* p_record)
{
	for (int hops = 0; hops < 1000; hops++) {
		if (!ReadRecord(p_cabinet, *p_index, p_record)) {
			return 0;
		}
		if (p_record->m_SameAs < 0) {
			return 1;
		}
		*p_index = p_record->m_SameAs;
	}
	return 0;
}

const sVolume* Volume(sCabinet* p_cabinet, int p_number)
{
	if (p_number < 1 || p_number > c_volumes) {
		return NULL;
	}
	sVolume* volume = &p_cabinet->m_Volumes[p_number];
	if (!volume->m_Read) {
		Byte head[84] = {0};
		int wide = p_cabinet->m_Version > 5;
		volume->m_Read = -1;
		volume->m_Length = p_cabinet->m_Source.m_pSize(p_cabinet->m_Source.m_pUser, p_number);
		unsigned int size = wide ? 84 : 60;
		if (volume->m_Length >= size && p_cabinet->m_Source.m_pRead(p_cabinet->m_Source.m_pUser, p_number, 0, head, size) &&
			!memcmp(head, "ISc(", 4)) {
			const Byte* at = head + 20 + 8; // behind where the data begin
			volume->m_First = Get32(at);
			volume->m_Last = Get32(at + 4);
			long long* const values[6] = {&volume->m_FirstOffset, &volume->m_FirstSize, &volume->m_FirstPacked, &volume->m_LastOffset,
				&volume->m_LastSize, &volume->m_LastPacked};
			for (int i = 0; i < 6; i++) {
				*values[i] = wide ? Get64(at + 8 + i * 8) : Get32(at + 8 + i * 4);
			}
			volume->m_Read = 1;
		}
	}
	return volume->m_Read > 0 ? volume : NULL;
}

// Where in this volume the file's bytes are.
int Extent(sCabinet* p_cabinet, int p_index, const sRecord* p_record, int p_number, long long* p_at, long long* p_size)
{
	const sVolume* volume = Volume(p_cabinet, p_number);
	unsigned int index = (unsigned int) p_index;
	if (!volume) {
		return 0;
	}
	int packed = p_record->m_Flags & eFlag_Packed;
	long long all = packed ? p_record->m_PackedSize : p_record->m_Size;
	int hasLast = volume->m_LastOffset != 0 && volume->m_LastOffset != 0x7fffffff;
	int split = p_record->m_Flags & eFlag_Split;
	if (p_cabinet->m_Version <= 5) { // the flag cannot be relied on there
		split = (index == volume->m_Last && hasLast && volume->m_LastPacked != p_record->m_PackedSize) ||
				(index == volume->m_First && volume->m_FirstPacked != p_record->m_PackedSize);
	}
	if (!split) {
		*p_at = p_record->m_Offset;
		*p_size = all;
	}
	else if (index == volume->m_Last && hasLast) {
		*p_at = volume->m_LastOffset;
		*p_size = packed ? volume->m_LastPacked : volume->m_LastSize;
	}
	else if (index == volume->m_First) {
		*p_at = volume->m_FirstOffset;
		*p_size = packed ? volume->m_FirstPacked : volume->m_FirstSize;
	}
	else {
		return 0;
	}
	return *p_at >= 0 && *p_size >= 0 && *p_at <= volume->m_Length && *p_size <= volume->m_Length - *p_at;
}

// The volume the file begins in; 0: none.
int FirstVolume(sCabinet* p_cabinet, int p_index, const sRecord* p_record)
{
	for (int number = SDL_max(p_record->m_Volume, 1); number <= c_volumes; number++) {
		const sVolume* volume = Volume(p_cabinet, number);
		if (!volume) {
			return 0;
		}
		if ((unsigned int) p_index <= volume->m_Last) {
			return number;
		}
	}
	return 0;
}
} // namespace

eOpen Open(const sSource* p_source, sCabinet** p_cabinet)
{
	*p_cabinet = NULL;
	Byte head[20];
	int number = p_source->m_pSize(p_source->m_pUser, 0) > 0 ? 0 : 1;
	long long length = p_source->m_pSize(p_source->m_pUser, number);
	if (length < 20 || !p_source->m_pRead(p_source->m_pUser, number, 0, head, 20) || memcmp(head, "ISc(", 4)) {
		return eOpen_Other;
	}
	unsigned int code = Get32(head + 4);
	int version = 0;
	if (code >> 24 == 1) {
		version = code >> 12 & 15;
	}
	else if (code >> 24 == 2 || code >> 24 == 4) {
		version = (code & 0xffff) / 100;
	}
	if (version < 5 || version > 16) { // from 17 on the names are UTF-16
		SDL_Log("setup: InstallShield archive of version %08x", code);
		return eOpen_Version;
	}

	unsigned int start = Get32(head + 12);
	unsigned int size = Get32(head + 16);
	if (!number) {
		size = (unsigned int) SDL_min(length - SDL_min((long long) start, length), 0x4000000LL); // all of the .hdr that follows
	}
	if (size < 0x3e || size > 0x4000000 || start > length || size > length - start) {
		return eOpen_Other;
	}
	sCabinet* cabinet = (sCabinet*) SDL_calloc(1, sizeof(sCabinet));
	Byte* data = (Byte*) SDL_malloc(size);
	if (!cabinet || !data || !p_source->m_pRead(p_source->m_pUser, number, start, data, size)) {
		SDL_free(cabinet);
		SDL_free(data);
		return eOpen_Other;
	}
	cabinet->m_Source = *p_source;
	cabinet->m_Version = version;
	cabinet->m_pData = data;
	cabinet->m_Length = size;
	cabinet->m_Table = Get32(data + 0x0c);
	cabinet->m_Folders = Get32(data + 0x1c);
	cabinet->m_Files = Get32(data + 0x28);
	cabinet->m_Records = Get32(data + 0x2c);
	if (cabinet->m_Table > size || cabinet->m_Folders > size / 4 || cabinet->m_Files > size / 4) {
		Close(cabinet);
		return eOpen_Other;
	}
	*p_cabinet = cabinet;
	return eOpen_Ok;
}

void Close(sCabinet* p_cabinet)
{
	if (p_cabinet) {
		SDL_free(p_cabinet->m_pData);
		SDL_free(p_cabinet);
	}
}

int Version(const sCabinet* p_cabinet)
{
	return p_cabinet->m_Version;
}

int Count(const sCabinet* p_cabinet)
{
	return (int) p_cabinet->m_Files;
}

int Get(sCabinet* p_cabinet, int p_index, sFile* p_file)
{
	sRecord record;
	SDL_zerop(p_file);
	if (!ReadRecord(p_cabinet, p_index, &record)) {
		return 0;
	}
	Text(p_cabinet, record.m_Name, p_file->m_Name, sizeof(p_file->m_Name));
	if (record.m_Folder < p_cabinet->m_Folders) {
		Text(p_cabinet, Get32(At(p_cabinet, record.m_Folder * 4ULL, 4)), p_file->m_Folder, sizeof(p_file->m_Folder));
	}
	p_file->m_Size = record.m_Size;
	return p_file->m_Name[0] != 0;
}

int Complete(sCabinet* p_cabinet, int p_index)
{
	sRecord record;
	if (!ReadContents(p_cabinet, &p_index, &record)) {
		return 0;
	}
	long long wanted = record.m_Flags & eFlag_Packed ? record.m_PackedSize : record.m_Size;
	for (int number = FirstVolume(p_cabinet, p_index, &record); wanted > 0; number++) {
		long long at;
		long long size;
		if (!number || !Extent(p_cabinet, p_index, &record, number, &at, &size)) {
			return 0;
		}
		wanted -= size;
	}
	return wanted == 0;
}

// --- Unpacking

struct sUnpack {
	sCabinet* m_pCabinet;
	int m_Index;
	sRecord m_Record;
	int m_Volume;
	long long m_At, m_Left; // in the volume
	long long m_Taken;      // of the file's bytes as they are stored
	long long m_Done;
	unsigned int m_Scramble;
	sSum m_Sum;
	sInflate m_Inflate;
	Byte m_In[65536];
	Byte m_Out[131072];
};

namespace
{
int ReadStored(sUnpack* p_unpack, Byte* p_out, unsigned int p_size)
{
	Byte* out = p_out;
	for (unsigned int size = p_size; size;) {
		if (!p_unpack->m_Left) {
			if (!p_unpack->m_Volume || !Extent(p_unpack->m_pCabinet, p_unpack->m_Index, &p_unpack->m_Record, p_unpack->m_Volume + 1,
					&p_unpack->m_At, &p_unpack->m_Left) || !p_unpack->m_Left) {
				return 0;
			}
			p_unpack->m_Volume++;
		}
		unsigned int part = (unsigned int) SDL_min((long long) size, p_unpack->m_Left);
		const sSource* source = &p_unpack->m_pCabinet->m_Source;
		if (!source->m_pRead(source->m_pUser, p_unpack->m_Volume, p_unpack->m_At, out, part)) {
			return 0;
		}
		p_unpack->m_At += part;
		p_unpack->m_Left -= part;
		p_unpack->m_Taken += part;
		out += part;
		size -= part;
	}
	if (p_unpack->m_Record.m_Flags & eFlag_Scrambled) {
		for (unsigned int i = 0; i < p_size; i++) {
			unsigned int value = p_out[i] ^ 0xd5;
			p_out[i] = (Byte) ((value >> 2 | value << 6) - p_unpack->m_Scramble % 0x47);
			p_unpack->m_Scramble++;
		}
	}
	return 1;
}
} // namespace

sUnpack* Begin(sCabinet* p_cabinet, int p_index)
{
	sUnpack* unpack = (sUnpack*) SDL_calloc(1, sizeof(sUnpack));
	if (!unpack) {
		return NULL;
	}
	unpack->m_pCabinet = p_cabinet;
	unpack->m_Index = p_index;
	SumBegin(&unpack->m_Sum);
	if (!ReadContents(p_cabinet, &unpack->m_Index, &unpack->m_Record) ||
		(unpack->m_Record.m_Size && (!(unpack->m_Volume = FirstVolume(p_cabinet, unpack->m_Index, &unpack->m_Record)) ||
			!Extent(p_cabinet, unpack->m_Index, &unpack->m_Record, unpack->m_Volume, &unpack->m_At, &unpack->m_Left)))) {
		SDL_free(unpack);
		return NULL;
	}
	return unpack;
}

int Next(sUnpack* p_unpack, const unsigned char** p_data, unsigned int* p_size)
{
	long long left = p_unpack->m_Record.m_Size - p_unpack->m_Done;
	*p_data = p_unpack->m_Out;
	*p_size = 0;
	if (!left) {
		Byte sum[16];
		SumEnd(&p_unpack->m_Sum, sum);
		return p_unpack->m_Record.m_HasSum && memcmp(sum, p_unpack->m_Record.m_Sum, 16) ? -1 : 0;
	}
	if (!(p_unpack->m_Record.m_Flags & eFlag_Packed)) {
		*p_size = (unsigned int) SDL_min(left, (long long) sizeof(p_unpack->m_Out));
		if (!ReadStored(p_unpack, p_unpack->m_Out, *p_size)) {
			return -1;
		}
	}
	else {
		Byte length[2];
		int size = 0;
		if (p_unpack->m_Taken + 2 > p_unpack->m_Record.m_PackedSize || !ReadStored(p_unpack, length, 2) || !Get16(length) ||
			!ReadStored(p_unpack, p_unpack->m_In, Get16(length)) ||
			(size = Inflate(&p_unpack->m_Inflate, p_unpack->m_In, Get16(length), p_unpack->m_Out, sizeof(p_unpack->m_Out))) <= 0 ||
			size > left) {
			return -1;
		}
		*p_size = size;
	}
	SumAdd(&p_unpack->m_Sum, p_unpack->m_Out, *p_size);
	p_unpack->m_Done += *p_size;
	return 1;
}

void End(sUnpack* p_unpack)
{
	SDL_free(p_unpack);
}

} // namespace Cabinet
