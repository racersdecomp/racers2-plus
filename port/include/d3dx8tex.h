// Stand-in for the DirectX 8 SDK's d3dx8tex.h: the one D3DX function the game calls (port/d3dx_port.cpp).
#ifndef PORT_D3DX8TEX_H
#define PORT_D3DX8TEX_H
#include <d3d8.h>
#define D3DX_FILTER_NONE 1
extern "C" HRESULT WINAPI D3DXLoadSurfaceFromSurface(IDirect3DSurface8* p_dst, const PALETTEENTRY* p_dstPal, const RECT* p_dstRect,
	IDirect3DSurface8* p_src, const PALETTEENTRY* p_srcPal, const RECT* p_srcRect, DWORD p_filter, D3DCOLOR p_colorKey);
#endif
