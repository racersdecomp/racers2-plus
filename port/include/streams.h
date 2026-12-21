// Wrapper around the DirectShow base classes' streams.h (DirectX 8.0 SDK): combase.h defines InterlockedXXX overloads for
// volatile, but mingw-w64 has them as macros over compiler builtins. Plain functions here give combase.h its overloads.
#ifndef PORT_STREAMS_H
#define PORT_STREAMS_H
#include <windows.h>
#undef InterlockedIncrement
#undef InterlockedDecrement
#undef InterlockedExchange
static inline LONG WINAPI InterlockedIncrement(LONG* p_v) { return __sync_add_and_fetch(p_v, 1); }
static inline LONG WINAPI InterlockedDecrement(LONG* p_v) { return __sync_sub_and_fetch(p_v, 1); }
static inline LONG InterlockedExchange(LONG* p_v, LONG p_new) { return __atomic_exchange_n(p_v, p_new, __ATOMIC_SEQ_CST); }
#include_next <streams.h>
#endif
