#ifndef GFX_DEVICE_H
#define GFX_DEVICE_H

// The graphics device below cDisplay (PORTING.md "Graphics"). The game makes every graphics call through gfx::Device;
// gfx/DeviceD3D8.cpp forwards each one to Direct3D 8 one to one. Numbers (states, formats, usage, lock flags, FVF codes,
// results) are Direct3D 8's. No Direct3D header here.

#include "gfx/Types.h"

struct tagRECT;

namespace gfx
{
typedef ::tagRECT Rect;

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
	virtual Result GetAdapterIdentifier(unsigned int p_adapter, ULong p_flags, AdapterIdentifier* p_id) = 0;
	virtual Result GetAdapterDisplayMode(unsigned int p_adapter, DisplayMode* p_mode) = 0;
	virtual unsigned int GetAdapterModeCount(unsigned int p_adapter) = 0;
	virtual Result EnumAdapterModes(unsigned int p_adapter, unsigned int p_index, DisplayMode* p_mode) = 0;
	virtual Result CheckDeviceFormat(unsigned int p_adapter, int p_adapterFormat, ULong p_usage,
									 int p_resourceType, int p_format) = 0;
	virtual Result CheckDeviceMultiSampleType(unsigned int p_adapter, int p_format, int p_windowed, int p_type) = 0;
	virtual Result CreateDevice(unsigned int p_adapter, void* p_window, ULong p_behaviour,
								PresentParams* p_params, void** p_native) = 0;
	virtual void ReleaseDevice() = 0;
	virtual Result TestCooperativeLevel() = 0;
	virtual Result Reset(PresentParams* p_params) = 0;
	virtual unsigned int GetAvailableTextureMem() = 0;

	// Frame.
	virtual Result BeginScene() = 0;
	virtual Result EndScene() = 0;
	virtual Result Clear(ULong p_flags, ULong p_colour, float p_z, ULong p_stencil) = 0;
	virtual Result Present() = 0;
	virtual Result SetViewport(const Viewport* p_viewport) = 0;
	virtual Result GetRenderTarget(Surface** p_surface) = 0;
	virtual Result GetDepthStencilSurface(Surface** p_surface) = 0;
	virtual Result SetRenderTarget(Surface* p_colour, Surface* p_depth) = 0;

	// State.
	virtual Result SetRenderState(int p_state, ULong p_value) = 0;
	virtual Result SetTextureStageState(ULong p_stage, int p_type, ULong p_value) = 0;
	virtual Result SetTransform(int p_state, const Matrix* p_matrix) = 0;
	virtual Result SetMaterial(const Material* p_material) = 0;
	virtual Result SetLight(ULong p_index, const Light* p_light) = 0;
	virtual Result LightEnable(ULong p_index, int p_enable) = 0;
	virtual Result SetTexture(ULong p_stage, Texture* p_texture) = 0;
	virtual Result SetVertexShader(ULong p_fvf) = 0;
	// PLUS: VR (Vr.h). The draws that follow are sprites placed in the world: 1: particles; 3: of the screen, p_depth along
	// the camera's ray (0: at infinity); 5: over the whole view. 0: as usual.
	// p_x, p_y (kind 3): the pixel of the target that the group of sprites faces the head about.
	virtual void SetVrSprites(int p_kind, float p_depth = 0.0f, float p_x = 0.0f, float p_y = 0.0f) {}
	virtual Result SetStreamSource(unsigned int p_stream, VertexBuffer* p_buffer, unsigned int p_stride) = 0;
	virtual Result SetIndices(IndexBuffer* p_buffer, unsigned int p_baseVertex) = 0;
	virtual Result ValidateDevice(ULong* p_passes) = 0;

	// Draws.
	virtual Result DrawPrimitiveUP(int p_type, unsigned int p_count, const void* p_vertices, unsigned int p_stride) = 0;
	virtual Result DrawIndexedPrimitive(int p_type, unsigned int p_minIndex, unsigned int p_numVertices,
										unsigned int p_startIndex, unsigned int p_count) = 0;
	virtual Result ProcessVertices(unsigned int p_source, unsigned int p_dest, unsigned int p_count,
								   VertexBuffer* p_destBuffer, ULong p_flags) = 0;

	// Buffers.
	virtual Result CreateVertexBuffer(unsigned int p_length, ULong p_usage, ULong p_fvf, int p_pool,
									  VertexBuffer** p_buffer) = 0;
	virtual Result LockVertexBuffer(VertexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
									unsigned char** p_data, ULong p_flags) = 0;
	virtual Result UnlockVertexBuffer(VertexBuffer* p_buffer) = 0;
	virtual ULong ReleaseVertexBuffer(VertexBuffer* p_buffer) = 0;
	virtual Result CreateIndexBuffer(unsigned int p_length, ULong p_usage, int p_format, int p_pool,
									 IndexBuffer** p_buffer) = 0;
	virtual Result LockIndexBuffer(IndexBuffer* p_buffer, unsigned int p_offset, unsigned int p_size,
								   unsigned char** p_data, ULong p_flags) = 0;
	virtual Result UnlockIndexBuffer(IndexBuffer* p_buffer) = 0;
	virtual ULong ReleaseIndexBuffer(IndexBuffer* p_buffer) = 0;

	// Textures and their surfaces.
	virtual Result CreateTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels,
								 ULong p_usage, int p_format, int p_pool, Texture** p_texture) = 0;
	virtual Result CreateCubeTexture(unsigned int p_edge, unsigned int p_levels, ULong p_usage, int p_format,
									 int p_pool, Texture** p_texture) = 0;
	virtual Result UpdateTexture(Texture* p_source, Texture* p_dest) = 0;
	virtual ULong ReleaseTexture(Texture* p_texture) = 0;
	virtual Result AddDirtyRect(Texture* p_texture) = 0;                  // all of a 2D texture
	virtual Result AddCubeDirtyRect(Texture* p_texture, int p_face) = 0;  // all of a cube face
	virtual Result GetSurfaceLevel(Texture* p_texture, unsigned int p_level, Surface** p_surface) = 0;
	virtual Result GetCubeMapSurface(Texture* p_texture, int p_face, unsigned int p_level, Surface** p_surface) = 0;
	virtual Result LockSurface(Surface* p_surface, LockedRect* p_locked, const Rect* p_rect, ULong p_flags) = 0;
	virtual Result UnlockSurface(Surface* p_surface) = 0;
	virtual Result GetSurfaceDesc(Surface* p_surface, SurfaceDesc* p_desc) = 0;
	virtual ULong ReleaseSurface(Surface* p_surface) = 0;
	// Copies a whole surface into another, converting the format (D3DXLoadSurfaceFromSurface).
	virtual Result LoadSurface(Surface* p_dest, Surface* p_source, ULong p_filter) = 0;

	// The screen shot: a surface in system memory, and the whole screen as it is shown, copied into one.
	virtual Result CreateImageSurface(unsigned int p_width, unsigned int p_height, int p_format,
									  Surface** p_surface) = 0;
	virtual Result GetFrontBuffer(Surface* p_surface) = 0;
};

// The one device (gfx/Select.cpp): the backend that the environment's LR2_GFX names ("sdl", "d3d8"), else the player's choice.
Device* GetDevice();
// PLUS: after GetDevice()->Open() has failed: 1 if there is another backend, which GetDevice gives from now on.
int OtherDevice();
// PLUS: whether the picture waits for the screen: 1, 0, or -1: only in full screen, as the game's present parameters ask. The
// SDL backend looks at every frame; Direct3D 8 when it is reset.
int& VerticalSync();
// PLUS: 1: the SDL backend lists sizes of the desktop's own shape in full screen, where it scales the picture.
int& ScaledSizes();

// The backends.
Device* GetD3D8Device();
Device* GetSDLDevice();
} // namespace gfx

#endif // GFX_DEVICE_H
