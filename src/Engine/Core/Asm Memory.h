#ifndef ASMMEM_H
#define ASMMEM_H

#ifdef __clang__ // PORT: plain library calls; the assembly forms below are for Visual C++ 6.0
#include <string.h>
#define COPY_ASM(p_dst, p_src, p_count, p_label) memcpy((void*) (p_dst), (const void*) (p_src), (p_count));
#define COPY_VARS(p_dst, p_src, p_count, p_label) memcpy((void*) (p_dst), (const void*) (p_src), (p_count));
#define FILL_MEMORY(p_dst, p_value, p_size, p_label) memset((void*) (p_dst), (p_value), (p_size));
#define ZERO_VARS(p_dst, p_size, p_label) memset((void*) (p_dst), 0, (p_size));
#define LR2_DEAD_DEBUG_ASM()
#else

// Hand-written copy / fill sequences. The original has these with the source and byte count in
// block-scoped locals and the destination in a function-level local that the asm names directly
// (so it lives in memory, which also forces an ebp frame); a macro is the only shape that gives
// that. p_dst must be a plain local variable name. p_label makes the asm labels unique when a
// function uses the macro more than once.
#define COPY_ASM(p_dst, p_src, p_count, p_label)                                                  \
	{                                                                                              \
		int copyCount = (p_count);                                                                 \
		const void* copySrc = (p_src);                                                             \
		__asm mov edx, copyCount __asm mov edi, p_dst __asm mov ecx, edx __asm mov esi, copySrc    \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep movsd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep movsb                \
		__asm p_label##_done:                                                                      \
	}

// Same, with the source and count in function-level variables named by the caller (p_src may be
// "this").
#define COPY_VARS(p_dst, p_src, p_count, p_label)                                                 	{                                                                                              		__asm mov edx, p_count __asm mov edi, p_dst __asm mov ecx, edx __asm mov esi, p_src        		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep movsd __asm p_label##_bytes:        		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep movsb                		__asm p_label##_done:                                                                      	}

#define FILL_MEMORY(p_dst, p_value, p_size, p_label)                                              \
	{                                                                                              \
		void* fillDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov ecx, p_value __asm and ecx, 0xff __asm mov eax, ecx       \
		__asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8     \
		__asm or eax, ecx __asm mov ecx, edx __asm mov edi, fillDst __asm shr ecx, 2              \
		__asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes: __asm mov ecx, edx      \
		__asm and ecx, 3 __asm je p_label##_done __asm rep stosb __asm p_label##_done:             \
	}

// Zero fill: the byte count in a variable, the destination in a function-level local named by the asm
// (0x4f3100: `mov eax, 0`, not the byte-pattern build of FILL_MEMORY).
#define ZERO_VARS(p_dst, p_size, p_label)                                                         \
	{                                                                                              \
		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, p_dst             \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                \
		__asm p_label##_done:                                                                      \
	}

// NECESSARY MATCH-ONLY (asmf1/asm2, user 2026-12-07): the original contained asm the optimizer deleted; it forces
// an ebp frame (c2 function flag bit0, VC6 layout rule H). Its content is unrecoverable.
#define LR2_DEAD_DEBUG_ASM() if (0) { __asm int 3 }

#endif // __clang__

#endif // ASMMEM_H
