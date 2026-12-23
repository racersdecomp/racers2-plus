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

#ifdef __EMSCRIPTEN__
// After each present: until the browser wants the next picture. After, not before: the game then reads the keys and draws within the
// refresh that shows it; the other way round each picture lay finished for a whole refresh.
void WaitForScreen();
#endif
} // namespace gfx

#endif // GFX_FRAME_H
