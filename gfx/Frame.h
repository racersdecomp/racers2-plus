#ifndef GFX_FRAME_H
#define GFX_FRAME_H

#include "gfx/Types.h"

namespace gfx
{
// The backends without Direct3D call this once at each present, before the picture is shown, with their own count of
// presents. -> the frame's number for the frame dumps. The test harness replaces it at its entry point (the Direct3D
// backend's frames it sees at IDirect3DDevice8::Present): the game's clock moves and the state is traced there, and
// while a movie plays the number has the high bit set and counts movie pictures.
ULong FrameBoundary(ULong p_frame);
} // namespace gfx

#endif // GFX_FRAME_H
