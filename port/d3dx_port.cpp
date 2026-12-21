// D3DXLoadSurfaceFromSurface without d3dx8.lib (a Visual C++ object library that needs its C runtime), as far as the game
// uses it: whole surfaces of one size, no filter, no palette, no colour key (cTexture upload, D3D Textures.cpp).
// Same format: copied. 16 / 32 bit RGB formats: converted. Compressed to or from another format: not supported (E_NOTIMPL).
#include <d3dx8tex.h>
#include <string.h>

namespace {

struct sFormat {
	D3DFORMAT m_Format;
	int m_Bytes;
	int m_Bits[4];  // alpha, red, green, blue
	int m_Shift[4];
};

const sFormat g_formats[] = {
	{D3DFMT_A8R8G8B8, 4, {8, 8, 8, 8}, {24, 16, 8, 0}}, {D3DFMT_X8R8G8B8, 4, {0, 8, 8, 8}, {24, 16, 8, 0}},
	{D3DFMT_R5G6B5, 2, {0, 5, 6, 5}, {0, 11, 5, 0}},    {D3DFMT_X1R5G5B5, 2, {0, 5, 5, 5}, {15, 10, 5, 0}},
	{D3DFMT_A1R5G5B5, 2, {1, 5, 5, 5}, {15, 10, 5, 0}}, {D3DFMT_A4R4G4B4, 2, {4, 4, 4, 4}, {12, 8, 4, 0}},
};

const sFormat* Find(D3DFORMAT p_format)
{
	for (unsigned int i = 0; i < sizeof(g_formats) / sizeof(g_formats[0]); i++) {
		if (g_formats[i].m_Format == p_format)
			return &g_formats[i];
	}
	return 0;
}

unsigned int Convert(unsigned int p_pixel, const sFormat& p_from, const sFormat& p_to)
{
	unsigned int out = 0;
	for (int c = 0; c < 4; c++) {
		if (!p_to.m_Bits[c])
			continue;
		unsigned int max = (1u << p_to.m_Bits[c]) - 1, v = max;
		if (p_from.m_Bits[c]) {
			unsigned int fromMax = (1u << p_from.m_Bits[c]) - 1;
			v = (((p_pixel >> p_from.m_Shift[c]) & fromMax) * max * 2 + fromMax) / (fromMax * 2);
		}
		out |= v << p_to.m_Shift[c];
	}
	return out;
}

} // namespace

extern "C" HRESULT WINAPI D3DXLoadSurfaceFromSurface(IDirect3DSurface8* p_dst, const PALETTEENTRY*, const RECT*,
	IDirect3DSurface8* p_src, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR)
{
	D3DSURFACE_DESC from, to;
	p_src->GetDesc(&from);
	p_dst->GetDesc(&to);
	if (from.Width != to.Width || from.Height != to.Height)
		return E_NOTIMPL;
	const sFormat* f = Find(from.Format);
	const sFormat* t = Find(to.Format);
	int rowBytes = from.Width * (f ? f->m_Bytes : 0), rows = from.Height;
	if (from.Format != to.Format) {
		if (!f || !t)
			return E_NOTIMPL;
	}
	else if (!f) {
		int block = from.Format == D3DFMT_DXT1 ? 8 : 16;
		if (from.Format != D3DFMT_DXT1 && from.Format != D3DFMT_DXT2 && from.Format != D3DFMT_DXT3 &&
			from.Format != D3DFMT_DXT4 && from.Format != D3DFMT_DXT5)
			return E_NOTIMPL;
		rowBytes = (from.Width + 3) / 4 * block;
		rows = (from.Height + 3) / 4;
	}
	D3DLOCKED_RECT s, d;
	HRESULT hr = p_src->LockRect(&s, 0, D3DLOCK_READONLY);
	if (FAILED(hr))
		return hr;
	hr = p_dst->LockRect(&d, 0, 0);
	if (FAILED(hr)) {
		p_src->UnlockRect();
		return hr;
	}
	for (int y = 0; y < rows; y++) {
		const unsigned char* sp = (const unsigned char*) s.pBits + y * s.Pitch;
		unsigned char* dp = (unsigned char*) d.pBits + y * d.Pitch;
		if (from.Format == to.Format) {
			memcpy(dp, sp, rowBytes);
			continue;
		}
		for (unsigned int x = 0; x < from.Width; x++) {
			unsigned int v = 0;
			memcpy(&v, sp + x * f->m_Bytes, f->m_Bytes);
			v = Convert(v, *f, *t);
			memcpy(dp + x * t->m_Bytes, &v, t->m_Bytes);
		}
	}
	p_dst->UnlockRect();
	p_src->UnlockRect();
	return D3D_OK;
}
