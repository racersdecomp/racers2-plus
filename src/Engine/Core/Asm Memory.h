#ifndef ASMMEM_H
#define ASMMEM_H

// PORT: plain library calls (the original had hand-written rep movs / stos sequences here)
#include <string.h>
#define COPY_ASM(p_dst, p_src, p_count, p_label) memcpy((void*) (p_dst), (const void*) (p_src), (p_count));
#define COPY_VARS(p_dst, p_src, p_count, p_label) memcpy((void*) (p_dst), (const void*) (p_src), (p_count));
#define FILL_MEMORY(p_dst, p_value, p_size, p_label) memset((void*) (p_dst), (p_value), (p_size));
#define ZERO_VARS(p_dst, p_size, p_label) memset((void*) (p_dst), 0, (p_size));
#define LR2_DEAD_DEBUG_ASM()

#endif // ASMMEM_H
