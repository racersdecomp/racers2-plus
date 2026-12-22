// D3DXLoadSurfaceFromSurface without d3dx8.lib (a Visual C++ object library that needs its C runtime), as far as the game
// uses it: whole surfaces of one size, no filter, no palette, no colour key (cTexture upload, D3D Textures.cpp). The
// pixels are gfx/Pixels.cpp's work.
#include "gfx/Pixels.h"

#include <d3dx8tex.h>

extern "C" HRESULT WINAPI D3DXLoadSurfaceFromSurface(IDirect3DSurface8* p_dst, const PALETTEENTRY*, const RECT*,
	IDirect3DSurface8* p_src, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR)
{
	D3DSURFACE_DESC from, to;
	p_src->GetDesc(&from);
	p_dst->GetDesc(&to);
	if (from.Width != to.Width || from.Height != to.Height)
		return E_NOTIMPL;
	D3DLOCKED_RECT s, d;
	HRESULT hr = p_src->LockRect(&s, 0, D3DLOCK_READONLY);
	if (FAILED(hr))
		return hr;
	hr = p_dst->LockRect(&d, 0, 0);
	if (FAILED(hr)) {
		p_src->UnlockRect();
		return hr;
	}
	const gfx::LockedRect source = {s.Pitch, s.pBits}, dest = {d.Pitch, d.pBits};
	bool done = gfx::CopyPixels(dest, to.Format, source, from.Format, from.Width, from.Height);
	p_dst->UnlockRect();
	p_src->UnlockRect();
	return done ? D3D_OK : E_NOTIMPL;
}
