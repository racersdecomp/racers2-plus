// One compilation unit (0x4a2110 - 0x4a2180). It opens with the compiler-generated dynamic
// initialiser of maths.h's TWOPI (0x4a2110 jmp -> 0x4a2120: this unit's copy at 0x578884 =
// pi + pi, with this unit's pi at 0x53522c), so the unit includes maths.h first. The unit at
// 0x4a2190 (filewrap.cpp) and the one at 0x4a2db0 open the same way.
#include "Engine/Core/maths.h"
#include "Engine/Core/Misc.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 sFileName::IsTemporary is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (64 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int sFileName::IsTemporary() const
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 sFileName::MakeNamePermanent is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void sFileName::MakeNamePermanent()
{
	volatile int fill;

	rand(); rand();
	fill++;
}

// FUNCTION: LEGORACERS2 0x4a2130
String24::String24(const char* p_name)
{
	memset(Name, 0, sizeof(Name));
	strcpy(Name, p_name);
}

// FUNCTION: LEGORACERS2 0x4a2170 FOLDED
String24::String24()
{
	memset(Name, 0, sizeof(Name));
}

// PS2 MyStringPrintf (Misc.cpp): formats into a static buffer. Nothing calls it, so the function is gone at
// link time; its buffer stays in this unit's .bss (0x578784, before the 2 pi copy). Size from that layout. UNSURE-SIZE
char* MyStringPrintf(const char* p_format, ...)
{
	static char String[256];
	va_list args;

	va_start(args, p_format);
	vsprintf(String, p_format, args);
	return String;
}

extern "C" int __cdecl rand(void); // for the stand-ins
