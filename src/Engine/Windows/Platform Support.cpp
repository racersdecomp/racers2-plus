#include "Engine/Windows/Platform Support.h"
#include "Engine/Core/Unpack.h"

#include "Engine/Core/maths.h"

#include "Engine/Objects/Object Control.h"
#include "Game Code/Load World.h"
#include "Engine/Input/Control Generic.h"

#include "platform/Platform.h" // PORT
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

// The unit starts with the compiler-generated initialiser of a shared header's 2 pi float.

// GLOBAL: LEGORACERS2 0x6843ac
unsigned short g_fpuControlWord;

// Set when the error message box was answered with OK.
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6843b0
int g_messageBoxOk = 0;

// FUNCTION: LEGORACERS2 0x4e7ae0
void cObjectList::DoNetworkStoreRecall(unsigned int* p_frame)
{
	if (!cApplication::GetApp()->IsEditor()) {
		gpControlInterface->m_PhysicsTick = *p_frame;
	}
}

// FUNCTION: LEGORACERS2 0x4e7b10
void InitFpu()
{
// PORT: GNU asm, on x86 only: the x87's precision is the hardware's, other processors have none to set.
#if defined(__i386__) || defined(__x86_64__)
	unsigned short cw;
	__asm__ __volatile__("finit; fnstcw %0" : "=m"(cw));
	cw &= 0xfcff;
	__asm__ __volatile__("fldcw %0; fwait" : : "m"(cw));
#endif
}

// FUNCTION: LEGORACERS2 0x4e7b30
void SaveFpuControlWord()
{
#if defined(__i386__) || defined(__x86_64__)
	__asm__ __volatile__("fnstcw %0" : "=m"(g_fpuControlWord)); // PORT: GNU asm
#endif
}

// FUNCTION: LEGORACERS2 0x4e7b40
void RestoreFpuControlWord()
{
#if defined(__i386__) || defined(__x86_64__)
	__asm__ __volatile__("fldcw %0" : : "m"(g_fpuControlWord)); // PORT: GNU asm
#endif
}

// FUNCTION: LEGORACERS2 0x4e7b50
void ShowErrorBox(const char* p_message)
{
	g_messageBoxOk = Platform::ErrorBox(p_message); // PORT: in the platform layer
}

// FUNCTION: LEGORACERS2 0x4e7b80
void BreakIntoDebugger()
{
	__builtin_debugtrap(); // PORT: was int 3
}

// FUNCTION: LEGORACERS2 0x4e7b90
void* AllocAligned(unsigned int p_size, unsigned int p_align)
{
	return (void*) (((size_t) calloc(1, p_size + p_align) + p_align - 1) & ~(size_t) (p_align - 1)); // PORT: was GlobalAlloc, zeroed
}

// STAND-IN: the original pulls one KERNEL32 import we have no caller for
// after WinMain and before the C start-up code; this unit (next to BreakIntoDebugger) is in that range. The linker
// discards it (/OPT:REF). Name, body and the import (OutputDebugStringA) are invented.
void DebugOutput(const char* p_text)
{
	fputs(p_text, stderr); // PORT: was OutputDebugStringA
}

// The LZ decompressor follows in the original unit (0x4e7bb0, inside 0x4e7ad0..0x4e7dd0).
// Control bits are consumed LSB first from 32-bit little-endian words.
#define READBITS() (((((src[3] << 8) + src[2]) << 8) + src[1]) << 8) + src[0]

#define NEXTBIT() 	count--; 	bits >>= 1; 	if (!count) { 		count = 32; 		bits = READBITS(); 		src += 4; 	}

// The head of a packed stream with a header.
struct sPackedHead {
	char m_Signature[0xc]; // UNSURE-NAME
	int m_headSize;   // 0x0c size of the data between the head and the packed bits
};

// LZ decompressor used for GAMEDATA.GTC chunks. Returns the end of the output.
// FUNCTION: LEGORACERS2 0x4e7bb0
unsigned char* Decompress(unsigned char* src, unsigned char* dst, int p_hasHeader)
{
	unsigned char* ref;
	unsigned int bits;
	unsigned short count;
	unsigned short len;

	if (p_hasHeader) {
		src += ((sPackedHead*) src)->m_headSize + 0x10;
	}

	bits = READBITS();
	src += 4;
	count = 32;

	for (;;) {
		if (!(bits & 1)) {
			*dst++ = *src++;
		}
		else {
			NEXTBIT();

			if (bits & 1) {
				len = *src++;
				len += *src++ << 8;
				ref = dst + (int) ((len >> 3) | 0xffffe000);
				len &= 7;

				if (len == 0) {
					len = *src++;

					if (len & 0x80) {
						ref -= 0x2000;
					}

					len &= 0x7f;

					if (len == 1) {
						return dst;
					}

					if (len == 0) {
						len = *src++;
						len += *src++ << 8;
					}
					else {
						len += 2;
					}
				}
				else {
					len += 2;
				}

				while (len--) {
					*dst++ = *ref++;
				}
			}
			else {
				ref = dst + (int) (*src++ | 0xffffff00);
				*dst++ = *ref++;
				*dst++ = *ref++;

				NEXTBIT();

				if (bits & 1) {
					*dst++ = *ref++;
					*dst++ = *ref++;
				}

				NEXTBIT();

				if (bits & 1) {
					*dst++ = *ref;
				}
			}
		}

		NEXTBIT();
	}
}
