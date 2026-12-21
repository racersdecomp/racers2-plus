// D3DXLoadSurfaceFromSurface without d3dx8.lib (a Visual C++ object library that needs its C runtime), as far as the game
// uses it: whole surfaces of one size, no filter, no palette, no colour key (cTexture upload, D3D Textures.cpp).
// Same format: copied. 16 / 32 bit RGB formats: converted. To DXT1 / 3 / 5: compressed (not D3DX's compressor, so the texels
// differ slightly from the original's). From a compressed format to another one: not supported (E_NOTIMPL).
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

bool IsDxt(D3DFORMAT p_format)
{
	return p_format == D3DFMT_DXT1 || p_format == D3DFMT_DXT2 || p_format == D3DFMT_DXT3 || p_format == D3DFMT_DXT4 ||
		   p_format == D3DFMT_DXT5;
}

int Channel(unsigned int p_argb, int p_shift) { return (p_argb >> p_shift) & 0xff; }

unsigned short To565(const int* p_rgb)
{
	return (unsigned short) (((p_rgb[0] * 31 + 127) / 255 << 11) | ((p_rgb[1] * 63 + 127) / 255 << 5) |
							 ((p_rgb[2] * 31 + 127) / 255));
}

// The 8-byte colour block: end points from the corners of the texels' colour box, each texel the nearest of the palette.
// p_punch (DXT1): texels with alpha below one half are transparent.
void ColourBlock(const unsigned int* p_texels, bool p_punch, unsigned char* p_out)
{
	int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
	bool hole = false;
	for (int i = 0; i < 16; i++) {
		if (p_punch && Channel(p_texels[i], 24) < 128) {
			hole = true;
			continue;
		}
		for (int c = 0; c < 3; c++) {
			int v = Channel(p_texels[i], 16 - c * 8);
			lo[c] = v < lo[c] ? v : lo[c];
			hi[c] = v > hi[c] ? v : hi[c];
		}
	}
	unsigned short c0 = To565(hi), c1 = To565(lo);
	// c0 > c1 selects four colours, c0 <= c1 three and a transparent one
	if (hole ? c0 > c1 : c0 < c1) {
		unsigned short t = c0;
		c0 = c1;
		c1 = t;
	}
	int pal[4][3];
	for (int e = 0; e < 2; e++) {
		unsigned short v = e ? c1 : c0;
		pal[e][0] = (v >> 11) * 255 / 31;
		pal[e][1] = ((v >> 5) & 63) * 255 / 63;
		pal[e][2] = (v & 31) * 255 / 31;
	}
	int n = c0 > c1 ? 4 : 3;
	for (int c = 0; c < 3; c++) {
		pal[2][c] = n == 4 ? (2 * pal[0][c] + pal[1][c]) / 3 : (pal[0][c] + pal[1][c]) / 2;
		pal[3][c] = (pal[0][c] + 2 * pal[1][c]) / 3;
	}
	unsigned int bits = 0;
	for (int i = 0; i < 16; i++) {
		int best = 3, err = 0x7fffffff;
		if (!hole || Channel(p_texels[i], 24) >= 128) {
			for (int k = 0; k < n; k++) {
				int e = 0;
				for (int c = 0; c < 3; c++) {
					int d = Channel(p_texels[i], 16 - c * 8) - pal[k][c];
					e += d * d;
				}
				if (e < err) {
					err = e;
					best = k;
				}
			}
		}
		bits |= (unsigned int) best << (i * 2);
	}
	memcpy(p_out, &c0, 2);
	memcpy(p_out + 2, &c1, 2);
	memcpy(p_out + 4, &bits, 4);
}

// DXT2 / DXT3: four bits of alpha per texel. DXT4 / DXT5: two end points and three bits per texel.
void AlphaBlock(const unsigned int* p_texels, bool p_interpolated, unsigned char* p_out)
{
	unsigned __int64 bits = 0;
	if (!p_interpolated) {
		for (int i = 0; i < 16; i++)
			bits |= (unsigned __int64) ((Channel(p_texels[i], 24) * 15 + 127) / 255) << (i * 4);
		memcpy(p_out, &bits, 8);
		return;
	}
	int lo = 255, hi = 0;
	for (int i = 0; i < 16; i++) {
		int a = Channel(p_texels[i], 24);
		lo = a < lo ? a : lo;
		hi = a > hi ? a : hi;
	}
	for (int i = 0; i < 16 && hi > lo; i++) {
		int step = ((hi - Channel(p_texels[i], 24)) * 7 + (hi - lo) / 2) / (hi - lo); // 0 = hi ... 7 = lo
		bits |= (unsigned __int64) (step == 0 ? 0 : step == 7 ? 1 : step + 1) << (i * 3);
	}
	p_out[0] = (unsigned char) hi;
	p_out[1] = (unsigned char) lo;
	memcpy(p_out + 2, &bits, 6);
}

void Compress(const D3DLOCKED_RECT& p_src, const sFormat& p_from, const D3DLOCKED_RECT& p_dst, D3DFORMAT p_to,
	unsigned int p_width, unsigned int p_height)
{
	const sFormat& argb = g_formats[0];
	int block = p_to == D3DFMT_DXT1 ? 8 : 16;
	for (unsigned int by = 0; by < (p_height + 3) / 4; by++) {
		for (unsigned int bx = 0; bx < (p_width + 3) / 4; bx++) {
			unsigned int texels[16];
			for (int i = 0; i < 16; i++) { // levels smaller than a block repeat their edge
				unsigned int x = bx * 4 + i % 4, y = by * 4 + i / 4;
				x = x < p_width ? x : p_width - 1;
				y = y < p_height ? y : p_height - 1;
				unsigned int v = 0;
				memcpy(&v, (const unsigned char*) p_src.pBits + y * p_src.Pitch + x * p_from.m_Bytes, p_from.m_Bytes);
				texels[i] = Convert(v, p_from, argb);
			}
			unsigned char* out = (unsigned char*) p_dst.pBits + by * p_dst.Pitch + bx * block;
			if (p_to != D3DFMT_DXT1) {
				AlphaBlock(texels, p_to == D3DFMT_DXT4 || p_to == D3DFMT_DXT5, out);
				out += 8;
			}
			ColourBlock(texels, p_to == D3DFMT_DXT1, out);
		}
	}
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
	bool compress = f && IsDxt(to.Format);
	if (from.Format != to.Format) {
		if (!compress && (!f || !t))
			return E_NOTIMPL;
	}
	else if (!f) {
		int block = from.Format == D3DFMT_DXT1 ? 8 : 16;
		if (!IsDxt(from.Format))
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
	if (compress) {
		Compress(s, *f, d, to.Format, from.Width, from.Height);
		rows = 0;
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
