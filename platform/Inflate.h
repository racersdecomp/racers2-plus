#ifndef PLATFORM_INFLATE_H
#define PLATFORM_INFLATE_H

// PLUS: unpacks raw deflate (RFC 1951) from memory to memory. For the installer's archives (Cabinet.cpp) and for the updates of the Windows
// package (port/windows/start.cpp). Every file that includes this has its own copy.

#include <string.h>

namespace
{
typedef unsigned char Byte;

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
// -> how many bytes came out; fewer than expected: the input ends too early. -1: damaged, or more than p_room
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
} // namespace

#endif // PLATFORM_INFLATE_H
