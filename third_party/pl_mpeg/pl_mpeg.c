/* The implementation of pl_mpeg.h. No stdio (the game opens its files through platform/) and SDL's heap, which is safe
   from the mixer's thread. */
#include <SDL3/SDL_stdinc.h>

#define PLM_NO_STDIO
#define PLM_MALLOC(sz) SDL_malloc(sz)
#define PLM_REALLOC(p, sz) SDL_realloc(p, sz)
#define PLM_FREE(p) SDL_free(p)
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
