#ifndef GFX_PIXELS_H
#define GFX_PIXELS_H

#include "gfx/Types.h"

namespace gfx
{
// A whole picture into another of the same size, in memory (D3DXLoadSurfaceFromSurface without filter, palette or colour
// key). Formats are Direct3D 8's numbers. Same format: copied. 16 / 32 bit RGB formats: converted. To DXT1 / 3 / 5:
// compressed (not D3DX's compressor). -> false for anything else.
bool CopyPixels(const LockedRect& p_dst, int p_dstFormat, const LockedRect& p_src, int p_srcFormat,
				unsigned int p_width, unsigned int p_height);
} // namespace gfx

#endif // GFX_PIXELS_H
