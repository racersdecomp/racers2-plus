#ifndef GFX_DEVICE_H
#define GFX_DEVICE_H

// The graphics device below cDisplay (GRAPHICS.md 3.1). The game makes every graphics call through gfx::Device;
// gfx/DeviceD3D8.cpp forwards each one to Direct3D 8 one to one. Numbers (states, formats, usage, lock flags, FVF codes,
// results) are Direct3D 8's. No Direct3D header here.

// Step 1: the structures are Direct3D 8's own, by their tag names, so that callers pass what they already have. Step 2
// gives these names definitions of the same layout.
struct _D3DADAPTER_IDENTIFIER8;
struct _D3DCAPS8;
struct _D3DDISPLAYMODE;
struct _D3DLIGHT8;
struct _D3DLOCKED_RECT;
struct _D3DMATERIAL8;
struct _D3DMATRIX;
struct _D3DPRESENT_PARAMETERS_;
struct _D3DSURFACE_DESC;
struct _D3DVIEWPORT8;
struct tagRECT;

namespace gfx
{
typedef ::_D3DADAPTER_IDENTIFIER8 AdapterIdentifier;
typedef ::_D3DCAPS8 Caps;
typedef ::_D3DDISPLAYMODE DisplayMode;
typedef ::_D3DLIGHT8 Light;
typedef ::_D3DLOCKED_RECT LockedRect;
typedef ::_D3DMATERIAL8 Material;
typedef ::_D3DMATRIX Matrix;
typedef ::_D3DPRESENT_PARAMETERS_ PresentParams;
typedef ::_D3DSURFACE_DESC SurfaceDesc;
typedef ::_D3DVIEWPORT8 Viewport;
typedef ::tagRECT Rect;

typedef long Result; // HRESULT: 0 is success

// Resources, owned by the device.
struct VertexBuffer;
struct IndexBuffer;
struct Texture; // 2D or cube
struct Surface; // one level of a texture, or a render / depth target

class Device {
public:
	// Life. Open returns the backend's object (0 on failure), CreateDevice writes its device: callers only test them
	// for 0.
	virtual void* Open() = 0;
	virtual void Close() = 0;
	virtual unsigned int GetAdapterCount() = 0;
	virtual Result GetDeviceCaps(unsigned int p_adapter, Caps* p_caps) = 0;
	virtual Result GetAdapterIdentifier(unsigned int p_adapter, unsigned long p_flags, AdapterIdentifier* p_id) = 0;
	virtual Result GetAdapterDisplayMode(unsigned int p_adapter, DisplayMode* p_mode) = 0;
	virtual unsigned int GetAdapterModeCount(unsigned int p_adapter) = 0;
	virtual Result EnumAdapterModes(unsigned int p_adapter, unsigned int p_index, DisplayMode* p_mode) = 0;
	virtual Result CheckDeviceFormat(unsigned int p_adapter, int p_adapterFormat, unsigned long p_usage,
									 int p_resourceType, int p_format) = 0;
	virtual Result CheckDeviceMultiSampleType(unsigned int p_adapter, int p_format, int p_windowed, int p_type) = 0;
	virtual Result CreateDevice(unsigned int p_adapter, void* p_window, unsigned long p_behaviour,
								PresentParams* p_params, void** p_native) = 0;
	virtual void ReleaseDevice() = 0;
	virtual Result TestCooperativeLevel() = 0;
	virtual Result Reset(PresentParams* p_params) = 0;
	virtual unsigned int GetAvailableTextureMem() = 0;

	// Frame.
	virtual Result BeginScene() = 0;
	virtual Result EndScene() = 0;
	virtual Result Clear(unsigned long p_flags, unsigned long p_colour, float p_z, unsigned long p_stencil) = 0;
	virtual Result Present() = 0;
	virtual Result SetViewport(const Viewport* p_viewport) = 0;
	virtual Result GetRenderTarget(Surface** p_surface) = 0;
	virtual Result GetDepthStencilSurface(Surface** p_surface) = 0;
	virtual Result SetRenderTarget(Surface* p_colour, Surface* p_depth) = 0;

	// State.
	virtual Result SetRenderState(int p_state, unsigned long p_value) = 0;
	virtual Result SetTextureStageState(unsigned long p_stage, int p_type, unsigned long p_value) = 0;
	virtual Result SetTransform(int p_state, const Matrix* p_matrix) = 0;
	virtual Result SetMaterial(const Material* p_material) = 0;
	virtual Result SetLight(unsigned long p_index, const Light* p_light) = 0;
	virtual Result LightEnable(unsigned long p_index, int p_enable) = 0;
	virtual Result SetTexture(unsigned long p_stage, Texture* p_texture) = 0;
	virtual Result SetVertexShader(unsigned long p_fvf) = 0;
	virtual Result SetStreamSource(unsigned int p_stream, VertexBuffer* p_buffer, unsigned int p_stride) = 0;
	virtual Result SetIndices(IndexBuffer* p_buffer, unsigned int p_baseVertex) = 0;
	virtual Result ValidateDevice(unsigned long* p_passes) = 0;

	// Draws.
	virtual Result DrawPrimitiveUP(int p_type, unsigned int p_count, const void* p_vertices, unsigned int p_stride) = 0;
	virtual Result DrawIndexedPrimitive(int p_type, unsigned int p_minIndex, unsigned int p_numVertices,
										unsigned int p_startIndex, unsigned int p_count) = 0;
	virtual Result ProcessVertices(unsigned int p_source, unsigned int p_dest, unsigned int p_count,
								   VertexBuffer* p_destBuffer, unsigned long p_flags) = 0;

	// Buffers.
	virtual Result CreateVertexBuffer(unsigned int p_length, unsigned long p_usage, unsigned long p_fvf, int p_pool,
									  VertexBuffer** p_buffer) = 0;
	virtual Result LockVertexBuffer(VertexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
									unsigned char** p_data, unsigned long p_flags) = 0;
	virtual Result UnlockVertexBuffer(VertexBuffer* p_buffer) = 0;
	virtual unsigned long ReleaseVertexBuffer(VertexBuffer* p_buffer) = 0;
	virtual Result CreateIndexBuffer(unsigned int p_length, unsigned long p_usage, int p_format, int p_pool,
									 IndexBuffer** p_buffer) = 0;
	virtual Result LockIndexBuffer(IndexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
								   unsigned char** p_data, unsigned long p_flags) = 0;
	virtual Result UnlockIndexBuffer(IndexBuffer* p_buffer) = 0;
	virtual unsigned long ReleaseIndexBuffer(IndexBuffer* p_buffer) = 0;

	// Textures and their surfaces.
	virtual Result CreateTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels,
								 unsigned long p_usage, int p_format, int p_pool, Texture** p_texture) = 0;
	virtual Result CreateCubeTexture(unsigned int p_edge, unsigned int p_levels, unsigned long p_usage, int p_format,
									 int p_pool, Texture** p_texture) = 0;
	virtual Result UpdateTexture(Texture* p_source, Texture* p_dest) = 0;
	virtual unsigned long ReleaseTexture(Texture* p_texture) = 0;
	virtual Result AddDirtyRect(Texture* p_texture) = 0;                  // all of a 2D texture
	virtual Result AddCubeDirtyRect(Texture* p_texture, int p_face) = 0;  // all of a cube face
	virtual Result GetSurfaceLevel(Texture* p_texture, unsigned int p_level, Surface** p_surface) = 0;
	virtual Result GetCubeMapSurface(Texture* p_texture, int p_face, unsigned int p_level, Surface** p_surface) = 0;
	virtual Result LockSurface(Surface* p_surface, LockedRect* p_locked, const Rect* p_rect, unsigned long p_flags) = 0;
	virtual Result UnlockSurface(Surface* p_surface) = 0;
	virtual Result GetSurfaceDesc(Surface* p_surface, SurfaceDesc* p_desc) = 0;
	virtual unsigned long ReleaseSurface(Surface* p_surface) = 0;
	// Copies a whole surface into another, converting the format (D3DXLoadSurfaceFromSurface).
	virtual Result LoadSurface(Surface* p_dest, Surface* p_source, unsigned long p_filter) = 0;

	// The screen shot: a surface in system memory, and the whole screen as it is shown, copied into one.
	virtual Result CreateImageSurface(unsigned int p_width, unsigned int p_height, int p_format,
									  Surface** p_surface) = 0;
	virtual Result GetFrontBuffer(Surface* p_surface) = 0;
};

// The one device.
Device* GetDevice();
} // namespace gfx

#endif // GFX_DEVICE_H
