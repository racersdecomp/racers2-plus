#ifndef MEMOPS_H
#define MEMOPS_H

// PORT: the original's hand-written rep stos / rep movs fill and copy (over a hundred places in the exe), as memset and
// memcpy. The value parameter is an int, like memset's.

#include <string.h>

inline void MemSet(void* p_dst, int p_val, int p_size)
{
	memset(p_dst, p_val, p_size); // PORT: was rep stos
}

inline void MemCopy(void* p_dst, const void* p_src, int p_size)
{
	memcpy(p_dst, p_src, p_size); // PORT: was rep movs
}

#endif // MEMOPS_H
