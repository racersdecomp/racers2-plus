// gfx::Device on Direct3D 8, one call each.

#include "gfx/Device.h"

#include <d3d8.h>
#include <d3dx8tex.h>
#include <stddef.h>
#include <stdlib.h>

// gfx/Types.h has Direct3D 8's layouts: the calls below only cast.
#define LAYOUT(ours, theirs, last) \
	static_assert(sizeof(gfx::ours) == sizeof(theirs) && offsetof(gfx::ours, last) == offsetof(theirs, last), #ours)
LAYOUT(AdapterIdentifier, D3DADAPTER_IDENTIFIER8, WHQLLevel);
LAYOUT(Caps, D3DCAPS8, MaxPixelShaderValue);
LAYOUT(ColourValue, D3DCOLORVALUE, a);
LAYOUT(DisplayMode, D3DDISPLAYMODE, Format);
LAYOUT(Light, D3DLIGHT8, Phi);
LAYOUT(LockedRect, D3DLOCKED_RECT, pBits);
LAYOUT(Material, D3DMATERIAL8, Power);
LAYOUT(Matrix, D3DMATRIX, _44);
LAYOUT(PresentParams, D3DPRESENT_PARAMETERS, FullScreen_PresentationInterval);
LAYOUT(SurfaceDesc, D3DSURFACE_DESC, Height);
LAYOUT(Viewport, D3DVIEWPORT8, MaxZ);
#undef LAYOUT

namespace
{
using namespace gfx;

inline D3DCAPS8* Native(Caps* p_caps)
{
	return reinterpret_cast<D3DCAPS8*>(p_caps);
}
inline D3DADAPTER_IDENTIFIER8* Native(AdapterIdentifier* p_id)
{
	return reinterpret_cast<D3DADAPTER_IDENTIFIER8*>(p_id);
}
inline D3DDISPLAYMODE* Native(DisplayMode* p_mode)
{
	return reinterpret_cast<D3DDISPLAYMODE*>(p_mode);
}
inline D3DPRESENT_PARAMETERS* Native(PresentParams* p_params)
{
	return reinterpret_cast<D3DPRESENT_PARAMETERS*>(p_params);
}
inline const D3DVIEWPORT8* Native(const Viewport* p_viewport)
{
	return reinterpret_cast<const D3DVIEWPORT8*>(p_viewport);
}
inline const D3DMATRIX* Native(const Matrix* p_matrix)
{
	return reinterpret_cast<const D3DMATRIX*>(p_matrix);
}
inline const D3DMATERIAL8* Native(const Material* p_material)
{
	return reinterpret_cast<const D3DMATERIAL8*>(p_material);
}
inline const D3DLIGHT8* Native(const Light* p_light)
{
	return reinterpret_cast<const D3DLIGHT8*>(p_light);
}
inline IDirect3DVertexBuffer8* Native(VertexBuffer* p_buffer)
{
	return reinterpret_cast<IDirect3DVertexBuffer8*>(p_buffer);
}
inline IDirect3DIndexBuffer8* Native(IndexBuffer* p_buffer)
{
	return reinterpret_cast<IDirect3DIndexBuffer8*>(p_buffer);
}
inline IDirect3DBaseTexture8* Native(Texture* p_texture)
{
	return reinterpret_cast<IDirect3DBaseTexture8*>(p_texture);
}
inline IDirect3DSurface8* Native(Surface* p_surface)
{
	return reinterpret_cast<IDirect3DSurface8*>(p_surface);
}

// LR2_GFX_UNLIT=1 (tools/port.py frames): no lighting, specular or second stage, in this backend as in the SDL one.
int Unlit()
{
	static int s_unlit = -1;
	if (s_unlit < 0) {
		const char* value = getenv("LR2_GFX_UNLIT");
		s_unlit = value && value[0] == '1';
	}
	return s_unlit;
}

class cD3D8Device : public Device {
public:
	virtual void* Open()
	{
		m_d3d = Direct3DCreate8(D3D_SDK_VERSION);
		return m_d3d;
	}
	virtual void Close()
	{
		m_d3d->Release();
		m_d3d = 0;
	}
	virtual unsigned int GetAdapterCount() { return m_d3d->GetAdapterCount(); }
	virtual Result GetDeviceCaps(unsigned int p_adapter, Caps* p_caps)
	{
		return m_d3d->GetDeviceCaps(p_adapter, D3DDEVTYPE_HAL, Native(p_caps));
	}
	virtual Result GetAdapterIdentifier(unsigned int p_adapter, unsigned long p_flags, AdapterIdentifier* p_id)
	{
		return m_d3d->GetAdapterIdentifier(p_adapter, p_flags, Native(p_id));
	}
	virtual Result GetAdapterDisplayMode(unsigned int p_adapter, DisplayMode* p_mode)
	{
		return m_d3d->GetAdapterDisplayMode(p_adapter, Native(p_mode));
	}
	virtual unsigned int GetAdapterModeCount(unsigned int p_adapter) { return m_d3d->GetAdapterModeCount(p_adapter); }
	virtual Result EnumAdapterModes(unsigned int p_adapter, unsigned int p_index, DisplayMode* p_mode)
	{
		return m_d3d->EnumAdapterModes(p_adapter, p_index, Native(p_mode));
	}
	virtual Result CheckDeviceFormat(unsigned int p_adapter, int p_adapterFormat, unsigned long p_usage,
									 int p_resourceType, int p_format)
	{
		return m_d3d->CheckDeviceFormat(p_adapter, D3DDEVTYPE_HAL, (D3DFORMAT) p_adapterFormat, p_usage,
										(D3DRESOURCETYPE) p_resourceType, (D3DFORMAT) p_format);
	}
	virtual Result CheckDeviceMultiSampleType(unsigned int p_adapter, int p_format, int p_windowed, int p_type)
	{
		return m_d3d->CheckDeviceMultiSampleType(p_adapter, D3DDEVTYPE_HAL, (D3DFORMAT) p_format, p_windowed,
												 (D3DMULTISAMPLE_TYPE) p_type);
	}
	virtual Result CreateDevice(unsigned int p_adapter, void* p_window, unsigned long p_behaviour,
								PresentParams* p_params, void** p_native)
	{
		Result result = m_d3d->CreateDevice(p_adapter, D3DDEVTYPE_HAL, (HWND) p_window, p_behaviour, Native(p_params),
											&m_device);
		if (m_device && Unlit()) {
			m_device->SetRenderState(D3DRS_LIGHTING, 0);
		}
		*p_native = m_device;
		return result;
	}
	virtual void ReleaseDevice()
	{
		m_device->Release();
		m_device = 0;
	}
	virtual Result TestCooperativeLevel() { return m_device->TestCooperativeLevel(); }
	virtual Result Reset(PresentParams* p_params) { return m_device->Reset(Native(p_params)); }
	virtual unsigned int GetAvailableTextureMem() { return m_device->GetAvailableTextureMem(); }

	virtual Result BeginScene() { return m_device->BeginScene(); }
	virtual Result EndScene() { return m_device->EndScene(); }
	virtual Result Clear(unsigned long p_flags, unsigned long p_colour, float p_z, unsigned long p_stencil)
	{
		return m_device->Clear(0, NULL, p_flags, p_colour, p_z, p_stencil);
	}
	virtual Result Present() { return m_device->Present(0, 0, 0, 0); }
	virtual Result SetViewport(const Viewport* p_viewport) { return m_device->SetViewport(Native(p_viewport)); }
	virtual Result GetRenderTarget(Surface** p_surface)
	{
		return m_device->GetRenderTarget(reinterpret_cast<IDirect3DSurface8**>(p_surface));
	}
	virtual Result GetDepthStencilSurface(Surface** p_surface)
	{
		return m_device->GetDepthStencilSurface(reinterpret_cast<IDirect3DSurface8**>(p_surface));
	}
	virtual Result SetRenderTarget(Surface* p_colour, Surface* p_depth)
	{
		return m_device->SetRenderTarget(Native(p_colour), Native(p_depth));
	}

	virtual Result SetRenderState(int p_state, unsigned long p_value)
	{
		if (Unlit() && (p_state == D3DRS_LIGHTING || p_state == D3DRS_SPECULARENABLE)) {
			p_value = 0;
		}
		return m_device->SetRenderState((D3DRENDERSTATETYPE) p_state, p_value);
	}
	virtual Result SetTextureStageState(unsigned long p_stage, int p_type, unsigned long p_value)
	{
		if (Unlit() && p_stage == 1 && p_type == D3DTSS_COLOROP) {
			p_value = D3DTOP_DISABLE;
		}
		return m_device->SetTextureStageState(p_stage, (D3DTEXTURESTAGESTATETYPE) p_type, p_value);
	}
	virtual Result SetTransform(int p_state, const Matrix* p_matrix)
	{
		return m_device->SetTransform((D3DTRANSFORMSTATETYPE) p_state, Native(p_matrix));
	}
	virtual Result SetMaterial(const Material* p_material) { return m_device->SetMaterial(Native(p_material)); }
	virtual Result SetLight(unsigned long p_index, const Light* p_light) { return m_device->SetLight(p_index, Native(p_light)); }
	virtual Result LightEnable(unsigned long p_index, int p_enable) { return m_device->LightEnable(p_index, p_enable); }
	virtual Result SetTexture(unsigned long p_stage, Texture* p_texture)
	{
		return m_device->SetTexture(p_stage, Native(p_texture));
	}
	virtual Result SetVertexShader(unsigned long p_fvf) { return m_device->SetVertexShader(p_fvf); }
	virtual Result SetStreamSource(unsigned int p_stream, VertexBuffer* p_buffer, unsigned int p_stride)
	{
		return m_device->SetStreamSource(p_stream, Native(p_buffer), p_stride);
	}
	virtual Result SetIndices(IndexBuffer* p_buffer, unsigned int p_baseVertex)
	{
		return m_device->SetIndices(Native(p_buffer), p_baseVertex);
	}
	virtual Result ValidateDevice(unsigned long* p_passes) { return m_device->ValidateDevice(p_passes); }

	virtual Result DrawPrimitiveUP(int p_type, unsigned int p_count, const void* p_vertices, unsigned int p_stride)
	{
		return m_device->DrawPrimitiveUP((D3DPRIMITIVETYPE) p_type, p_count, p_vertices, p_stride);
	}
	virtual Result DrawIndexedPrimitive(int p_type, unsigned int p_minIndex, unsigned int p_numVertices,
										unsigned int p_startIndex, unsigned int p_count)
	{
		return m_device->DrawIndexedPrimitive((D3DPRIMITIVETYPE) p_type, p_minIndex, p_numVertices, p_startIndex,
											  p_count);
	}
	virtual Result ProcessVertices(unsigned int p_source, unsigned int p_dest, unsigned int p_count,
								   VertexBuffer* p_destBuffer, unsigned long p_flags)
	{
		return m_device->ProcessVertices(p_source, p_dest, p_count, Native(p_destBuffer), p_flags);
	}

	virtual Result CreateVertexBuffer(unsigned int p_length, unsigned long p_usage, unsigned long p_fvf, int p_pool,
									  VertexBuffer** p_buffer)
	{
		return m_device->CreateVertexBuffer(p_length, p_usage, p_fvf, (D3DPOOL) p_pool,
											reinterpret_cast<IDirect3DVertexBuffer8**>(p_buffer));
	}
	virtual Result LockVertexBuffer(VertexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
									unsigned char** p_data, unsigned long p_flags)
	{
		return Native(p_buffer)->Lock(p_offset, p_size, p_data, p_flags);
	}
	virtual Result UnlockVertexBuffer(VertexBuffer* p_buffer) { return Native(p_buffer)->Unlock(); }
	virtual unsigned long ReleaseVertexBuffer(VertexBuffer* p_buffer) { return Native(p_buffer)->Release(); }
	virtual Result CreateIndexBuffer(unsigned int p_length, unsigned long p_usage, int p_format, int p_pool,
									 IndexBuffer** p_buffer)
	{
		return m_device->CreateIndexBuffer(p_length, p_usage, (D3DFORMAT) p_format, (D3DPOOL) p_pool,
										   reinterpret_cast<IDirect3DIndexBuffer8**>(p_buffer));
	}
	virtual Result LockIndexBuffer(IndexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
								   unsigned char** p_data, unsigned long p_flags)
	{
		return Native(p_buffer)->Lock(p_offset, p_size, p_data, p_flags);
	}
	virtual Result UnlockIndexBuffer(IndexBuffer* p_buffer) { return Native(p_buffer)->Unlock(); }
	virtual unsigned long ReleaseIndexBuffer(IndexBuffer* p_buffer) { return Native(p_buffer)->Release(); }

	virtual Result CreateTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels,
								 unsigned long p_usage, int p_format, int p_pool, Texture** p_texture)
	{
		return m_device->CreateTexture(p_width, p_height, p_levels, p_usage, (D3DFORMAT) p_format, (D3DPOOL) p_pool,
									   reinterpret_cast<IDirect3DTexture8**>(p_texture));
	}
	virtual Result CreateCubeTexture(unsigned int p_edge, unsigned int p_levels, unsigned long p_usage, int p_format,
									 int p_pool, Texture** p_texture)
	{
		return m_device->CreateCubeTexture(p_edge, p_levels, p_usage, (D3DFORMAT) p_format, (D3DPOOL) p_pool,
										   reinterpret_cast<IDirect3DCubeTexture8**>(p_texture));
	}
	virtual Result UpdateTexture(Texture* p_source, Texture* p_dest)
	{
		return m_device->UpdateTexture(Native(p_source), Native(p_dest));
	}
	virtual unsigned long ReleaseTexture(Texture* p_texture) { return Native(p_texture)->Release(); }
	virtual Result AddDirtyRect(Texture* p_texture)
	{
		return static_cast<IDirect3DTexture8*>(Native(p_texture))->AddDirtyRect(NULL);
	}
	virtual Result AddCubeDirtyRect(Texture* p_texture, int p_face)
	{
		return static_cast<IDirect3DCubeTexture8*>(Native(p_texture))->AddDirtyRect((D3DCUBEMAP_FACES) p_face, NULL);
	}
	virtual Result GetSurfaceLevel(Texture* p_texture, unsigned int p_level, Surface** p_surface)
	{
		return static_cast<IDirect3DTexture8*>(Native(p_texture))
			->GetSurfaceLevel(p_level, reinterpret_cast<IDirect3DSurface8**>(p_surface));
	}
	virtual Result GetCubeMapSurface(Texture* p_texture, int p_face, unsigned int p_level, Surface** p_surface)
	{
		return static_cast<IDirect3DCubeTexture8*>(Native(p_texture))
			->GetCubeMapSurface((D3DCUBEMAP_FACES) p_face, p_level,
								reinterpret_cast<IDirect3DSurface8**>(p_surface));
	}
	virtual Result LockSurface(Surface* p_surface, LockedRect* p_locked, const Rect* p_rect, unsigned long p_flags)
	{
		return Native(p_surface)->LockRect(reinterpret_cast<D3DLOCKED_RECT*>(p_locked), p_rect, p_flags);
	}
	virtual Result UnlockSurface(Surface* p_surface) { return Native(p_surface)->UnlockRect(); }
	virtual Result GetSurfaceDesc(Surface* p_surface, SurfaceDesc* p_desc) { return Native(p_surface)->GetDesc(reinterpret_cast<D3DSURFACE_DESC*>(p_desc)); }
	virtual unsigned long ReleaseSurface(Surface* p_surface) { return Native(p_surface)->Release(); }
	virtual Result LoadSurface(Surface* p_dest, Surface* p_source, unsigned long p_filter)
	{
		return D3DXLoadSurfaceFromSurface(Native(p_dest), NULL, NULL, Native(p_source), NULL, NULL, p_filter, 0);
	}
	virtual Result CreateImageSurface(unsigned int p_width, unsigned int p_height, int p_format, Surface** p_surface)
	{
		return m_device->CreateImageSurface(p_width, p_height, (D3DFORMAT) p_format,
											reinterpret_cast<IDirect3DSurface8**>(p_surface));
	}
	virtual Result GetFrontBuffer(Surface* p_surface) { return m_device->GetFrontBuffer(Native(p_surface)); }

private:
	// No constructor: the object is initialised before any static constructor runs (the pointers start at 0).
	IDirect3D8* m_d3d;
	IDirect3DDevice8* m_device;
};

cD3D8Device g_device;
} // namespace

gfx::Device* gfx::GetD3D8Device()
{
	return &g_device;
}
