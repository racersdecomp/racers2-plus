// gfx::Device on SDL3's GPU API (PORTING.md "Graphics"). Chosen by LR2_GFX=sdl (gfx/Select.cpp).
//
// The game's frame is recorded: each draw's vertices are converted into one layout and copied into a per-frame arena,
// with the state they were drawn with. At present the arena is uploaded once and the list is replayed into an offscreen
// colour and depth-stencil target, which keeps its contents from frame to frame and is then blitted to the window.
//
// Up to step 8: screen-space (XYZRHW) and transformed vertices, lighting and materials, texture coordinate generation
// and transforms, two texture stages, 2D and cube textures, blends, depth and stencil state, depth bias, culling,
// wireframe, viewports, clears.
//
// The environment: LR2_GFX_DEBUG=1 (the GPU API's debug mode), LR2_GFX_LOG=<file>, LR2_FRAMEDUMP /
// LR2_FRAMEDUMP_DIR (the frame dumps of tools/port.py frames), LR2_GFX_UNLIT=1 (both backends: no lighting, specular or
// second stage, to compare geometry alone), LR2_GFX_LOSE=<present>[:<failures>] (test: a lost device, see Recover).

#include "gfx/Device.h"
#include "gfx/Frame.h"
#include "gfx/Pixels.h"
#include "gfx/shaders/enhanced_shaders.h"
#include "gfx/shaders/post_shaders.h"
#include "gfx/shaders/screen_shaders.h"
#include "platform/Platform.h"
#include "platform/PlatformWin32.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <map>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "gfx/D3D8Names.h" // last: windows.h

// The game replaces the global operator new with its own heap, of a fixed size: everything here takes its memory from the
// C runtime.
int g_gfxShot; // -1: dump the next presented frame; then its number

namespace
{
template <class T>
struct CrtAllocator {
	typedef T value_type;
	CrtAllocator() {}
	template <class U>
	CrtAllocator(const CrtAllocator<U>&)
	{
	}
	T* allocate(size_t p_count)
	{
		void* memory = malloc(p_count * sizeof(T));
		if (!memory) {
			abort();
		}
		return (T*) memory;
	}
	void deallocate(T* p_memory, size_t) { free(p_memory); }
	bool operator==(const CrtAllocator&) const { return true; }
	bool operator!=(const CrtAllocator&) const { return false; }
};

template <class T>
using List = std::vector<T, CrtAllocator<T> >;
typedef List<unsigned char> Bytes;

template <class T>
using KeyMap = std::map<unsigned long long, T, std::less<unsigned long long>,
	CrtAllocator<std::pair<const unsigned long long, T> > >;

struct CrtObject {
	static void* operator new(size_t p_size) noexcept { return malloc(p_size); }
	static void operator delete(void* p_memory) { free(p_memory); }
};
} // namespace

namespace
{
using namespace gfx;

const Result c_fail = (Result) 0x8876086cu; // D3DERR_INVALIDCALL
const unsigned int c_movieFrame = 0x80000000u;

void Log(const char* p_format, ...)
{
	const char* path = getenv("LR2_GFX_LOG");
	if (!path) {
		return;
	}
	FILE* file = fopen(path, "a");
	if (file) {
		va_list args;
		va_start(args, p_format);
		vfprintf(file, p_format, args);
		va_end(args);
		fputc('\n', file);
		fclose(file);
	}
}

// --- Formats

int IsDxt(int p_format)
{
	return p_format == D3DFMT_DXT1 || p_format == D3DFMT_DXT2 || p_format == D3DFMT_DXT3 || p_format == D3DFMT_DXT4 ||
		   p_format == D3DFMT_DXT5;
}

// Bytes of a row (of blocks) and the number of rows.
void FormatSize(int p_format, unsigned int p_width, unsigned int p_height, unsigned int* p_pitch, unsigned int* p_rows)
{
	if (IsDxt(p_format)) {
		*p_pitch = (p_width + 3) / 4 * (p_format == D3DFMT_DXT1 ? 8 : 16);
		*p_rows = (p_height + 3) / 4;
		return;
	}
	unsigned int bytes = 2;
	if (p_format == D3DFMT_A8R8G8B8 || p_format == D3DFMT_X8R8G8B8 || p_format == D3DFMT_D24S8) {
		bytes = 4;
	}
	*p_pitch = p_width * bytes;
	*p_rows = p_height;
}

int IsTextureFormat(int p_format)
{
	return p_format == D3DFMT_A8R8G8B8 || p_format == D3DFMT_X8R8G8B8 || p_format == D3DFMT_R5G6B5 ||
		   p_format == D3DFMT_X1R5G5B5 || p_format == D3DFMT_A1R5G5B5 || p_format == D3DFMT_A4R4G4B4 || IsDxt(p_format);
}

SDL_GPUTextureFormat GpuFormat(int p_format)
{
	if (p_format == D3DFMT_DXT1) {
		return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
	}
	if (p_format == D3DFMT_DXT2 || p_format == D3DFMT_DXT3) {
		return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
	}
	if (p_format == D3DFMT_DXT4 || p_format == D3DFMT_DXT5) {
		return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
	}
	return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM; // everything else is converted to it
}
} // namespace

// --- Resources (incomplete types everywhere else)

struct gfx::VertexBuffer : CrtObject {
	Bytes m_data;
};

struct gfx::IndexBuffer : CrtObject {
	Bytes m_data;
};

struct gfx::Surface : CrtObject {
	gfx::Texture* m_texture; // 0: on its own (image surface, targets)
	unsigned int m_face;
	unsigned int m_level;
	unsigned int m_width;
	unsigned int m_height;
	int m_format;
	int m_pool;
	ULong m_usage;
	Bytes m_data; // made at the first lock
	int m_refs;
	int m_readOnly; // the lock that is open
};

struct gfx::Texture : CrtObject {
	unsigned int m_levels;
	unsigned int m_faces; // 1, or 6 for a cube
	List<gfx::Surface> m_surfaces; // face * m_levels + level
	SDL_GPUTexture* m_gpu;                // 0 in system memory
	// For a new GPU device (Recover): what a texture that is drawn was made with, and where its texels are.
	unsigned int m_width, m_height;
	int m_format;
	gfx::Texture* m_source; // the last UpdateTexture's; 0: in its own locked surfaces
	unsigned int m_users;   // textures that name this one as their source
	int m_gone;             // released by the game, kept for them
};

namespace
{

// The one vertex layout of all draws.
struct sVertex {
	float m_x, m_y, m_z, m_rhw;
	unsigned int m_diffuse;
	unsigned int m_specular;
	float m_u0, m_v0, m_u1, m_v1;
	float m_normal[3];
};

struct sVertexUniforms {
	float m_viewport[4];
	int m_mode[4];
	float m_clip[4][4];
	float m_camera[3][4];
	int m_sources[4];
	float m_material[4][4]; // diffuse, specular, ambient, emissive
	float m_ambient[4];     // w: the power
	int m_coordinates[4];
	float m_texture[2][3][4];
};

struct sLightUniform {
	float m_diffuse[4], m_specular[4], m_ambient[4], m_position[4], m_direction[4], m_attenuation[4], m_cone[4];
};

struct sLightUniforms {
	int m_count[4];
	sLightUniform m_lights[8];
};

const unsigned int c_lights = 64; // the game's table has 32

struct sFragmentUniforms {
	float m_factor[4];
	int m_colour0[4];
	int m_alpha0[4];
	int m_colour1[4];
	int m_alpha1[4];
	int m_misc[4];
};

struct sDraw {
	SDL_GPUGraphicsPipeline* m_pipeline;
	Viewport m_viewport;
	unsigned int m_first; // vertex, or index when m_indexed
	unsigned int m_count;
	int m_vertexOffset;
	int m_indexed;
	unsigned int m_stencilRef;
	sVertexUniforms m_vertexUniforms;
	sFragmentUniforms m_uniforms;
	int m_lights; // the light block of a lit draw, or -1
	SDL_GPUTextureSamplerBinding m_textures[4]; // 2D of stage 0 and 1, cube of stage 0 and 1
};

struct sUpload {
	SDL_GPUTexture* m_texture;
	unsigned int m_layer, m_level, m_width, m_height, m_offset;
};

struct sClear {
	ULong m_flags, m_colour, m_stencil;
	float m_z;
};

enum eCommand { eDraw, eUpload, eClear, eEffects };

struct sCommand {
	eCommand m_type;
	unsigned int m_index; // into the list of its type
};

// The state a pipeline is made of. Don't-care values are dropped, so that equal pipelines have equal keys.
struct sPipelineState {
	unsigned int m_primitive; // D3DPT_*
	unsigned int m_blend, m_srcBlend, m_dstBlend;
	unsigned int m_zTest, m_zWrite, m_zFunc;
	unsigned int m_cull, m_wireframe;
	unsigned int m_stencil, m_stencilFunc, m_fail, m_zfail, m_pass, m_readMask, m_writeMask;
	unsigned int m_colourWrite;
	unsigned int m_depthClip; // transformed geometry: clipped at the near and far planes, not clamped
	unsigned int m_zBias;     // D3DRS_ZBIAS, 0 to 16

	unsigned long long Key() const
	{
		unsigned long long key = 0;
		const unsigned int fields[][2] = {{m_primitive, 3}, {m_blend, 1}, {m_srcBlend, 4}, {m_dstBlend, 4},
			{m_zTest, 1}, {m_zWrite, 1}, {m_zFunc, 4}, {m_cull, 2}, {m_wireframe, 1}, {m_stencil, 1},
			{m_stencilFunc, 4}, {m_fail, 4}, {m_zfail, 4}, {m_pass, 4}, {m_readMask, 8}, {m_writeMask, 8},
			{m_colourWrite, 1}, {m_depthClip, 1}, {m_zBias, 5}};
		for (unsigned int i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
			key = key << fields[i][1] | (fields[i][0] & ((1u << fields[i][1]) - 1));
		}
		return key;
	}
};

SDL_GPUBlendFactor BlendFactor(unsigned int p_blend, int p_alpha)
{
	switch (p_blend) {
	case 1:
		return SDL_GPU_BLENDFACTOR_ZERO;
	case 3:
		return p_alpha ? SDL_GPU_BLENDFACTOR_SRC_ALPHA : SDL_GPU_BLENDFACTOR_SRC_COLOR;
	case 4:
		return p_alpha ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
	case 5:
		return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
	case 6:
		return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
	case 7:
		return SDL_GPU_BLENDFACTOR_DST_ALPHA;
	case 8:
		return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
	case 9:
		return p_alpha ? SDL_GPU_BLENDFACTOR_DST_ALPHA : SDL_GPU_BLENDFACTOR_DST_COLOR;
	case 10:
		return p_alpha ? SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA : SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
	default:
		return SDL_GPU_BLENDFACTOR_ONE;
	}
}

SDL_GPUStencilOp StencilOp(unsigned int p_op)
{
	static const SDL_GPUStencilOp c_ops[] = {SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_ZERO,
		SDL_GPU_STENCILOP_REPLACE, SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP, SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP,
		SDL_GPU_STENCILOP_INVERT, SDL_GPU_STENCILOP_INCREMENT_AND_WRAP, SDL_GPU_STENCILOP_DECREMENT_AND_WRAP};
	return c_ops[p_op < 9 ? p_op : 0];
}

unsigned int VertexCount(int p_type, unsigned int p_primitives)
{
	switch (p_type) {
	case 1:
		return p_primitives;
	case 2:
		return p_primitives * 2;
	case 3:
		return p_primitives + 1;
	case 4:
		return p_primitives * 3;
	case 5:
		return p_primitives + 2;
	default:
		return 0; // fans: the game draws none
	}
}

typedef KeyMap<SDL_GPUGraphicsPipeline*> PipelineMap;
typedef KeyMap<SDL_GPUSampler*> SamplerMap;

class cSDLDevice : public Device, public CrtObject {
public:
	cSDLDevice()
		: m_gpu(0), m_window(0), m_claimed(0), m_windowed(1), m_colour(0), m_depth(0), m_vertexShader(0), m_fragmentShader(0),
		  m_white(0), m_whiteCube(0), m_vertexBuffer(0), m_indexBuffer(0), m_vertexTransfer(0), m_indexTransfer(0), m_vertexCapacity(0), m_indexCapacity(0), m_presents(0),
		  m_draws(0), m_pipelinesMade(0), m_lost(0), m_retry(0), m_failures(0), m_told(0), m_loseAt(0), m_loseFailures(0), m_drawFrame(true), m_vsync(-1)
	{
		SDL_zero(m_params);
		// Test: the device counts as lost at this present, and making it again fails this many times ("300" or "300:2").
		if (const char* lose = getenv("LR2_GFX_LOSE")) {
			m_loseAt = (unsigned int) strtoul(lose, 0, 10);
			const char* colon = strchr(lose, ':');
			m_loseFailures = colon ? atoi(colon + 1) : 0;
		}
		const char* unlit = getenv("LR2_GFX_UNLIT");
		m_unlit = unlit && unlit[0] == '1';
		ResetState();
		ReadDumpList();
	}

	// --- Life

	virtual void* Open()
	{
		const char* debug = getenv("LR2_GFX_DEBUG");
		m_gpu = SDL_CreateGPUDevice(
			SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_WGSL,
			debug && debug[0] == '1', NULL);
		if (!m_gpu) {
			Log("no GPU device: %s", SDL_GetError());
			return 0;
		}
		Log("driver %s", SDL_GetGPUDeviceDriver(m_gpu));
		m_depthFormat = SDL_GPUTextureSupportsFormat(m_gpu, SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT,
							SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
							? SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT
							: SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
		return m_gpu;
	}
	virtual void Close()
	{
		if (m_gpu) {
			SDL_DestroyGPUDevice(m_gpu);
			m_gpu = 0;
		}
	}
	virtual unsigned int GetAdapterCount() { return 1; }

	// One fixed set of capabilities: what the game's start-up asks for, with the values of the machine the harness's
	// captures were taken on, so that the game takes the same paths.
	virtual Result GetDeviceCaps(unsigned int, Caps* p_caps)
	{
		memset(p_caps, 0, sizeof(*p_caps));
		p_caps->DeviceType = D3DDEVTYPE_HAL;
		p_caps->Caps2 = 0x200a0000;
		p_caps->DevCaps = 0x001bbef0;
		p_caps->PrimitiveMiscCaps = 0x00000ef2;
		p_caps->RasterCaps = 0x00f37191;
		p_caps->ZCmpCaps = 0xff;
		p_caps->SrcBlendCaps = 0x1fff;
		p_caps->DestBlendCaps = 0x1fff;
		p_caps->AlphaCmpCaps = 0xff;
		p_caps->ShadeCaps = 0x00084208;
		p_caps->TextureCaps = 0x0001ecc5;
		p_caps->TextureFilterCaps = 0x03030700;
		p_caps->CubeTextureFilterCaps = 0x03030300;
		p_caps->TextureAddressCaps = 0x3f;
		p_caps->MaxTextureWidth = 0x4000;
		p_caps->MaxTextureHeight = 0x4000;
		p_caps->MaxTextureRepeat = 0x2000;
		p_caps->MaxTextureAspectRatio = 0x4000;
		p_caps->MaxAnisotropy = 16;
		p_caps->StencilCaps = 0xff;
		p_caps->FVFCaps = 0x00180008;
		p_caps->TextureOpCaps = 0x03feffff;
		p_caps->MaxTextureBlendStages = 8;
		p_caps->MaxSimultaneousTextures = 8;
		p_caps->VertexProcessingCaps = 0x3b;
		p_caps->MaxActiveLights = 8;
		p_caps->MaxPrimitiveCount = 0x00ffffff;
		p_caps->MaxVertexIndex = 0x00ffffff;
		p_caps->MaxStreams = 16;
		p_caps->MaxStreamStride = 255;
		return 0;
	}
	virtual Result GetAdapterIdentifier(unsigned int, ULong, AdapterIdentifier* p_id)
	{
		memset(p_id, 0, sizeof(*p_id));
		strcpy(p_id->Driver, "SDL_GPU");
		SDL_snprintf(p_id->Description, sizeof(p_id->Description), "SDL GPU (%s)", SDL_GetGPUDeviceDriver(m_gpu));
		return 0;
	}
	virtual Result GetAdapterDisplayMode(unsigned int, DisplayMode* p_mode)
	{
		const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
		p_mode->Width = mode ? mode->w : 640;
		p_mode->Height = mode ? mode->h : 480;
		p_mode->RefreshRate = mode ? (unsigned int) (mode->refresh_rate + 0.5f) : 60;
		p_mode->Format = D3DFMT_X8R8G8B8;
		return 0;
	}
	virtual unsigned int GetAdapterModeCount(unsigned int)
	{
		if (ScaledSizes()) {
			m_modes.clear(); // PLUS: the display may be another one by now (a Steam Deck's dock)
		}
		ListModes();
		return (unsigned int) m_modes.size();
	}
	virtual Result EnumAdapterModes(unsigned int, unsigned int p_index, DisplayMode* p_mode)
	{
		ListModes();
		if (p_index >= m_modes.size()) {
			return c_fail;
		}
		*p_mode = m_modes[p_index];
		return 0;
	}
	virtual Result CheckDeviceFormat(unsigned int, int, ULong p_usage, int, int p_format)
	{
		if (p_usage & D3DUSAGE_DEPTHSTENCIL) {
			return p_format == D3DFMT_D24S8 ? 0 : c_fail;
		}
		if (IsDxt(p_format) && !SDL_GPUTextureSupportsFormat(m_gpu, GpuFormat(p_format), SDL_GPU_TEXTURETYPE_2D,
								   SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
			return c_fail;
		}
		return IsTextureFormat(p_format) ? 0 : c_fail;
	}
	virtual Result CheckDeviceMultiSampleType(unsigned int, int, int, int p_type) { return p_type ? c_fail : 0; }
	virtual Result CreateDevice(unsigned int, void*, ULong, PresentParams* p_params, void** p_native)
	{
		*p_native = 0;
		m_params = *p_params;
		m_window = PresentWindow();
		if (!m_claimed && m_window) {
			m_claimed = SDL_ClaimWindowForGPUDevice(m_gpu, m_window);
			if (!m_claimed) { // else the game would run behind an empty window
				Log("the window cannot be drawn to: %s", SDL_GetError());
				return c_fail;
			}
		}
		if (!CreateShaders() || !CreateTargets(p_params)) {
			Log("device: %s", SDL_GetError());
			return c_fail;
		}
		MakePipelines();
		*p_native = this;
		return 0;
	}
	virtual void ReleaseDevice()
	{
		Flush(); // drops the frame if the device is lost
		ReleaseGpuObjects();
		m_lost = 0;
		ResetState(); // the next device starts with Direct3D's defaults
		Log("released after %u presents, %u pipelines made", m_presents, m_pipelinesMade);
	}

	// Everything on the GPU device but the game's textures, and the window.
	void ReleaseGpuObjects()
	{
		if (!m_gpu) {
			return;
		}
		SDL_WaitForGPUIdle(m_gpu);
		for (PipelineMap::iterator it = m_pipelines.begin();
			 it != m_pipelines.end(); ++it) {
			SDL_ReleaseGPUGraphicsPipeline(m_gpu, it->second);
		}
		m_pipelines.clear();
		for (SamplerMap::iterator it = m_samplers.begin(); it != m_samplers.end(); ++it) {
			SDL_ReleaseGPUSampler(m_gpu, it->second);
		}
		m_samplers.clear();
		SDL_ReleaseGPUShader(m_gpu, m_vertexShader);
		SDL_ReleaseGPUShader(m_gpu, m_fragmentShader);
		SDL_ReleaseGPUTexture(m_gpu, m_white);
		SDL_ReleaseGPUTexture(m_gpu, m_whiteCube);
		ReleaseTargets();
		SDL_ReleaseGPUBuffer(m_gpu, m_vertexBuffer);
		SDL_ReleaseGPUBuffer(m_gpu, m_indexBuffer);
		SDL_ReleaseGPUTransferBuffer(m_gpu, m_vertexTransfer);
		SDL_ReleaseGPUTransferBuffer(m_gpu, m_indexTransfer);
		m_vertexTransfer = m_indexTransfer = 0;
		m_vertexShader = m_fragmentShader = 0;
		m_white = m_whiteCube = 0;
		m_vertexBuffer = m_indexBuffer = 0;
		m_vertexCapacity = m_indexCapacity = 0;
		if (m_claimed) {
			SDL_ReleaseWindowFromGPUDevice(m_gpu, m_window);
			m_claimed = 0;
		}
	}
	virtual Result TestCooperativeLevel() { return 0; }
	virtual Result Reset(PresentParams* p_params)
	{
		m_params = *p_params;
		if (m_lost) { // Recover makes the targets
			ResetState();
			return 0;
		}
		Flush();
		ReleaseTargets();
		ResetState(); // as Direct3D's
		return CreateTargets(p_params) ? 0 : c_fail;
	}
	// The value the captures hold; cDisplay only shows it and picks a quality level from it.
	virtual unsigned int GetAvailableTextureMem() { return 0xffa00000u; }

	// --- Frame

	virtual Result BeginScene() { return 0; }
	virtual Result EndScene() { return 0; }
	virtual Result Clear(ULong p_flags, ULong p_colour, float p_z, ULong p_stencil)
	{
		Viewport viewport = ClampedViewport();
		if (viewport.X == 0 && viewport.Y == 0 && viewport.Width == m_width && viewport.Height == m_height) {
			sClear clear = {p_flags, p_colour, p_stencil, p_z};
			Command(eClear, (unsigned int) m_clears.size());
			m_clears.push_back(clear);
		}
		else {
			ClearRect(viewport, p_flags, p_colour, p_z, p_stencil); // Direct3D clears the viewport only
		}
		return 0;
	}
	virtual Result Present()
	{
		Result result = PresentNow();
#ifdef __EMSCRIPTEN__
		gfx::WaitForScreen();
#endif
		return result;
	}
	Result PresentNow()
	{
		unsigned int frame = (unsigned int) gfx::FrameBoundary(++m_presents);
		if (m_loseAt && m_presents == m_loseAt) {
			Log("LR2_GFX_LOSE: the device counts as lost at present %u", m_presents);
			m_lost = 1;
		}
		if (m_lost && !Recover()) {
			Finish(); // nothing to draw with: the frame is dropped
			return 0;
		}
		m_drawFrame = m_window || std::find(m_dumps.begin(), m_dumps.end(), frame) != m_dumps.end();
		if (!m_drawFrame && m_uploads.empty()) {
			m_drawFrame = true;
			Finish();
			return 0;
		}
		if (m_claimed && m_vsync != VerticalSync()) { // PLUS: the player has changed it
			m_vsync = VerticalSync();
			SDL_SetGPUSwapchainParameters(m_gpu, m_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
				!m_vsync && SDL_WindowSupportsGPUPresentMode(m_gpu, m_window, SDL_GPU_PRESENTMODE_IMMEDIATE)
					? SDL_GPU_PRESENTMODE_IMMEDIATE
					: SDL_GPU_PRESENTMODE_VSYNC);
		}
		SDL_GPUCommandBuffer* commands = Replay();
		m_drawFrame = true;
		if (!commands) {
			m_lost = 1;
			return 0;
		}
		SDL_GPUTexture* screen = 0;
		Uint32 width = 0, height = 0;
		if (m_claimed && !SDL_WaitAndAcquireGPUSwapchainTexture(commands, m_window, &screen, &width, &height)) {
			Log("present %u: no swapchain: %s", m_presents, SDL_GetError());
			m_lost = 1;
		}
		if (screen) {
			Viewport shown = Placement(width, height);
			SDL_GPUBlitInfo blit;
			SDL_zero(blit);
			blit.source.texture = m_colour;
			blit.source.w = m_width;
			blit.source.h = m_height;
			blit.destination.texture = screen;
			blit.destination.x = shown.X;
			blit.destination.y = shown.Y;
			blit.destination.w = shown.Width;
			blit.destination.h = shown.Height;
			// Black beside a full screen picture of another shape.
			blit.load_op = shown.Width == width && shown.Height == height ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_CLEAR;
			blit.clear_color.a = 1.0f;
			blit.filter = shown.Width == m_width && shown.Height == m_height ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
			SDL_BlitGPUTexture(commands, &blit);
		}
		Submit(commands);
		if (!screen) {
			SDL_WaitForGPUIdle(m_gpu); // hidden or minimised: no wait for the window keeps the frames under way few
		}
		Finish();
		for (unsigned int i = 0; i < m_dumps.size(); i++) {
			if (m_dumps[i] == frame) {
				Dump(frame);
			}
		}
		if (g_gfxShot < 0) { // netplay's test scripts (port/netplay.cpp)
			Dump(frame);
			g_gfxShot = (int) frame;
		}
		if (m_enhanced != Enhanced()) { // the player has changed it
			ChangeLook();
		}
		return 0;
	}
	virtual void Effects()
	{
		if (m_enhanced && !m_lost) {
			Command(eEffects, (unsigned int) m_effects.size());
			m_effects.push_back(ClampedViewport());
		}
	}
	virtual Result SetViewport(const Viewport* p_viewport)
	{
		m_viewport = *p_viewport;
		return 0;
	}
	// Render targets are never used at run time (PORTING.md "Graphics"): these two are for the sizes.
	virtual Result GetRenderTarget(Surface** p_surface)
	{
		m_backBuffer.m_refs++;
		*p_surface = &m_backBuffer;
		return 0;
	}
	virtual Result GetDepthStencilSurface(Surface** p_surface)
	{
		m_depthSurface.m_refs++;
		*p_surface = &m_depthSurface;
		return 0;
	}
	virtual Result SetRenderTarget(Surface*, Surface*) { return 0; }

	// --- State

	virtual Result SetRenderState(int p_state, ULong p_value)
	{
		if ((unsigned int) p_state < 256) {
			m_states[p_state] = p_value;
		}
		return 0;
	}
	virtual Result SetTextureStageState(ULong p_stage, int p_type, ULong p_value)
	{
		if (p_stage < 8 && (unsigned int) p_type < 32) {
			m_stageStates[p_stage][p_type] = p_value;
		}
		return 0;
	}
	virtual Result SetTransform(int p_state, const Matrix* p_matrix)
	{
		if (p_state == (int) D3DTS_WORLD) {
			m_world = *p_matrix;
		}
		else if (p_state == (int) D3DTS_VIEW) {
			m_view = *p_matrix;
			m_lightsChanged = 1;
		}
		else if (p_state == (int) D3DTS_TEXTURE0 || p_state == (int) D3DTS_TEXTURE1) {
			m_textureMatrices[p_state - (int) D3DTS_TEXTURE0] = *p_matrix;
		}
		else if (p_state == (int) D3DTS_PROJECTION) {
			m_projection = *p_matrix;
		}
		return 0;
	}
	virtual Result SetMaterial(const Material* p_material)
	{
		m_material = *p_material;
		return 0;
	}
	virtual Result SetLight(ULong p_index, const Light* p_light)
	{
		if (p_index >= c_lights) {
			return c_fail;
		}
		m_lights[p_index] = *p_light;
		m_lightSet[p_index] = 1;
		m_lightsChanged = 1;
		return 0;
	}
	virtual Result LightEnable(ULong p_index, int p_enable)
	{
		if (p_index >= c_lights) {
			return c_fail;
		}
		if (!m_lightSet[p_index]) { // Direct3D's light for an index never set: white, directional, along z
			Light light;
			memset(&light, 0, sizeof(light));
			light.Type = D3DLIGHT_DIRECTIONAL;
			light.Diffuse.r = light.Diffuse.g = light.Diffuse.b = 1.0f;
			light.Direction.z = 1.0f;
			SetLight(p_index, &light);
		}
		m_lightOn[p_index] = p_enable != 0;
		m_lightsChanged = 1;
		return 0;
	}
	virtual Result SetTexture(ULong p_stage, Texture* p_texture)
	{
		if (p_stage < 8) {
			m_textures[p_stage] = p_texture;
		}
		return 0;
	}
	virtual Result SetVertexShader(ULong p_fvf)
	{
		m_fvf = p_fvf;
		return 0;
	}
	virtual Result SetStreamSource(unsigned int p_stream, VertexBuffer* p_buffer, unsigned int p_stride)
	{
		if (p_stream == 0) {
			m_stream = p_buffer;
			m_stride = p_stride;
		}
		return 0;
	}
	virtual Result SetIndices(IndexBuffer* p_buffer, unsigned int p_baseVertex)
	{
		m_indices = p_buffer;
		m_baseVertex = p_baseVertex;
		return 0;
	}
	virtual Result ValidateDevice(ULong* p_passes)
	{
		*p_passes = 1;
		return 0;
	}

	// --- Draws

	virtual Result DrawPrimitiveUP(int p_type, unsigned int p_count, const void* p_vertices, unsigned int p_stride)
	{
		unsigned int count = VertexCount(p_type, p_count);
		if (!count) {
			return 0;
		}
		unsigned int first = Convert(p_vertices, p_stride, count);
		Record(p_type, first, count, 0, 0);
		return 0;
	}
	virtual Result DrawIndexedPrimitive(int p_type, unsigned int p_minIndex, unsigned int p_numVertices,
										unsigned int p_startIndex, unsigned int p_count)
	{
		unsigned int count = VertexCount(p_type, p_count);
		if (!count || !m_stream || !m_indices || !m_stride) {
			return 0;
		}
		size_t start = (size_t) (m_baseVertex + p_minIndex) * m_stride;
		if (start + (size_t) p_numVertices * m_stride > m_stream->m_data.size() ||
			(size_t) (p_startIndex + count) * 2 > m_indices->m_data.size()) {
			return c_fail;
		}
		unsigned int firstVertex = Convert(&m_stream->m_data[start], m_stride, p_numVertices);
		unsigned int firstIndex = (unsigned int) m_indexArena.size();
		const unsigned short* indices = (const unsigned short*) &m_indices->m_data[p_startIndex * 2];
#ifdef __EMSCRIPTEN__
		if (m_states[D3DRS_FILLMODE] == D3DFILL_WIREFRAME && (p_type == D3DPT_TRIANGLELIST || p_type == D3DPT_TRIANGLESTRIP)) {
			RecordEdges(p_type, &m_stream->m_data[start], indices, p_minIndex, count, (int) firstVertex);
			return 0;
		}
		// SDL's WebGPU backend makes strip pipelines for 32-bit indices only, and these are 16-bit: a list instead. The
		// odd triangles keep their winding and their first vertex (flat shading).
		if (p_type == D3DPT_TRIANGLESTRIP) {
			for (unsigned int i = 0; i + 2 < count; i++) {
				unsigned int odd = i & 1;
				m_indexArena.push_back((unsigned short) (indices[i] - p_minIndex));
				m_indexArena.push_back((unsigned short) (indices[i + 1 + odd] - p_minIndex));
				m_indexArena.push_back((unsigned short) (indices[i + 2 - odd] - p_minIndex));
			}
			Record(D3DPT_TRIANGLELIST, firstIndex, (count - 2) * 3, (int) firstVertex, 1);
			return 0;
		}
#endif
		for (unsigned int i = 0; i < count; i++) {
			m_indexArena.push_back((unsigned short) (indices[i] - p_minIndex));
		}
		Record(p_type, firstIndex, count, (int) firstVertex, 1);
		return 0;
	}
#ifdef __EMSCRIPTEN__
	// WebGPU has no wireframe fill: the triangles' edges as lines. Lines are not culled, so the faces turned away are
	// left out here.
	void RecordEdges(int p_type, const unsigned char* p_vertices, const unsigned short* p_indices, unsigned int p_minIndex,
					 unsigned int p_count, int p_firstVertex)
	{
		Matrix worldView, clip;
		Multiply(worldView, m_world, m_view);
		Multiply(clip, worldView, m_projection);
		int transformed = !(m_fvf & D3DFVF_XYZRHW);
		int strip = p_type == D3DPT_TRIANGLESTRIP;
		ULong cull = m_states[D3DRS_CULLMODE];
		unsigned int first = (unsigned int) m_indexArena.size();
		unsigned int triangles = strip ? p_count - 2 : p_count / 3;
		for (unsigned int i = 0; i < triangles; i++) {
			unsigned int at = strip ? i : i * 3, odd = strip ? i & 1 : 0;
			unsigned short corner[3] = {p_indices[at], p_indices[at + 1 + odd], p_indices[at + 2 - odd]};
			float x[3], y[3];
			int inFront = 1;
			for (int k = 0; k < 3; k++) {
				const float* v = (const float*) (p_vertices + (size_t) (corner[k] - p_minIndex) * m_stride);
				float w = 1;
				x[k] = v[0];
				y[k] = -v[1]; // pixels go down
				if (transformed) {
					x[k] = v[0] * clip.m[0][0] + v[1] * clip.m[1][0] + v[2] * clip.m[2][0] + clip.m[3][0];
					y[k] = v[0] * clip.m[0][1] + v[1] * clip.m[1][1] + v[2] * clip.m[2][1] + clip.m[3][1];
					w = v[0] * clip.m[0][3] + v[1] * clip.m[1][3] + v[2] * clip.m[2][3] + clip.m[3][3];
				}
				if (w <= 0) {
					inFront = 0; // no side to tell: kept
				}
				else {
					x[k] /= w;
					y[k] /= w;
				}
			}
			float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); // > 0: counterclockwise
			if (inFront && ((cull == D3DCULL_CCW && area > 0) || (cull == D3DCULL_CW && area < 0))) {
				continue;
			}
			for (int k = 0; k < 3; k++) {
				m_indexArena.push_back((unsigned short) (corner[k] - p_minIndex));
				m_indexArena.push_back((unsigned short) (corner[(k + 1) % 3] - p_minIndex));
			}
		}
		unsigned int made = (unsigned int) m_indexArena.size() - first;
		if (made) {
			Record(D3DPT_LINELIST, first, made, p_firstVertex, 1);
		}
	}
#endif
	virtual Result ProcessVertices(unsigned int, unsigned int, unsigned int, VertexBuffer*, ULong)
	{
		return c_fail; // software vertex processing only, which the capabilities rule out
	}

	// --- Buffers: memory; a draw copies what it reads.

	virtual Result CreateVertexBuffer(unsigned int p_length, ULong, ULong, int, VertexBuffer** p_buffer)
	{
		*p_buffer = new VertexBuffer;
		(*p_buffer)->m_data.resize(p_length);
		return 0;
	}
	virtual Result LockVertexBuffer(VertexBuffer* p_buffer, unsigned int p_offset, unsigned int, unsigned char** p_data,
									ULong)
	{
		if (p_offset >= p_buffer->m_data.size()) {
			return c_fail;
		}
		*p_data = &p_buffer->m_data[p_offset];
		return 0;
	}
	virtual Result UnlockVertexBuffer(VertexBuffer*) { return 0; }
	virtual ULong ReleaseVertexBuffer(VertexBuffer* p_buffer)
	{
		if (m_stream == p_buffer) {
			m_stream = 0;
		}
		delete p_buffer;
		return 0;
	}
	virtual Result CreateIndexBuffer(unsigned int p_length, ULong, int, int, IndexBuffer** p_buffer)
	{
		*p_buffer = new IndexBuffer;
		(*p_buffer)->m_data.resize(p_length);
		return 0;
	}
	virtual Result LockIndexBuffer(IndexBuffer* p_buffer, unsigned int p_offset, unsigned int, unsigned char** p_data,
								   ULong)
	{
		if (p_offset >= p_buffer->m_data.size()) {
			return c_fail;
		}
		*p_data = &p_buffer->m_data[p_offset];
		return 0;
	}
	virtual Result UnlockIndexBuffer(IndexBuffer*) { return 0; }
	virtual ULong ReleaseIndexBuffer(IndexBuffer* p_buffer)
	{
		if (m_indices == p_buffer) {
			m_indices = 0;
		}
		delete p_buffer;
		return 0;
	}

	// --- Textures and surfaces

	virtual Result CreateTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels,
								 ULong p_usage, int p_format, int p_pool, Texture** p_texture)
	{
		return MakeTexture(p_width, p_height, p_levels, p_usage, p_format, p_pool, 1, p_texture);
	}
	virtual Result CreateCubeTexture(unsigned int p_edge, unsigned int p_levels, ULong p_usage, int p_format,
									 int p_pool, Texture** p_texture)
	{
		return MakeTexture(p_edge, p_edge, p_levels, p_usage, p_format, p_pool, 6, p_texture);
	}
	virtual Result UpdateTexture(Texture* p_source, Texture* p_dest)
	{
		if (p_dest->m_surfaces[0].m_pool == D3DPOOL_SYSTEMMEM || p_source->m_faces != p_dest->m_faces) {
			return c_fail;
		}
		SetSource(p_dest, p_source);
		if (!p_dest->m_gpu) { // no device just now: Recover uploads it
			return 0;
		}
		for (unsigned int i = 0; i < p_dest->m_surfaces.size(); i++) {
			Surface& to = p_dest->m_surfaces[i];
			for (unsigned int k = 0; k < p_source->m_surfaces.size(); k++) {
				Surface& from = p_source->m_surfaces[k];
				if (from.m_face == to.m_face && from.m_width == to.m_width && from.m_height == to.m_height &&
					!from.m_data.empty()) {
					Upload(p_dest, to, from);
					break;
				}
			}
		}
		return 0;
	}
	virtual ULong ReleaseTexture(Texture* p_texture)
	{
		for (int i = 0; i < 8; i++) {
			if (m_textures[i] == p_texture) {
				m_textures[i] = 0;
			}
		}
		if (p_texture->m_gpu) {
			m_released.push_back(p_texture->m_gpu); // the recorded frame may still draw with it
			p_texture->m_gpu = 0;
		}
		List<Texture*>::iterator drawn = std::find(m_drawn.begin(), m_drawn.end(), p_texture);
		if (drawn != m_drawn.end()) {
			m_drawn.erase(drawn);
		}
		SetSource(p_texture, 0);
		p_texture->m_gone = 1;
		if (!p_texture->m_users) {
			delete p_texture;
		}
		return 0;
	}
	virtual Result AddDirtyRect(Texture*) { return 0; }
	virtual Result AddCubeDirtyRect(Texture*, int) { return 0; }
	virtual Result GetSurfaceLevel(Texture* p_texture, unsigned int p_level, Surface** p_surface)
	{
		return GetCubeMapSurface(p_texture, 0, p_level, p_surface);
	}
	virtual Result GetCubeMapSurface(Texture* p_texture, int p_face, unsigned int p_level, Surface** p_surface)
	{
		if ((unsigned int) p_face >= p_texture->m_faces || p_level >= p_texture->m_levels) {
			*p_surface = 0;
			return c_fail;
		}
		Surface& surface = p_texture->m_surfaces[p_face * p_texture->m_levels + p_level];
		surface.m_refs++;
		*p_surface = &surface;
		return 0;
	}
	virtual Result LockSurface(Surface* p_surface, LockedRect* p_locked, const Rect* p_rect, ULong p_flags)
	{
		unsigned int pitch, rows;
		if (!p_surface) {
			return c_fail;
		}
		Allocate(*p_surface);
		FormatSize(p_surface->m_format, p_surface->m_width, p_surface->m_height, &pitch, &rows);
		size_t offset = 0;
		if (p_rect) {
			if (p_rect->left < 0 || p_rect->top < 0 || p_rect->left >= p_rect->right || p_rect->top >= p_rect->bottom ||
				p_rect->right > (Long) p_surface->m_width || p_rect->bottom > (Long) p_surface->m_height) {
				return c_fail;
			}
			unsigned int pixel, one;
			FormatSize(p_surface->m_format, 1, 1, &pixel, &one);
			offset = p_rect->top * pitch + p_rect->left * pixel;
		}
		if (offset >= p_surface->m_data.size()) {
			return c_fail;
		}
		p_locked->Pitch = pitch;
		p_locked->pBits = &p_surface->m_data[offset];
		p_surface->m_readOnly = (p_flags & D3DLOCK_READONLY) != 0;
		return 0;
	}
	virtual Result UnlockSurface(Surface* p_surface)
	{
		Texture* texture = p_surface->m_texture;
		if (texture && p_surface->m_pool != D3DPOOL_SYSTEMMEM && !p_surface->m_readOnly) {
			SetSource(texture, 0);
			if (texture->m_gpu) {
				Upload(texture, *p_surface, *p_surface);
			}
		}
		return 0;
	}
	virtual Result GetSurfaceDesc(Surface* p_surface, SurfaceDesc* p_desc)
	{
		unsigned int pitch, rows;
		FormatSize(p_surface->m_format, p_surface->m_width, p_surface->m_height, &pitch, &rows);
		memset(p_desc, 0, sizeof(*p_desc));
		p_desc->Format = (Format) p_surface->m_format;
		p_desc->Type = D3DRTYPE_SURFACE;
		p_desc->Usage = p_surface->m_usage;
		p_desc->Pool = (Pool) p_surface->m_pool;
		p_desc->Size = pitch * rows;
		p_desc->Width = p_surface->m_width;
		p_desc->Height = p_surface->m_height;
		return 0;
	}
	virtual ULong ReleaseSurface(Surface* p_surface)
	{
		if (!p_surface) {
			return 0;
		}
		int refs = --p_surface->m_refs;
		// A texture's and the targets' surfaces belong to them.
		if (refs <= 0 && !p_surface->m_texture && p_surface != &m_backBuffer && p_surface != &m_depthSurface) {
			delete p_surface;
		}
		return refs > 0 ? refs : 0;
	}
	virtual Result LoadSurface(Surface* p_dest, Surface* p_source, ULong)
	{
		if (p_dest->m_width != p_source->m_width || p_dest->m_height != p_source->m_height) {
			return c_fail;
		}
		LockedRect from, to;
		LockSurface(p_source, &from, NULL, D3DLOCK_READONLY);
		LockSurface(p_dest, &to, NULL, 0);
		bool done = gfx::CopyPixels(to, p_dest->m_format, from, p_source->m_format, p_dest->m_width, p_dest->m_height);
		UnlockSurface(p_dest);
		return done ? 0 : c_fail;
	}
	virtual Result CreateImageSurface(unsigned int p_width, unsigned int p_height, int p_format, Surface** p_surface)
	{
		Surface* surface = new Surface();
		SetSurface(*surface, p_width, p_height, p_format, 2 /* system memory */);
		surface->m_refs = 1;
		*p_surface = surface;
		return 0;
	}
	// The screen as Direct3D's front buffer shows it: in a window, our picture stretched over the window's client area at
	// its place, black elsewhere. In full screen Direct3D's front buffer has the back buffer's size: the picture at 0, 0.
	virtual Result GetFrontBuffer(Surface* p_surface)
	{
		Bytes picture;
		if (!ReadBack(picture)) {
			return c_fail;
		}
		int x = 0, y = 0, width = m_width, height = m_height;
		if (m_windowed) {
			SDL_GetWindowPosition(m_window, &x, &y);
			Platform::GetWindowSize(&width, &height);
		}
		Allocate(*p_surface);
		memset(&p_surface->m_data[0], 0, p_surface->m_data.size());
		for (int row = 0; row < height; row++) {
			int to = y + row;
			if (to < 0 || to >= (int) p_surface->m_height) {
				continue;
			}
			const unsigned char* from = &picture[(size_t) (row * (int) m_height / height) * m_width * 4];
			unsigned char* line = &p_surface->m_data[(size_t) to * p_surface->m_width * 4];
			for (int column = x < 0 ? -x : 0; column < width && x + column < (int) p_surface->m_width; column++) {
				memcpy(line + (x + column) * 4, from + column * (int) m_width / width * 4, 4);
			}
		}
		return 0;
	}

private:
	void ResetState()
	{
		memset(m_states, 0, sizeof(m_states));
		memset(m_stageStates, 0, sizeof(m_stageStates));
		memset(m_textures, 0, sizeof(m_textures));
		memset(&m_viewport, 0, sizeof(m_viewport));
		m_fvf = 0;
		m_stream = 0;
		m_stride = 0;
		m_indices = 0;
		m_baseVertex = 0;
		memset(&m_world, 0, sizeof(m_world));
		m_world._11 = m_world._22 = m_world._33 = m_world._44 = 1.0f;
		m_view = m_projection = m_textureMatrices[0] = m_textureMatrices[1] = m_world;
		memset(&m_material, 0, sizeof(m_material));
		memset(m_lights, 0, sizeof(m_lights));
		memset(m_lightSet, 0, sizeof(m_lightSet));
		memset(m_lightOn, 0, sizeof(m_lightOn));
		m_lightsChanged = 1;
		// Direct3D 8's defaults, where they are not 0.
		m_states[D3DRS_ZENABLE] = 1;
		m_states[D3DRS_ZWRITEENABLE] = 1;
		m_states[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
		m_states[D3DRS_FILLMODE] = D3DFILL_SOLID;
		m_states[D3DRS_SRCBLEND] = D3DBLEND_ONE;
		m_states[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
		m_states[D3DRS_CULLMODE] = D3DCULL_CCW;
		m_states[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
		m_states[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
		m_states[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
		m_states[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
		m_states[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
		m_states[D3DRS_STENCILMASK] = 0xffffffff;
		m_states[D3DRS_STENCILWRITEMASK] = 0xffffffff;
		m_states[D3DRS_TEXTUREFACTOR] = 0xffffffff;
		m_states[D3DRS_LIGHTING] = 1;
		m_states[D3DRS_COLORVERTEX] = 1;
		m_states[D3DRS_LOCALVIEWER] = 1;
		m_states[D3DRS_DIFFUSEMATERIALSOURCE] = 1;
		m_states[D3DRS_SPECULARMATERIALSOURCE] = 2;
		for (int i = 0; i < 8; i++) {
			m_stageStates[i][D3DTSS_COLOROP] = i ? D3DTOP_DISABLE : D3DTOP_MODULATE;
			m_stageStates[i][D3DTSS_ALPHAOP] = i ? D3DTOP_DISABLE : D3DTOP_SELECTARG1;
			m_stageStates[i][D3DTSS_COLORARG1] = D3DTA_TEXTURE;
			m_stageStates[i][D3DTSS_COLORARG2] = D3DTA_CURRENT;
			m_stageStates[i][D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
			m_stageStates[i][D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
			m_stageStates[i][D3DTSS_TEXCOORDINDEX] = i;
			m_stageStates[i][D3DTSS_ADDRESSU] = 1;
			m_stageStates[i][D3DTSS_ADDRESSV] = 1;
			m_stageStates[i][D3DTSS_MAGFILTER] = 1;
			m_stageStates[i][D3DTSS_MINFILTER] = 1;
		}
	}

	void ListModes()
	{
		if (!m_modes.empty()) {
			return;
		}
		SDL_DisplayID display = SDL_GetPrimaryDisplay();
		int count = 0;
		SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count);
		DisplayMode mode;
		GetAdapterDisplayMode(0, &mode);
		m_modes.push_back(mode);
		for (int i = 0; modes && i < count; i++) {
			mode.Width = modes[i]->w;
			mode.Height = modes[i]->h;
			mode.RefreshRate = (unsigned int) (modes[i]->refresh_rate + 0.5f);
			m_modes.push_back(mode);
		}
		SDL_free(modes);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
		// Full screen scales the picture and leaves the display's mode alone, so the sizes need not be the display's: the game
		// looks for its 640 x 480, and a Steam Deck's screen, for one, may list its own 1280 x 800 only. The last is the
		// largest of the original's shape, as cDisplay::Init asks for it.
		unsigned int fitWidth = m_modes[0].Height * 4 / 3 & ~1u, fitHeight = m_modes[0].Height;
		if (fitWidth > m_modes[0].Width) {
			fitWidth = m_modes[0].Width;
			fitHeight = fitWidth * 3 / 4;
		}
		const unsigned int c_sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200},
			{fitWidth, fitHeight}};
		for (unsigned int i = 0; i < sizeof(c_sizes) / sizeof(c_sizes[0]); i++) {
			mode = m_modes[0];
			bool there = c_sizes[i][0] > mode.Width || c_sizes[i][1] > mode.Height;
			for (size_t k = 0; k < m_modes.size(); k++) {
				there = there || (m_modes[k].Width == c_sizes[i][0] && m_modes[k].Height == c_sizes[i][1]);
			}
			if (!there) {
				mode.Width = c_sizes[i][0];
				mode.Height = c_sizes[i][1];
				m_modes.push_back(mode);
			}
		}
#endif
#ifndef __EMSCRIPTEN__
		// PLUS: smaller pictures of the desktop's shape, which is wide on most screens. Full screen is a borderless window on
		// Windows too with this backend.
		static const unsigned int c_heights[] = {480, 540, 600, 720, 800, 900, 1080, 1200, 1440, 1600, 1800, 2160};
		for (unsigned int i = 0; ScaledSizes() && i < sizeof(c_heights) / sizeof(c_heights[0]); i++) {
			mode = m_modes[0];
			unsigned int width = (c_heights[i] * mode.Width / mode.Height + 1) & ~1u;
			bool there = c_heights[i] >= mode.Height || width < 640;
			for (size_t k = 0; k < m_modes.size(); k++) {
				there = there || (m_modes[k].Width == width && m_modes[k].Height == c_heights[i]);
			}
			if (!there) {
				mode.Width = width;
				mode.Height = c_heights[i];
				m_modes.push_back(mode);
			}
		}
#endif
	}

	SDL_GPUShader* Shader(SDL_GPUShaderStage p_stage, const unsigned char* p_spirv, size_t p_spirvSize,
						  const unsigned char* p_dxil, size_t p_dxilSize, const unsigned char* p_msl, size_t p_mslSize,
						  const unsigned char* p_wgsl, size_t p_wgslSize, int p_uniforms = -1, int p_samplers = -1)
	{
		SDL_GPUShaderCreateInfo info;
		SDL_zero(info);
		info.stage = p_stage;
		info.entrypoint = "main";
		SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(m_gpu);
		if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
			info.format = SDL_GPU_SHADERFORMAT_DXIL;
			info.code = p_dxil;
			info.code_size = p_dxilSize;
		}
		else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
			info.format = SDL_GPU_SHADERFORMAT_SPIRV;
			info.code = p_spirv;
			info.code_size = p_spirvSize;
		}
		else if (formats & SDL_GPU_SHADERFORMAT_WGSL) {
			info.format = SDL_GPU_SHADERFORMAT_WGSL;
			info.code = p_wgsl;
			info.code_size = p_wgslSize - 1;
		}
		else {
			info.format = SDL_GPU_SHADERFORMAT_MSL;
			info.entrypoint = "main0";
			info.code = p_msl;
			info.code_size = p_mslSize - 1;
		}
		// The enhanced shaders have the lights in the fragment shader.
		info.num_uniform_buffers = p_uniforms >= 0 ? p_uniforms : (p_stage == SDL_GPU_SHADERSTAGE_VERTEX) != (m_enhanced != 0) ? 2 : 1;
		info.num_samplers = p_samplers >= 0 ? p_samplers : p_stage == SDL_GPU_SHADERSTAGE_FRAGMENT ? 4 : 0;
		return SDL_CreateGPUShader(m_gpu, &info);
	}

	int CreateShaders()
	{
		if (m_vertexShader) {
			return 1;
		}
		m_enhanced = Enhanced();
		m_vertexShader = m_enhanced ? Shader(SDL_GPU_SHADERSTAGE_VERTEX, g_enhanced_vert_spv, sizeof(g_enhanced_vert_spv),
										  g_enhanced_vert_dxil, sizeof(g_enhanced_vert_dxil), g_enhanced_vert_msl,
										  sizeof(g_enhanced_vert_msl), g_enhanced_vert_wgsl, sizeof(g_enhanced_vert_wgsl))
									: Shader(SDL_GPU_SHADERSTAGE_VERTEX, g_screen_vert_spv, sizeof(g_screen_vert_spv),
			g_screen_vert_dxil, sizeof(g_screen_vert_dxil), g_screen_vert_msl, sizeof(g_screen_vert_msl),
			g_screen_vert_wgsl, sizeof(g_screen_vert_wgsl));
		m_fragmentShader = m_enhanced ? Shader(SDL_GPU_SHADERSTAGE_FRAGMENT, g_enhanced_frag_spv, sizeof(g_enhanced_frag_spv),
											g_enhanced_frag_dxil, sizeof(g_enhanced_frag_dxil), g_enhanced_frag_msl,
											sizeof(g_enhanced_frag_msl), g_enhanced_frag_wgsl, sizeof(g_enhanced_frag_wgsl))
									  : Shader(SDL_GPU_SHADERSTAGE_FRAGMENT, g_screen_frag_spv, sizeof(g_screen_frag_spv),
			g_screen_frag_dxil, sizeof(g_screen_frag_dxil), g_screen_frag_msl, sizeof(g_screen_frag_msl),
			g_screen_frag_wgsl, sizeof(g_screen_frag_wgsl));
		if (!m_vertexShader || !m_fragmentShader) {
			return 0;
		}
		if (m_white) {
			return 1;
		}
		m_white = GpuTexture(1, 1, 1, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		m_whiteCube = GpuTexture(1, 1, 1, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 6, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (!m_white || !m_whiteCube) {
			return 0;
		}
		WhiteTexel(m_white, 0);
		for (unsigned int face = 0; face < 6; face++) {
			WhiteTexel(m_whiteCube, face);
		}
		return 1;
	}

	void WhiteTexel(SDL_GPUTexture* p_texture, unsigned int p_layer)
	{
		sUpload upload = {p_texture, p_layer, 0, 1, 1, ArenaSpace(4)};
		memset(&m_uploadArena[upload.m_offset], 0xff, 4);
		Command(eUpload, (unsigned int) m_uploads.size());
		m_uploads.push_back(upload);
	}

	SDL_GPUTexture* GpuTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels,
							   SDL_GPUTextureFormat p_format, unsigned int p_faces, SDL_GPUTextureUsageFlags p_usage,
							   SDL_GPUSampleCount p_samples = SDL_GPU_SAMPLECOUNT_1)
	{
		SDL_GPUTextureCreateInfo info;
		SDL_zero(info);
		info.type = p_faces == 6 ? SDL_GPU_TEXTURETYPE_CUBE : SDL_GPU_TEXTURETYPE_2D;
		info.format = p_format;
		info.usage = p_usage;
		info.width = p_width;
		info.height = p_height;
		info.layer_count_or_depth = p_faces;
		info.num_levels = p_levels;
		info.sample_count = p_samples;
		return SDL_CreateGPUTexture(m_gpu, &info);
	}

	// What the enhanced picture needs beyond the colour and depth targets.
	int CreateEnhancedTargets()
	{
		if (!m_enhanced) {
			return 1;
		}
		const SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		const SDL_GPUTextureUsageFlags both = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
		unsigned int width = m_width / 2 ? m_width / 2 : 1, height = m_height / 2 ? m_height / 2 : 1;
		if (m_samples != SDL_GPU_SAMPLECOUNT_1) {
			m_multi = GpuTexture(m_width, m_height, 1, format, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, m_samples);
			if (!m_multi) {
				return 0;
			}
		}
		m_scene = GpuTexture(m_width, m_height, 1, format, 1, both);
		m_bloom = GpuTexture(width, height, width > 16 && height > 16 ? 4 : 1, format, 1, both);
		m_brightPipeline = PostPipeline(SDL_GPU_SAMPLECOUNT_1, 0);
		m_compositePipeline = PostPipeline(m_samples, 1);
		SDL_GPUSamplerCreateInfo info;
		SDL_zero(info);
		info.min_filter = info.mag_filter = SDL_GPU_FILTER_LINEAR;
		info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
		info.address_mode_u = info.address_mode_v = info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		info.max_lod = 1000.0f;
		m_postSampler = SDL_CreateGPUSampler(m_gpu, &info);
		return m_scene && m_bloom && m_brightPipeline && m_compositePipeline && m_postSampler;
	}

	SDL_GPUGraphicsPipeline* PostPipeline(SDL_GPUSampleCount p_samples, int p_depth)
	{
		SDL_GPUShader* shaders[2];
		for (int i = 0; i < 2; i++) {
			SDL_GPUShaderStage stage = i ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
			shaders[i] = i ? Shader(stage, g_post_frag_spv, sizeof(g_post_frag_spv), g_post_frag_dxil, sizeof(g_post_frag_dxil),
								 g_post_frag_msl, sizeof(g_post_frag_msl), g_post_frag_wgsl, sizeof(g_post_frag_wgsl), 1, 2)
						   : Shader(stage, g_post_vert_spv, sizeof(g_post_vert_spv), g_post_vert_dxil, sizeof(g_post_vert_dxil),
								 g_post_vert_msl, sizeof(g_post_vert_msl), g_post_vert_wgsl, sizeof(g_post_vert_wgsl), 0, 0);
		}
		SDL_GPUColorTargetDescription target;
		SDL_zero(target);
		target.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		SDL_GPUGraphicsPipelineCreateInfo info;
		SDL_zero(info);
		info.vertex_shader = shaders[0];
		info.fragment_shader = shaders[1];
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.multisample_state.sample_count = p_samples;
		info.target_info.color_target_descriptions = &target;
		info.target_info.num_color_targets = 1;
		info.target_info.has_depth_stencil_target = p_depth != 0;
		if (p_depth) {
			info.target_info.depth_stencil_format = m_depthFormat;
		}
		SDL_GPUGraphicsPipeline* pipeline =
			shaders[0] && shaders[1] ? SDL_CreateGPUGraphicsPipeline(m_gpu, &info) : 0;
		SDL_ReleaseGPUShader(m_gpu, shaders[0]);
		SDL_ReleaseGPUShader(m_gpu, shaders[1]);
		return pipeline;
	}

	void ReleaseTargets()
	{
		SDL_ReleaseGPUTexture(m_gpu, m_colour);
		SDL_ReleaseGPUTexture(m_gpu, m_depth);
		SDL_ReleaseGPUTexture(m_gpu, m_multi);
		SDL_ReleaseGPUTexture(m_gpu, m_scene);
		SDL_ReleaseGPUTexture(m_gpu, m_bloom);
		SDL_ReleaseGPUGraphicsPipeline(m_gpu, m_brightPipeline);
		SDL_ReleaseGPUGraphicsPipeline(m_gpu, m_compositePipeline);
		SDL_ReleaseGPUSampler(m_gpu, m_postSampler);
		m_colour = m_depth = m_multi = m_scene = m_bloom = 0;
		m_brightPipeline = m_compositePipeline = 0;
		m_postSampler = 0;
	}

	// Everything that is made for one look or the other. Between two frames.
	void ReleaseLook()
	{
		for (PipelineMap::iterator it = m_pipelines.begin(); it != m_pipelines.end(); ++it) {
			SDL_ReleaseGPUGraphicsPipeline(m_gpu, it->second);
		}
		m_pipelines.clear();
		for (SamplerMap::iterator it = m_samplers.begin(); it != m_samplers.end(); ++it) {
			SDL_ReleaseGPUSampler(m_gpu, it->second);
		}
		m_samplers.clear();
		SDL_ReleaseGPUShader(m_gpu, m_vertexShader);
		SDL_ReleaseGPUShader(m_gpu, m_fragmentShader);
		m_vertexShader = m_fragmentShader = 0;
	}

	void ChangeLook()
	{
		SDL_WaitForGPUIdle(m_gpu);
		ReleaseLook();
		ReleaseTargets();
		m_enhanced = Enhanced();
		if (!CreateShaders() || !CreateTargets(&m_params)) {
			Log("changing the look: %s", SDL_GetError());
			m_lost = 1;
			return;
		}
		MakePipelines();
	}

	// Bloom and colour over p_viewport of the picture drawn so far, which the last pass resolved into m_colour.
	void PostProcess(SDL_GPUCommandBuffer* p_commands, const Viewport& p_viewport)
	{
		SDL_GPUBlitInfo blit;
		SDL_zero(blit);
		blit.source.texture = m_colour;
		blit.source.w = blit.destination.w = m_width;
		blit.source.h = blit.destination.h = m_height;
		blit.destination.texture = m_scene;
		blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
		blit.filter = SDL_GPU_FILTER_NEAREST;
		SDL_BlitGPUTexture(p_commands, &blit);

		unsigned int width = m_width / 2 ? m_width / 2 : 1, height = m_height / 2 ? m_height / 2 : 1;
		float numbers[4] = {0.0f, 1.0f / width, 1.0f / height, 0.0f};
		SDL_GPUColorTargetInfo colour;
		SDL_zero(colour);
		colour.texture = m_bloom;
		colour.load_op = SDL_GPU_LOADOP_CLEAR; // another view's glow does not bleed into this one
		colour.store_op = SDL_GPU_STOREOP_STORE;
		SDL_GPUTextureSamplerBinding textures[2] = {{m_scene, m_postSampler}, {m_white, m_postSampler}};
		SDL_GPUViewport half = {p_viewport.X * 0.5f, p_viewport.Y * 0.5f, p_viewport.Width * 0.5f, p_viewport.Height * 0.5f, 0.0f, 1.0f};
		SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(p_commands, &colour, 1, 0);
		SDL_BindGPUGraphicsPipeline(pass, m_brightPipeline);
		SDL_SetGPUViewport(pass, &half);
		SDL_PushGPUFragmentUniformData(p_commands, 0, numbers, sizeof(numbers));
		SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
		SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
		SDL_EndGPURenderPass(pass);
		if (width > 16 && height > 16) {
			SDL_GenerateMipmapsForGPUTexture(p_commands, m_bloom);
		}

		sClear keep;
		memset(&keep, 0, sizeof(keep));
		pass = BeginPass(p_commands, &keep);
		SDL_BindGPUGraphicsPipeline(pass, m_compositePipeline);
		SDL_Rect scissor = {(int) p_viewport.X, (int) p_viewport.Y, (int) p_viewport.Width, (int) p_viewport.Height};
		SDL_SetGPUScissor(pass, &scissor);
		numbers[0] = 1.0f;
		numbers[1] = 1.0f / m_width;
		numbers[2] = 1.0f / m_height;
		SDL_PushGPUFragmentUniformData(p_commands, 0, numbers, sizeof(numbers));
		textures[1].texture = m_bloom;
		SDL_BindGPUFragmentSamplers(pass, 0, textures, 2);
		SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
		SDL_EndGPURenderPass(pass);
	}

	// Test: with LR2_GFX_NOPRESENT no window shows the pictures, and only the frames that are dumped are drawn (replays on
	// a software Vulkan driver, and under Wine, where presenting to a hidden window takes a third of a second).
	static SDL_Window* PresentWindow()
	{
		return getenv("LR2_GFX_NOPRESENT") ? 0 : (SDL_Window*) Platform::SdlWindow();
	}

	int CreateTargets(const PresentParams* p_params)
	{
		m_width = p_params->BackBufferWidth;
		m_height = p_params->BackBufferHeight;
		m_windowed = p_params->Windowed;
		if (!m_width || !m_height) {
			int width, height;
			Platform::GetWindowSize(&width, &height);
			m_width = width;
			m_height = height;
		}
		m_colour = GpuTexture(m_width, m_height, 1, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 1,
			SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		m_samples = m_enhanced && SDL_GPUTextureSupportsSampleCount(m_gpu, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, SDL_GPU_SAMPLECOUNT_4) &&
							SDL_GPUTextureSupportsSampleCount(m_gpu, m_depthFormat, SDL_GPU_SAMPLECOUNT_4)
						? SDL_GPU_SAMPLECOUNT_4
						: SDL_GPU_SAMPLECOUNT_1;
		m_depth = GpuTexture(m_width, m_height, 1, m_depthFormat, 1, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, m_samples);
		if (!m_colour || !m_depth || !CreateEnhancedTargets()) {
			return 0;
		}
		SetSurface(m_backBuffer, m_width, m_height, D3DFMT_X8R8G8B8, 0);
		SetSurface(m_depthSurface, m_width, m_height, D3DFMT_D24S8, 0);
		m_viewport.X = m_viewport.Y = 0;
		m_viewport.Width = m_width;
		m_viewport.Height = m_height;
		m_viewport.MinZ = 0.0f;
		m_viewport.MaxZ = 1.0f;
		// A new target holds anything.
		sClear clear = {D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 0, 1.0f};
		Command(eClear, (unsigned int) m_clears.size());
		m_clears.push_back(clear);

		if (m_claimed) {
			// Windowed Direct3D 8 shows a frame at once; full screen follows the game's vsync setting.
			int vsync = VerticalSync() >= 0 ? VerticalSync() // PLUS
											: !p_params->Windowed &&
												  p_params->FullScreen_PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE;
			SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
			if (!vsync && SDL_WindowSupportsGPUPresentMode(m_gpu, m_window, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
				mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
			}
			SDL_SetGPUSwapchainParameters(m_gpu, m_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
			m_vsync = VerticalSync();
		}
		return 1;
	}

	static void SetSurface(Surface& p_surface, unsigned int p_width, unsigned int p_height, int p_format, int p_pool)
	{
		p_surface.m_texture = 0;
		p_surface.m_face = 0;
		p_surface.m_level = 0;
		p_surface.m_width = p_width;
		p_surface.m_height = p_height;
		p_surface.m_format = p_format;
		p_surface.m_pool = p_pool;
		p_surface.m_usage = 0;
		p_surface.m_refs = 0;
		p_surface.m_readOnly = 0;
	}

	static void Allocate(Surface& p_surface)
	{
		if (p_surface.m_data.empty()) {
			unsigned int pitch, rows;
			FormatSize(p_surface.m_format, p_surface.m_width, p_surface.m_height, &pitch, &rows);
			p_surface.m_data.resize((size_t) pitch * rows);
		}
	}

	Result MakeTexture(unsigned int p_width, unsigned int p_height, unsigned int p_levels, ULong p_usage,
					   int p_format, int p_pool, unsigned int p_faces, Texture** p_texture)
	{
		*p_texture = 0;
		if (!p_width || !p_height || !IsTextureFormat(p_format)) {
			return c_fail;
		}
		if (!p_levels) { // the whole chain
			for (unsigned int size = p_width > p_height ? p_width : p_height; size; size >>= 1) {
				p_levels++;
			}
		}
		Texture* texture = new Texture;
		texture->m_levels = p_levels;
		texture->m_faces = p_faces;
		texture->m_gpu = 0;
		texture->m_width = p_width;
		texture->m_height = p_height;
		texture->m_format = p_format;
		texture->m_source = 0;
		texture->m_users = 0;
		texture->m_gone = 0;
		texture->m_surfaces.resize(p_faces * p_levels);
		for (unsigned int face = 0; face < p_faces; face++) {
			for (unsigned int level = 0; level < p_levels; level++) {
				Surface& surface = texture->m_surfaces[face * p_levels + level];
				unsigned int width = p_width >> level, height = p_height >> level;
				SetSurface(surface, width ? width : 1, height ? height : 1, p_format, p_pool);
				surface.m_texture = texture;
				surface.m_face = face;
				surface.m_level = level;
				surface.m_usage = p_usage;
			}
		}
		if (p_pool != D3DPOOL_SYSTEMMEM) {
			texture->m_gpu =
				GpuTexture(p_width, p_height, p_levels, GpuFormat(p_format), p_faces, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			if (!texture->m_gpu && !m_lost) { // while lost, Recover makes it
				Log("texture %ux%u format %d: %s", p_width, p_height, p_format, SDL_GetError());
				delete texture;
				return c_fail;
			}
			m_drawn.push_back(texture);
		}
		*p_texture = texture;
		return 0;
	}

	void SetSource(Texture* p_texture, Texture* p_source)
	{
		Texture* old = p_texture->m_source;
		if (old == p_source) {
			return;
		}
		p_texture->m_source = p_source;
		if (p_source) {
			p_source->m_users++;
		}
		if (old && !--old->m_users && old->m_gone) {
			delete old;
		}
	}

	void Submit(SDL_GPUCommandBuffer* p_commands)
	{
		if (!SDL_SubmitGPUCommandBuffer(p_commands)) {
			Log("present %u: submit: %s", m_presents, SDL_GetError());
			m_lost = 1;
		}
	}

	// The device is gone (a driver reset or update, the adapter removed): a new one, with the textures uploaded again from
	// their copies in memory. The game is not told; its handles stay good. Tried once a second until it works.
	// -> 0 if there is no device yet
	int Recover()
	{
		Uint64 now = SDL_GetTicks();
		if (m_retry && now < m_retry) {
			return 0;
		}
		Finish(); // the recorded frame names the old objects
		ReleaseGpuObjects();
		for (unsigned int i = 0; i < m_drawn.size(); i++) {
			SDL_ReleaseGPUTexture(m_gpu, m_drawn[i]->m_gpu);
			m_drawn[i]->m_gpu = 0;
		}
		Close();
		m_lost = 0;
		if (!Rebuild()) {
			m_lost = 1;
			m_retry = now + 1000;
			Log("the device cannot be made again: %s", SDL_GetError());
			// Ten seconds of it: say so, once. The sound goes on, so the player would not know.
			if (++m_failures == 10 && !m_told) {
				m_told = 1;
				Platform::ErrorBox("The graphics device was lost and cannot be made again.\n"
								   "The game keeps trying. To stop it, close its window.");
			}
			return 0;
		}
		m_retry = 0;
		m_failures = 0;
		Log("the device is made again at present %u, %u textures", m_presents, (unsigned int) m_drawn.size());
		return 1;
	}

	int Rebuild()
	{
		if (m_loseFailures > 0) {
			m_loseFailures--;
			return 0;
		}
		if (!Open()) {
			return 0;
		}
		m_window = PresentWindow();
		if (m_window) {
			m_claimed = SDL_ClaimWindowForGPUDevice(m_gpu, m_window);
			if (!m_claimed) {
				return 0;
			}
		}
		Viewport viewport = m_viewport; // the game's, which CreateTargets sets to the whole target
		if (!CreateShaders() || !CreateTargets(&m_params)) {
			return 0;
		}
		MakePipelines();
		m_viewport = viewport;
		for (unsigned int i = 0; i < m_drawn.size(); i++) {
			Texture* texture = m_drawn[i];
			texture->m_gpu = GpuTexture(texture->m_width, texture->m_height, texture->m_levels,
				GpuFormat(texture->m_format), texture->m_faces, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			if (!texture->m_gpu) {
				return 0;
			}
			if (texture->m_source) {
				UpdateTexture(texture->m_source, texture);
				continue;
			}
			for (unsigned int k = 0; k < texture->m_surfaces.size(); k++) {
				if (!texture->m_surfaces[k].m_data.empty()) {
					Upload(texture, texture->m_surfaces[k], texture->m_surfaces[k]);
				}
			}
		}
		return !m_lost;
	}

	// Room in the upload arena, at an offset every driver takes as it is.
	unsigned int ArenaSpace(size_t p_size)
	{
		unsigned int offset = (unsigned int) ((m_uploadArena.size() + 511) & ~(size_t) 511);
		m_uploadArena.resize(offset + p_size);
		return offset;
	}

	void Upload(Texture* p_texture, const Surface& p_to, const Surface& p_from)
	{
		unsigned int pitch, rows, fromPitch, fromRows;
		int format = IsDxt(p_from.m_format) ? p_from.m_format : D3DFMT_A8R8G8B8;
		FormatSize(format, p_to.m_width, p_to.m_height, &pitch, &rows);
		FormatSize(p_from.m_format, p_from.m_width, p_from.m_height, &fromPitch, &fromRows);
		sUpload upload = {p_texture->m_gpu, p_to.m_face, p_to.m_level, p_to.m_width, p_to.m_height,
			ArenaSpace((size_t) pitch * rows)};
		LockedRect from = {(int) fromPitch, (void*) &p_from.m_data[0]};
		LockedRect to = {(int) pitch, &m_uploadArena[upload.m_offset]};
		gfx::CopyPixels(to, format, from, p_from.m_format, p_to.m_width, p_to.m_height);
		if (p_from.m_format == D3DFMT_X8R8G8B8) { // the fourth byte of an X8 texel reads as 1
			for (size_t i = 3; i < (size_t) pitch * rows; i += 4) {
				m_uploadArena[upload.m_offset + i] = 0xff;
			}
		}
		Command(eUpload, (unsigned int) m_uploads.size());
		m_uploads.push_back(upload);
		// Loading: many textures and no frame. Wait, or the upload buffers pile up and the 32-bit address space runs out.
		if (m_uploadArena.size() > 8 << 20) {
			Flush();
			SDL_WaitForGPUIdle(m_gpu);
		}
	}

	void Command(eCommand p_type, unsigned int p_index)
	{
		sCommand command = {p_type, p_index};
		m_commands.push_back(command);
	}

	// Copies vertices of the current format into the arena. -> the first one's number
	unsigned int Convert(const void* p_vertices, unsigned int p_stride, unsigned int p_count)
	{
		unsigned int diffuse = 0, specular = 0, coords = 0, normal = 0;
		int screen = (m_fvf & D3DFVF_XYZRHW) != 0;
		unsigned int offset = screen ? 16 : 12;
		if (m_fvf & D3DFVF_NORMAL) {
			normal = offset;
			offset += 12;
		}
		if (m_fvf & D3DFVF_DIFFUSE) {
			diffuse = offset;
			offset += 4;
		}
		if (m_fvf & D3DFVF_SPECULAR) {
			specular = offset;
			offset += 4;
		}
		unsigned int sets = (m_fvf >> 8) & 0xf;
		coords = offset;
		unsigned int first = (unsigned int) m_vertices.size();
		m_vertices.resize(first + p_count);
		const unsigned char* from = (const unsigned char*) p_vertices;
		for (unsigned int i = 0; i < p_count; i++, from += p_stride) {
			sVertex& vertex = m_vertices[first + i];
			memcpy(&vertex.m_x, from, screen ? 16 : 12);
			if (!screen) {
				vertex.m_rhw = 1.0f;
			}
			memset(vertex.m_normal, 0, sizeof(vertex.m_normal));
			if (normal) {
				memcpy(vertex.m_normal, from + normal, 12);
			}
			vertex.m_diffuse = 0xffffffff;
			vertex.m_specular = 0;
			vertex.m_u0 = vertex.m_v0 = vertex.m_u1 = vertex.m_v1 = 0.0f;
			if (diffuse) {
				memcpy(&vertex.m_diffuse, from + diffuse, 4);
			}
			if (specular) {
				memcpy(&vertex.m_specular, from + specular, 4);
			}
			if (sets > 0) {
				memcpy(&vertex.m_u0, from + coords, 8);
			}
			if (sets > 1) {
				memcpy(&vertex.m_u1, from + coords + 8, 8);
			}
		}
		return first;
	}

	// Where the picture goes on a screen of this size: a window is stretched over, as Direct3D 8's Present does; full
	// screen keeps the picture's shape, centred.
	Viewport Placement(unsigned int p_width, unsigned int p_height) const
	{
		Viewport shown = {0, 0, p_width, p_height, 0.0f, 1.0f};
		if (!m_windowed) {
			if ((unsigned long long) p_width * m_height > (unsigned long long) p_height * m_width) {
				shown.Width = p_height * m_width / m_height;
				shown.X = (p_width - shown.Width) / 2;
			}
			else {
				shown.Height = p_width * m_height / m_width;
				shown.Y = (p_height - shown.Height) / 2;
			}
		}
		return shown;
	}

	Viewport ClampedViewport() const
	{
		Viewport viewport = m_viewport;
		if (viewport.X >= m_width || viewport.Y >= m_height) {
			viewport.X = viewport.Y = 0;
		}
		if (!viewport.Width || viewport.X + viewport.Width > m_width) {
			viewport.Width = m_width - viewport.X;
		}
		if (!viewport.Height || viewport.Y + viewport.Height > m_height) {
			viewport.Height = m_height - viewport.Y;
		}
		return viewport;
	}

	SDL_GPUSampler* Sampler(const ULong* p_stage)
	{
		unsigned int u = p_stage[D3DTSS_ADDRESSU], v = p_stage[D3DTSS_ADDRESSV];
		unsigned int min = p_stage[D3DTSS_MINFILTER], mag = p_stage[D3DTSS_MAGFILTER];
		unsigned int mip = p_stage[D3DTSS_MIPFILTER], level = p_stage[D3DTSS_MAXMIPLEVEL];
		unsigned long long key = (u & 7) | (v & 7) << 3 | (min & 7) << 6 | (mag & 7) << 9 | (mip & 7) << 12 |
								 (unsigned long long) (level & 0xff) << 15 |
								 (unsigned long long) (p_stage[D3DTSS_MIPMAPLODBIAS] & 0xffffffffu) << 23;
		SamplerMap::iterator it = m_samplers.find(key);
		if (it != m_samplers.end()) {
			return it->second;
		}
		SDL_GPUSamplerCreateInfo info;
		SDL_zero(info);
		info.min_filter = min >= 2 ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
		info.mag_filter = mag >= 2 ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
		info.mipmap_mode = mip >= 2 ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
		static const SDL_GPUSamplerAddressMode c_modes[] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
			SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT,
			SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
		info.address_mode_u = c_modes[u < 5 ? u : 0];
		info.address_mode_v = c_modes[v < 5 ? v : 0];
		info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		float bias;
		unsigned int bits = p_stage[D3DTSS_MIPMAPLODBIAS];
		memcpy(&bias, &bits, 4);
		info.mip_lod_bias = bias;
		if (m_enhanced && min >= 2 && mag >= 2 && mip) {
			info.enable_anisotropy = true;
			info.max_anisotropy = 8.0f;
			info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
		}
		info.min_lod = (float) level;
		// No mip filter: the top level only. A little above 0, so that minification stays minification.
		info.max_lod = mip ? 1000.0f : level + 0.25f;
		SDL_GPUSampler* sampler = SDL_CreateGPUSampler(m_gpu, &info);
		m_samplers[key] = sampler;
		return sampler;
	}

	// One ZBIAS step in the depth format's smallest differences (tools: LR2_GFX_ZBIAS).
	static float DepthBiasUnits()
	{
		const char* value = getenv("LR2_GFX_ZBIAS");
		return value ? (float) atof(value) : 84.0f; // 0.000005 of a 24-bit depth range, as d3d8to9 takes it
	}

	SDL_GPUGraphicsPipeline* Pipeline(const sPipelineState& p_state)
	{
		unsigned long long key = p_state.Key();
		PipelineMap::iterator it = m_pipelines.find(key);
		if (it != m_pipelines.end()) {
			return it->second;
		}

		SDL_GPUVertexBufferDescription buffer;
		SDL_zero(buffer);
		buffer.pitch = sizeof(sVertex);
		buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
		const SDL_GPUVertexAttribute attributes[] = {
			{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0},
			{1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 16},
			{2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 20},
			{3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 24},
			{4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 32},
			{5, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 40},
		};

		SDL_GPUColorTargetDescription target;
		SDL_zero(target);
		target.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		target.blend_state.enable_blend = p_state.m_blend != 0;
		target.blend_state.src_color_blendfactor = BlendFactor(p_state.m_srcBlend, 0);
		target.blend_state.dst_color_blendfactor = BlendFactor(p_state.m_dstBlend, 0);
		target.blend_state.src_alpha_blendfactor = BlendFactor(p_state.m_srcBlend, 1);
		target.blend_state.dst_alpha_blendfactor = BlendFactor(p_state.m_dstBlend, 1);
		target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
		target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		if (!p_state.m_colourWrite) {
			target.blend_state.enable_color_write_mask = true;
			target.blend_state.color_write_mask = 0;
		}

		SDL_GPUGraphicsPipelineCreateInfo info;
		SDL_zero(info);
		info.vertex_shader = m_vertexShader;
		info.fragment_shader = m_fragmentShader;
		info.vertex_input_state.vertex_buffer_descriptions = &buffer;
		info.vertex_input_state.num_vertex_buffers = 1;
		info.vertex_input_state.vertex_attributes = attributes;
		info.vertex_input_state.num_vertex_attributes = 6;
		static const SDL_GPUPrimitiveType c_primitives[] = {SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
			SDL_GPU_PRIMITIVETYPE_POINTLIST, SDL_GPU_PRIMITIVETYPE_LINELIST, SDL_GPU_PRIMITIVETYPE_LINESTRIP,
			SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP};
		info.primitive_type = c_primitives[p_state.m_primitive < 6 ? p_state.m_primitive : 0];
		info.rasterizer_state.fill_mode = p_state.m_wireframe ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
		// CULL_CCW: the front is clockwise on the screen and the back is culled; CULL_CW the other way round.
		info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
		info.rasterizer_state.cull_mode = p_state.m_cull == D3DCULL_CCW  ? SDL_GPU_CULLMODE_BACK
										  : p_state.m_cull == D3DCULL_CW ? SDL_GPU_CULLMODE_FRONT
																		 : SDL_GPU_CULLMODE_NONE;
		info.rasterizer_state.enable_depth_clip = p_state.m_depthClip != 0;
		// Direct3D 8's ZBIAS has no defined scale: each level is a step of DepthBiasUnits towards the viewer.
		if (p_state.m_zBias) {
			info.rasterizer_state.enable_depth_bias = true;
			info.rasterizer_state.depth_bias_constant_factor = -(float) p_state.m_zBias * DepthBiasUnits();
		}
		info.depth_stencil_state.enable_depth_test = p_state.m_zTest != 0;
		info.depth_stencil_state.enable_depth_write = p_state.m_zWrite != 0;
		info.depth_stencil_state.compare_op = (SDL_GPUCompareOp) p_state.m_zFunc;
		info.depth_stencil_state.enable_stencil_test = p_state.m_stencil != 0;
		info.depth_stencil_state.compare_mask = (Uint8) p_state.m_readMask;
		info.depth_stencil_state.write_mask = (Uint8) p_state.m_writeMask;
		SDL_GPUStencilOpState stencil;
		SDL_zero(stencil);
		stencil.compare_op = (SDL_GPUCompareOp) p_state.m_stencilFunc;
		stencil.fail_op = StencilOp(p_state.m_fail);
		stencil.depth_fail_op = StencilOp(p_state.m_zfail);
		stencil.pass_op = StencilOp(p_state.m_pass);
		info.depth_stencil_state.front_stencil_state = stencil;
		info.depth_stencil_state.back_stencil_state = stencil;
		info.target_info.color_target_descriptions = &target;
		info.target_info.num_color_targets = 1;
		info.target_info.depth_stencil_format = m_depthFormat;
		info.target_info.has_depth_stencil_target = true;
		info.multisample_state.sample_count = m_samples;

		SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(m_gpu, &info);
		if (!pipeline) {
			Log("pipeline %llx: %s", key, SDL_GetError());
		}
		m_pipelines[key] = pipeline;
		m_pipelinesMade++;
		return pipeline;
	}

	// In a browser a pipeline is made at its first draw, which held up that picture (translating the shaders again for each,
	// in some browsers). All that the game was seen to use, in every scenario of tools/rt.py, are made with the
	// first picture instead, by draws of nothing. One that is missing here is made when it is needed, as before.
	void MakePipelines()
	{
#ifdef __EMSCRIPTEN__
		// primitive, blend, source, destination, z test, z write, z function, cull, stencil, depth clip, z bias
		static const unsigned char c_states[][11] = {
			{2, 0, 0, 0, 1, 1, 4, 3, 0, 1, 0}, {2, 1, 2, 4, 1, 0, 4, 1, 0, 1, 0}, {4, 0, 0, 0, 1, 1, 4, 1, 0, 0, 0},
			{4, 0, 0, 0, 1, 1, 4, 3, 0, 1, 0}, {4, 0, 0, 0, 1, 1, 8, 3, 1, 1, 0}, {4, 1, 1, 4, 1, 0, 4, 3, 0, 1, 0},
			{4, 1, 1, 4, 1, 0, 4, 3, 0, 1, 2}, {4, 1, 2, 2, 1, 0, 4, 1, 0, 0, 0}, {4, 1, 2, 2, 1, 0, 4, 1, 0, 1, 0},
			{4, 1, 2, 2, 1, 0, 4, 3, 0, 1, 0}, {4, 1, 2, 2, 1, 1, 4, 3, 0, 1, 0}, {4, 1, 2, 4, 1, 0, 4, 1, 0, 0, 0},
			{4, 1, 2, 4, 1, 0, 4, 1, 0, 1, 0}, {4, 1, 2, 4, 1, 0, 4, 3, 0, 1, 0}, {4, 1, 2, 4, 1, 0, 4, 3, 0, 1, 2},
			{4, 1, 5, 6, 1, 0, 4, 1, 0, 1, 0}, {4, 1, 5, 6, 1, 0, 4, 3, 0, 1, 0}, {4, 1, 5, 6, 1, 0, 8, 3, 0, 1, 0},
			{5, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0}, {5, 1, 1, 4, 0, 0, 0, 3, 0, 0, 0}, {5, 1, 1, 6, 0, 0, 0, 3, 0, 0, 0},
			{5, 1, 1, 6, 1, 0, 4, 1, 0, 1, 0}, {5, 1, 2, 2, 0, 0, 0, 3, 0, 0, 0}, {5, 1, 2, 2, 1, 0, 4, 1, 0, 1, 0},
			{5, 1, 2, 4, 0, 0, 0, 3, 0, 0, 0}, {5, 1, 2, 4, 1, 0, 4, 1, 0, 1, 0}, {5, 1, 5, 2, 0, 0, 0, 3, 0, 0, 0},
			{5, 1, 5, 6, 0, 0, 0, 3, 0, 0, 0}, {5, 1, 5, 6, 1, 0, 4, 1, 0, 1, 0},
		};
		sDraw draw;
		memset(&draw, 0, sizeof(draw));
		draw.m_viewport = ClampedViewport();
		draw.m_lights = -1;
		SDL_GPUSampler* sampler = Sampler(m_stageStates[0]);
		for (int i = 0; i < 4; i++) {
			draw.m_textures[i].texture = i < 2 ? m_white : m_whiteCube;
			draw.m_textures[i].sampler = sampler;
		}
		sVertex vertex; // so that there is a buffer to bind
		memset(&vertex, 0, sizeof(vertex));
		m_vertices.push_back(vertex);
		for (unsigned int i = 0; i < sizeof(c_states) / sizeof(c_states[0]); i++) {
			const unsigned char* from = c_states[i];
			sPipelineState state;
			memset(&state, 0, sizeof(state));
			state.m_primitive = from[0];
			state.m_blend = from[1];
			state.m_srcBlend = from[2];
			state.m_dstBlend = from[3];
			state.m_zTest = from[4];
			state.m_zWrite = from[5];
			state.m_zFunc = from[6];
			state.m_cull = from[7];
			if (from[8]) { // the game's one stencil state: the shadows
				state.m_stencil = 1;
				state.m_stencilFunc = D3DCMP_ALWAYS;
				state.m_fail = state.m_zfail = D3DSTENCILOP_KEEP;
				state.m_pass = D3DSTENCILOP_ZERO;
				state.m_readMask = state.m_writeMask = 0xff;
			}
			state.m_colourWrite = 1;
			state.m_depthClip = from[9];
			state.m_zBias = from[10];
			draw.m_pipeline = Pipeline(state);
			Push(draw);
		}
#endif
	}

	sPipelineState CurrentState(int p_primitive) const
	{
		sPipelineState state;
		memset(&state, 0, sizeof(state));
		state.m_primitive = p_primitive;
		if (m_states[D3DRS_ALPHABLENDENABLE]) {
			state.m_blend = 1;
			state.m_srcBlend = m_states[D3DRS_SRCBLEND];
			state.m_dstBlend = m_states[D3DRS_DESTBLEND];
		}
		if (m_states[D3DRS_ZENABLE]) {
			state.m_zTest = 1;
			state.m_zWrite = m_states[D3DRS_ZWRITEENABLE] != 0;
			state.m_zFunc = m_states[D3DRS_ZFUNC];
			state.m_zBias = m_states[D3DRS_ZBIAS] <= 16 ? m_states[D3DRS_ZBIAS] : 16;
		}
		state.m_cull = m_states[D3DRS_CULLMODE];
#ifndef __EMSCRIPTEN__ // there: RecordEdges
		state.m_wireframe = m_states[D3DRS_FILLMODE] == D3DFILL_WIREFRAME;
#endif
		if (m_states[D3DRS_STENCILENABLE]) {
			state.m_stencil = 1;
			state.m_stencilFunc = m_states[D3DRS_STENCILFUNC];
			state.m_fail = m_states[D3DRS_STENCILFAIL];
			state.m_zfail = m_states[D3DRS_STENCILZFAIL];
			state.m_pass = m_states[D3DRS_STENCILPASS];
			state.m_readMask = m_states[D3DRS_STENCILMASK] & 0xff;
			state.m_writeMask = m_states[D3DRS_STENCILWRITEMASK] & 0xff;
		}
		state.m_colourWrite = 1;
		return state;
	}

	static void Colour(ULong p_colour, float* p_out)
	{
		p_out[0] = ((p_colour >> 16) & 0xff) / 255.0f;
		p_out[1] = ((p_colour >> 8) & 0xff) / 255.0f;
		p_out[2] = (p_colour & 0xff) / 255.0f;
		p_out[3] = ((p_colour >> 24) & 0xff) / 255.0f;
	}

	// The stages' settings and textures of a draw.
	void Stages(sDraw& p_draw)
	{
		sFragmentUniforms& uniforms = p_draw.m_uniforms;
		Colour(m_states[D3DRS_TEXTUREFACTOR], uniforms.m_factor);
		int* colour[2] = {uniforms.m_colour0, uniforms.m_colour1};
		int* alpha[2] = {uniforms.m_alpha0, uniforms.m_alpha1};
		for (int i = 0; i < 2; i++) {
			const ULong* stage = m_stageStates[i];
			Texture* texture = m_textures[i];
			int bound = texture && texture->m_gpu;
			int cube = bound && texture->m_faces == 6;
			colour[i][0] = stage[D3DTSS_COLOROP];
			colour[i][1] = stage[D3DTSS_COLORARG1];
			colour[i][2] = stage[D3DTSS_COLORARG2];
			alpha[i][0] = stage[D3DTSS_ALPHAOP];
			alpha[i][1] = stage[D3DTSS_ALPHAARG1];
			alpha[i][2] = stage[D3DTSS_ALPHAARG2];
			// A stage that reads a texture and has none is off.
			if (!texture && colour[i][0] != D3DTOP_DISABLE &&
				(((colour[i][1] & 15) == D3DTA_TEXTURE && colour[i][0] != D3DTOP_SELECTARG2) ||
				 ((colour[i][2] & 15) == D3DTA_TEXTURE && colour[i][0] != D3DTOP_SELECTARG1))) {
				colour[i][0] = D3DTOP_DISABLE;
			}
			if (m_unlit && i == 1) {
				colour[i][0] = D3DTOP_DISABLE;
			}
			SDL_GPUSampler* sampler = Sampler(stage);
			p_draw.m_textures[i].texture = bound && !cube ? texture->m_gpu : m_white;
			p_draw.m_textures[i].sampler = sampler;
			p_draw.m_textures[2 + i].texture = cube ? texture->m_gpu : m_whiteCube;
			p_draw.m_textures[2 + i].sampler = sampler;
			uniforms.m_misc[3] |= cube << i;
		}
		if (m_states[D3DRS_ALPHATESTENABLE]) {
			uniforms.m_misc[0] = m_states[D3DRS_ALPHAFUNC];
			uniforms.m_misc[1] = m_states[D3DRS_ALPHAREF] & 0xff;
		}
		uniforms.m_misc[2] = !m_unlit && m_states[D3DRS_SPECULARENABLE] != 0;
	}

	void Push(const sDraw& p_draw)
	{
		Command(eDraw, (unsigned int) m_drawList.size());
		m_drawList.push_back(p_draw);
	}

	void Record(int p_primitive, unsigned int p_first, unsigned int p_count, int p_vertexOffset, int p_indexed)
	{
		if (m_lost) { // no device to make a pipeline or a sampler on
			return;
		}
		sDraw draw;
		memset(&draw, 0, sizeof(draw));
		int transformed = !(m_fvf & D3DFVF_XYZRHW);
		sPipelineState state = CurrentState(p_primitive);
		state.m_depthClip = transformed;
		draw.m_pipeline = Pipeline(state);
		draw.m_viewport = ClampedViewport();
		VertexUniforms(draw, transformed);
		if (draw.m_vertexUniforms.m_mode[1]) {
			draw.m_lights = LightBlock();
		}
		draw.m_first = p_first;
		draw.m_count = p_count;
		draw.m_vertexOffset = p_vertexOffset;
		draw.m_indexed = p_indexed;
		draw.m_stencilRef = m_states[D3DRS_STENCILREF] & 0xff;
		Stages(draw);
		Push(draw);
		m_draws++;
	}

	// The vertex shader's numbers for a draw with p_draw's viewport.
	void VertexUniforms(sDraw& p_draw, int p_transformed)
	{
		sVertexUniforms& uniforms = p_draw.m_vertexUniforms;
		uniforms.m_viewport[0] = (float) p_draw.m_viewport.X;
		uniforms.m_viewport[1] = (float) p_draw.m_viewport.Y;
		uniforms.m_viewport[2] = 2.0f / p_draw.m_viewport.Width;
		uniforms.m_viewport[3] = 2.0f / p_draw.m_viewport.Height;
		uniforms.m_mode[0] = p_transformed;
		p_draw.m_lights = -1;
		for (int i = 0; i < 2; i++) {
			ULong index = m_stageStates[i][D3DTSS_TEXCOORDINDEX];
			unsigned int generated = (index >> 16) & 3; // D3DTSS_TCI_*
			uniforms.m_coordinates[i * 2] = generated ? 1 + generated : (index & 0xffff) != 0;
		}
		if (!p_transformed) {
			p_draw.m_viewport.MinZ = 0.0f; // z is written as given
			p_draw.m_viewport.MaxZ = 1.0f;
			return;
		}
		Matrix worldView, clip;
		Multiply(worldView, m_world, m_view);
		Multiply(clip, worldView, m_projection);
		Columns(uniforms.m_clip, clip, 4);
		Columns(uniforms.m_camera, worldView, 3);
		for (int i = 0; i < 2; i++) {
			uniforms.m_coordinates[i * 2 + 1] = m_stageStates[i][D3DTSS_TEXTURETRANSFORMFLAGS] & 7;
			Columns(uniforms.m_texture[i], m_textureMatrices[i], 3);
		}
		uniforms.m_mode[1] = !m_unlit && m_states[D3DRS_LIGHTING];
		uniforms.m_mode[2] = m_states[D3DRS_LOCALVIEWER] != 0;

		// Where each material colour comes from: the material, unless a vertex colour is asked for and there.
		static const int c_states[4] = {D3DRS_DIFFUSEMATERIALSOURCE, D3DRS_SPECULARMATERIALSOURCE,
			D3DRS_AMBIENTMATERIALSOURCE, D3DRS_EMISSIVEMATERIALSOURCE};
		for (int i = 0; i < 4; i++) {
			ULong source = m_states[D3DRS_COLORVERTEX] ? m_states[c_states[i]] : 0;
			int there = (source == 1 && (m_fvf & D3DFVF_DIFFUSE)) || (source == 2 && (m_fvf & D3DFVF_SPECULAR));
			uniforms.m_sources[i] = there ? (int) source : 0;
		}
		memcpy(uniforms.m_material[0], &m_material.Diffuse, 16);
		memcpy(uniforms.m_material[1], &m_material.Specular, 16);
		memcpy(uniforms.m_material[2], &m_material.Ambient, 16);
		memcpy(uniforms.m_material[3], &m_material.Emissive, 16);
		Colour(m_states[D3DRS_AMBIENT], uniforms.m_ambient);
		uniforms.m_ambient[3] = m_material.Power;
	}

	template <int N>
	static void Columns(float (&p_out)[N][4], const Matrix& p_matrix, int p_count)
	{
		for (int column = 0; column < p_count; column++) {
			for (int row = 0; row < 4; row++) {
				p_out[column][row] = p_matrix.m[row][column];
			}
		}
	}

	// A position (p_w 1) or direction (p_w 0) in camera space.
	void ToCamera(const Vector3& p_from, float p_w, float* p_out) const
	{
		for (int i = 0; i < 3; i++) {
			p_out[i] = p_from.x * m_view.m[0][i] + p_from.y * m_view.m[1][i] + p_from.z * m_view.m[2][i] +
					   p_w * m_view.m[3][i];
		}
	}

	// The enabled lights as the shader takes them. -> the block's number
	int LightBlock()
	{
		if (!m_lightsChanged) {
			return (int) m_lightBlocks.size() - 1;
		}
		sLightUniforms block;
		memset(&block, 0, sizeof(block));
		for (unsigned int i = 0; i < c_lights && block.m_count[0] < 8; i++) {
			if (!m_lightOn[i]) {
				continue;
			}
			const Light& light = m_lights[i];
			sLightUniform& out = block.m_lights[block.m_count[0]++];
			memcpy(out.m_diffuse, &light.Diffuse, 16);
			memcpy(out.m_specular, &light.Specular, 16);
			memcpy(out.m_ambient, &light.Ambient, 16);
			ToCamera(light.Position, 1.0f, out.m_position);
			out.m_position[3] = (float) (int) light.Type;
			ToCamera(light.Direction, 0.0f, out.m_direction);
			float length = SDL_sqrtf(out.m_direction[0] * out.m_direction[0] +
									 out.m_direction[1] * out.m_direction[1] + out.m_direction[2] * out.m_direction[2]);
			for (int k = 0; k < 3 && length > 0.0f; k++) {
				out.m_direction[k] /= length;
			}
			out.m_direction[3] = light.Range;
			out.m_attenuation[0] = light.Attenuation0;
			out.m_attenuation[1] = light.Attenuation1;
			out.m_attenuation[2] = light.Attenuation2;
			out.m_attenuation[3] = light.Falloff;
			out.m_cone[0] = SDL_cosf(light.Theta * 0.5f);
			out.m_cone[1] = SDL_cosf(light.Phi * 0.5f);
		}
		m_lightBlocks.push_back(block);
		m_lightsChanged = 0;
		return (int) m_lightBlocks.size() - 1;
	}

	static void Multiply(Matrix& p_out, const Matrix& p_a, const Matrix& p_b)
	{
		for (int row = 0; row < 4; row++) {
			for (int column = 0; column < 4; column++) {
				p_out.m[row][column] = p_a.m[row][0] * p_b.m[0][column] + p_a.m[row][1] * p_b.m[1][column] +
									   p_a.m[row][2] * p_b.m[2][column] + p_a.m[row][3] * p_b.m[3][column];
			}
		}
	}

	// A clear of part of the target: a quad that writes what the flags name.
	void ClearRect(const Viewport& p_viewport, ULong p_flags, ULong p_colour, float p_z,
				   ULong p_stencil)
	{
		if (m_lost) {
			return;
		}
		sPipelineState state;
		memset(&state, 0, sizeof(state));
		state.m_primitive = D3DPT_TRIANGLESTRIP;
		state.m_cull = D3DCULL_NONE;
		state.m_colourWrite = (p_flags & D3DCLEAR_TARGET) != 0;
		if (p_flags & D3DCLEAR_ZBUFFER) {
			state.m_zTest = state.m_zWrite = 1;
			state.m_zFunc = D3DCMP_ALWAYS;
		}
		if (p_flags & D3DCLEAR_STENCIL) {
			state.m_stencil = 1;
			state.m_stencilFunc = D3DCMP_ALWAYS;
			state.m_fail = state.m_zfail = state.m_pass = D3DSTENCILOP_REPLACE;
			state.m_readMask = state.m_writeMask = 0xff;
		}
		sDraw draw;
		memset(&draw, 0, sizeof(draw));
		draw.m_pipeline = Pipeline(state);
		draw.m_viewport = p_viewport;
		draw.m_first = (unsigned int) m_vertices.size();
		draw.m_count = 4;
		draw.m_stencilRef = p_stencil & 0xff;
		VertexUniforms(draw, 0);
		for (int i = 0; i < 4; i++) {
			sVertex vertex;
			memset(&vertex, 0, sizeof(vertex));
			vertex.m_x = p_viewport.X - 0.5f + (i & 1 ? (float) p_viewport.Width : 0.0f);
			vertex.m_y = p_viewport.Y - 0.5f + (i & 2 ? (float) p_viewport.Height : 0.0f);
			vertex.m_z = p_z;
			vertex.m_rhw = 1.0f;
			vertex.m_diffuse = p_colour;
			m_vertices.push_back(vertex);
		}
		draw.m_uniforms.m_colour0[0] = D3DTOP_DISABLE;
		for (int i = 0; i < 4; i++) {
			draw.m_textures[i].texture = i < 2 ? m_white : m_whiteCube;
			draw.m_textures[i].sampler = Sampler(m_stageStates[0]);
		}
		Push(draw);
		m_draws++;
	}

	// The GPU buffer of an arena, grown as needed. -> 0 on failure
	int Grow(SDL_GPUBuffer** p_buffer, SDL_GPUTransferBuffer** p_transfer, unsigned int* p_capacity, unsigned int p_size,
			 SDL_GPUBufferUsageFlags p_usage)
	{
		if (*p_capacity >= p_size) {
			return 1;
		}
		unsigned int capacity = 64 << 10;
		while (capacity < p_size) {
			capacity *= 2;
		}
		SDL_ReleaseGPUBuffer(m_gpu, *p_buffer);
		SDL_GPUBufferCreateInfo info;
		SDL_zero(info);
		info.usage = p_usage;
		info.size = capacity;
		*p_buffer = SDL_CreateGPUBuffer(m_gpu, &info);
		SDL_ReleaseGPUTransferBuffer(m_gpu, *p_transfer);
		SDL_GPUTransferBufferCreateInfo upload;
		SDL_zero(upload);
		upload.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		upload.size = capacity;
		*p_transfer = SDL_CreateGPUTransferBuffer(m_gpu, &upload);
		*p_capacity = *p_buffer && *p_transfer ? capacity : 0;
		return *p_capacity != 0;
	}

	SDL_GPUTransferBuffer* Transfer(const void* p_data, size_t p_size)
	{
		SDL_GPUTransferBufferCreateInfo info;
		SDL_zero(info);
		info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		info.size = (Uint32) p_size;
		SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(m_gpu, &info);
		void* map = transfer ? SDL_MapGPUTransferBuffer(m_gpu, transfer, false) : 0;
		if (!map) {
			Log("upload of %u bytes: %s", (unsigned int) p_size, SDL_GetError());
			SDL_ReleaseGPUTransferBuffer(m_gpu, transfer);
			return 0;
		}
		memcpy(map, p_data, p_size);
		SDL_UnmapGPUTransferBuffer(m_gpu, transfer);
		return transfer;
	}

	// Through the buffer's own transfer buffer, cycled: the last frame may still be copying out of it.
	// -> false on failure
	bool CopyBuffer(SDL_GPUCopyPass* p_copy, const void* p_data, unsigned int p_size, SDL_GPUTransferBuffer* p_transfer,
					SDL_GPUBuffer* p_buffer)
	{
		void* map = SDL_MapGPUTransferBuffer(m_gpu, p_transfer, true);
		if (!map) {
			Log("upload of %u bytes: %s", p_size, SDL_GetError());
			return false;
		}
		memcpy(map, p_data, p_size);
		SDL_UnmapGPUTransferBuffer(m_gpu, p_transfer);
		SDL_GPUTransferBufferLocation from = {p_transfer, 0};
		SDL_GPUBufferRegion to = {p_buffer, 0, p_size};
		SDL_UploadToGPUBuffer(p_copy, &from, &to, true);
		return true;
	}

	SDL_GPURenderPass* BeginPass(SDL_GPUCommandBuffer* p_commands, const sClear* p_clear)
	{
		SDL_GPUColorTargetInfo colour;
		SDL_zero(colour);
		colour.texture = m_colour;
		colour.load_op = SDL_GPU_LOADOP_LOAD;
		colour.store_op = SDL_GPU_STOREOP_STORE;
		if (m_multi) { // antialiasing: drawn there, and shown from m_colour
			colour.texture = m_multi;
			colour.resolve_texture = m_colour;
			colour.store_op = SDL_GPU_STOREOP_RESOLVE_AND_STORE;
		}
		SDL_GPUDepthStencilTargetInfo depth;
		SDL_zero(depth);
		depth.texture = m_depth;
		depth.load_op = depth.stencil_load_op = SDL_GPU_LOADOP_LOAD;
		depth.store_op = depth.stencil_store_op = SDL_GPU_STOREOP_STORE;
		if (p_clear->m_flags & D3DCLEAR_TARGET) {
			float rgba[4];
			Colour(p_clear->m_colour, rgba);
			colour.load_op = SDL_GPU_LOADOP_CLEAR;
			colour.clear_color.r = rgba[0];
			colour.clear_color.g = rgba[1];
			colour.clear_color.b = rgba[2];
			colour.clear_color.a = rgba[3];
		}
		if (p_clear->m_flags & D3DCLEAR_ZBUFFER) {
			depth.load_op = SDL_GPU_LOADOP_CLEAR;
			depth.clear_depth = p_clear->m_z;
		}
		if (p_clear->m_flags & D3DCLEAR_STENCIL) {
			depth.stencil_load_op = SDL_GPU_LOADOP_CLEAR;
			depth.clear_stencil = (Uint8) p_clear->m_stencil;
		}
		return SDL_BeginGPURenderPass(p_commands, &colour, 1, &depth);
	}

	static void Merge(sClear* p_pending, const sClear& p_clear)
	{
		if (p_clear.m_flags & D3DCLEAR_TARGET) {
			p_pending->m_colour = p_clear.m_colour;
		}
		if (p_clear.m_flags & D3DCLEAR_ZBUFFER) {
			p_pending->m_z = p_clear.m_z;
		}
		if (p_clear.m_flags & D3DCLEAR_STENCIL) {
			p_pending->m_stencil = p_clear.m_stencil;
		}
		p_pending->m_flags |= p_clear.m_flags;
	}

	// Half a pixel right and down (Direct3D 8's pixel centres are at whole numbers), cut at the viewport's own edges.
	static void SetViewportOf(SDL_GPURenderPass* p_pass, const Viewport& p_viewport)
	{
		SDL_GPUViewport viewport = {p_viewport.X + 0.5f, p_viewport.Y + 0.5f, (float) p_viewport.Width,
			(float) p_viewport.Height, p_viewport.MinZ, p_viewport.MaxZ};
		SDL_SetGPUViewport(p_pass, &viewport);
		SDL_Rect scissor = {(int) p_viewport.X, (int) p_viewport.Y, (int) p_viewport.Width, (int) p_viewport.Height};
		SDL_SetGPUScissor(p_pass, &scissor);
	}

	// Turns the recorded list into a command buffer, not yet submitted. -> 0 on failure
	SDL_GPUCommandBuffer* Replay()
	{
		SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(m_gpu);
		if (!commands) {
			Log("command buffer: %s", SDL_GetError());
			Finish();
			return 0;
		}

		unsigned int vertexSize = (unsigned int) (m_vertices.size() * sizeof(sVertex));
		unsigned int indexSize = (unsigned int) (m_indexArena.size() * 2);
		if (indexSize & 2) {
			m_indexArena.push_back(0);
			indexSize += 2;
		}
		bool drawable = m_drawFrame; // else (or out of memory) the frame's draws are left out
		if (vertexSize || indexSize) {
			SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
			if (vertexSize) {
				drawable = Grow(&m_vertexBuffer, &m_vertexTransfer, &m_vertexCapacity, vertexSize, SDL_GPU_BUFFERUSAGE_VERTEX) &&
						   CopyBuffer(copy, &m_vertices[0], vertexSize, m_vertexTransfer, m_vertexBuffer);
			}
			if (indexSize && drawable) {
				drawable = Grow(&m_indexBuffer, &m_indexTransfer, &m_indexCapacity, indexSize, SDL_GPU_BUFFERUSAGE_INDEX) &&
						   CopyBuffer(copy, &m_indexArena[0], indexSize, m_indexTransfer, m_indexBuffer);
			}
			SDL_EndGPUCopyPass(copy);
		}
		SDL_GPUTransferBuffer* textures =
			m_uploadArena.empty() ? 0 : Transfer(&m_uploadArena[0], m_uploadArena.size());

		SDL_GPURenderPass* pass = 0;
		SDL_GPUCopyPass* copy = 0;
		sClear pending;
		memset(&pending, 0, sizeof(pending));
		sLightUniforms none;
		memset(&none, 0, sizeof(none));
		SDL_PushGPUVertexUniformData(commands, 1, &none, sizeof(none));
		SDL_PushGPUFragmentUniformData(commands, 1, &none, sizeof(none));
		int lights = -1; // the block that was pushed
		const sDraw* last = 0; // of this pass: what it set is not set again
		for (unsigned int i = 0; i < m_commands.size(); i++) {
			const sCommand& command = m_commands[i];
			if (command.m_type == eClear) {
				if (pass) {
					SDL_EndGPURenderPass(pass);
					pass = 0;
				}
				Merge(&pending, m_clears[command.m_index]);
			}
			else if (command.m_type == eEffects) {
				if (!drawable) {
					continue;
				}
				if (copy) {
					SDL_EndGPUCopyPass(copy);
					copy = 0;
				}
				if (!pass && pending.m_flags) {
					pass = BeginPass(commands, &pending);
					memset(&pending, 0, sizeof(pending));
				}
				if (pass) {
					SDL_EndGPURenderPass(pass);
					pass = 0;
				}
				PostProcess(commands, m_effects[command.m_index]);
			}
			else if (command.m_type == eUpload) {
				if (pass) {
					SDL_EndGPURenderPass(pass);
					pass = 0;
				}
				if (!textures) {
					continue;
				}
				if (!copy) {
					copy = SDL_BeginGPUCopyPass(commands);
				}
				const sUpload& upload = m_uploads[command.m_index];
				SDL_GPUTextureTransferInfo from;
				SDL_zero(from);
				from.transfer_buffer = textures;
				from.offset = upload.m_offset;
				SDL_GPUTextureRegion to;
				SDL_zero(to);
				to.texture = upload.m_texture;
				to.layer = upload.m_layer;
				to.mip_level = upload.m_level;
				to.w = upload.m_width;
				to.h = upload.m_height;
				to.d = 1;
				SDL_UploadToGPUTexture(copy, &from, &to, false);
			}
			else if (drawable) {
				const sDraw& draw = m_drawList[command.m_index];
				if (copy) {
					SDL_EndGPUCopyPass(copy);
					copy = 0;
				}
				if (!pass) {
					pass = BeginPass(commands, &pending);
					last = 0;
					memset(&pending, 0, sizeof(pending));
					SDL_GPUBufferBinding vertices = {m_vertexBuffer, 0};
					SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
					if (m_indexBuffer) {
						SDL_GPUBufferBinding indices = {m_indexBuffer, 0};
						SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_16BIT);
					}
				}
				if (!draw.m_pipeline) {
					continue;
				}
				if (!last || last->m_pipeline != draw.m_pipeline) {
					SDL_BindGPUGraphicsPipeline(pass, draw.m_pipeline);
				}
				if (!last || memcmp(&last->m_viewport, &draw.m_viewport, sizeof(draw.m_viewport))) {
					SetViewportOf(pass, draw.m_viewport);
				}
				if (!last || last->m_stencilRef != draw.m_stencilRef) {
					SDL_SetGPUStencilReference(pass, (Uint8) draw.m_stencilRef);
				}
				if (!last || memcmp(&last->m_vertexUniforms, &draw.m_vertexUniforms, sizeof(draw.m_vertexUniforms))) {
					SDL_PushGPUVertexUniformData(commands, 0, &draw.m_vertexUniforms, sizeof(draw.m_vertexUniforms));
				}
				if (!last || memcmp(&last->m_uniforms, &draw.m_uniforms, sizeof(draw.m_uniforms))) {
					SDL_PushGPUFragmentUniformData(commands, 0, &draw.m_uniforms, sizeof(draw.m_uniforms));
				}
				if (draw.m_lights >= 0 && draw.m_lights != lights) {
					lights = draw.m_lights;
					if (m_enhanced) {
						SDL_PushGPUFragmentUniformData(commands, 1, &m_lightBlocks[lights], sizeof(sLightUniforms));
					}
					else {
						SDL_PushGPUVertexUniformData(commands, 1, &m_lightBlocks[lights], sizeof(sLightUniforms));
					}
				}
				// SDL's WebGPU backend forgets the textures when a pipeline is bound.
				if (!last || last->m_pipeline != draw.m_pipeline ||
					memcmp(last->m_textures, draw.m_textures, sizeof(draw.m_textures))) {
					SDL_BindGPUFragmentSamplers(pass, 0, draw.m_textures, 4);
				}
				last = &draw;
				if (draw.m_indexed) {
					SDL_DrawGPUIndexedPrimitives(pass, draw.m_count, 1, draw.m_first, draw.m_vertexOffset, 0);
				}
				else {
					SDL_DrawGPUPrimitives(pass, draw.m_count, 1, draw.m_first, 0);
				}
			}
		}
		if (copy) {
			SDL_EndGPUCopyPass(copy);
		}
		if (pending.m_flags) {
			if (pass) {
				SDL_EndGPURenderPass(pass);
			}
			pass = BeginPass(commands, &pending);
		}
		if (pass) {
			SDL_EndGPURenderPass(pass);
		}
		if (textures) {
			SDL_ReleaseGPUTransferBuffer(m_gpu, textures);
		}
		return commands;
	}

	// The list is in a submitted command buffer: forget it.
	void Finish()
	{
		m_commands.clear();
		m_drawList.clear();
		m_uploads.clear();
		m_clears.clear();
		m_vertices.clear();
		m_indexArena.clear();
		m_uploadArena.clear();
		for (unsigned int i = 0; i < m_released.size(); i++) {
			SDL_ReleaseGPUTexture(m_gpu, m_released[i]);
		}
		m_released.clear();
		m_lightBlocks.clear();
		m_effects.clear();
		m_lightsChanged = 1;
		m_draws = 0;
	}

	void Flush()
	{
		if (m_lost) {
			Finish();
			return;
		}
		SDL_GPUCommandBuffer* commands = Replay();
		if (commands) {
			Submit(commands);
			Finish();
		}
		else {
			m_lost = 1;
		}
	}

	// The offscreen target's pixels, B8G8R8A8, top row first: what was presented last. What is recorded since is not
	// replayed first (the game records the next frame's clear before it looks at the screen shot key).
	int ReadBack(Bytes& p_out)
	{
		SDL_GPUTransferBufferCreateInfo info;
		SDL_zero(info);
		info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		info.size = m_width * m_height * 4;
		SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(m_gpu, &info);
		SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(m_gpu);
		if (!transfer || !commands) {
			SDL_ReleaseGPUTransferBuffer(m_gpu, transfer);
			if (commands) {
				SDL_CancelGPUCommandBuffer(commands);
			}
			return 0;
		}
		SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
		SDL_GPUTextureRegion from;
		SDL_zero(from);
		from.texture = m_colour;
		from.w = m_width;
		from.h = m_height;
		from.d = 1;
		SDL_GPUTextureTransferInfo to;
		SDL_zero(to);
		to.transfer_buffer = transfer;
		SDL_DownloadFromGPUTexture(copy, &from, &to);
		SDL_EndGPUCopyPass(copy);
		SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
		int done = 0;
		if (fence && SDL_WaitForGPUFences(m_gpu, true, &fence, 1)) {
			const void* map = SDL_MapGPUTransferBuffer(m_gpu, transfer, false);
			if (map) {
				p_out.assign((const unsigned char*) map, (const unsigned char*) map + info.size);
				SDL_UnmapGPUTransferBuffer(m_gpu, transfer);
				done = 1;
			}
		}
		if (fence) {
			SDL_ReleaseGPUFence(m_gpu, fence);
		}
		SDL_ReleaseGPUTransferBuffer(m_gpu, transfer);
		return done;
	}

	void ReadDumpList()
	{
		const char* list = getenv("LR2_FRAMEDUMP");
		while (list && *list) {
			unsigned int movie = 0;
			if (*list == 'm') {
				movie = c_movieFrame;
				list++;
			}
			m_dumps.push_back(movie | (unsigned int) strtoul(list, 0, 10));
			list = strchr(list, ',');
			list = list ? list + 1 : 0;
		}
	}

	// A 24-bit BMP, named as the harness names those of the Direct3D backend.
	void Dump(unsigned int p_frame)
	{
		const char* dir = getenv("LR2_FRAMEDUMP_DIR");
		Bytes picture;
		if (!dir || !ReadBack(picture)) {
			return;
		}
		char path[512];
		SDL_snprintf(path, sizeof(path), "%s/%s-%06u.bmp", dir, p_frame & c_movieFrame ? "movie" : "frame",
			p_frame & ~c_movieFrame);
		unsigned int stride = (m_width * 3 + 3) & ~3u;
		unsigned char header[54] = {'B', 'M'};
		unsigned int fields[][2] = {{2, 54 + stride * m_height}, {10, 54}, {14, 40}, {18, m_width}, {22, m_height},
			{26, 1 | 24 << 16}};
		for (unsigned int i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
			memcpy(header + fields[i][0], &fields[i][1], 4);
		}
		FILE* file = fopen(path, "wb");
		if (!file) {
			return;
		}
		fwrite(header, 1, sizeof(header), file);
		Bytes row(stride, 0);
		for (int y = (int) m_height - 1; y >= 0; y--) {
			for (unsigned int x = 0; x < m_width; x++) {
				memcpy(&row[x * 3], &picture[(y * m_width + x) * 4], 3);
			}
			fwrite(&row[0], 1, stride, file);
		}
		fclose(file);
	}

	SDL_GPUDevice* m_gpu;
	SDL_Window* m_window;
	int m_claimed;
	unsigned int m_width, m_height; // the back buffer's
	int m_windowed;
	SDL_GPUTexture* m_colour;
	SDL_GPUTexture* m_depth;
	// PLUS: the enhanced picture (Device.h)
	SDL_GPUTexture* m_multi = 0; // the multisampled colour target, or 0
	SDL_GPUTexture* m_scene = 0; // the picture that the effects read
	SDL_GPUTexture* m_bloom = 0; // its bright parts, half size, blurred by its levels
	SDL_GPUGraphicsPipeline* m_brightPipeline = 0;
	SDL_GPUGraphicsPipeline* m_compositePipeline = 0;
	SDL_GPUSampler* m_postSampler = 0;
	SDL_GPUSampleCount m_samples = SDL_GPU_SAMPLECOUNT_1;
	int m_enhanced = 0;
	List<Viewport> m_effects;
	SDL_GPUTextureFormat m_depthFormat;
	SDL_GPUShader* m_vertexShader;
	SDL_GPUShader* m_fragmentShader;
	SDL_GPUTexture* m_white;
	SDL_GPUTexture* m_whiteCube;
	SDL_GPUBuffer* m_vertexBuffer;
	SDL_GPUBuffer* m_indexBuffer;
	SDL_GPUTransferBuffer* m_vertexTransfer;
	SDL_GPUTransferBuffer* m_indexTransfer;
	unsigned int m_vertexCapacity, m_indexCapacity;
	unsigned int m_presents, m_draws;
	unsigned int m_pipelinesMade;
	int m_unlit;
	Matrix m_world, m_view, m_projection;
	Matrix m_textureMatrices[2];
	Material m_material;
	Light m_lights[c_lights];
	unsigned char m_lightSet[c_lights], m_lightOn[c_lights];
	int m_lightsChanged;
	List<sLightUniforms> m_lightBlocks;
	Surface m_backBuffer, m_depthSurface;
	List<DisplayMode> m_modes;
	PipelineMap m_pipelines;
	SamplerMap m_samplers;

	// The state.
	ULong m_states[256];
	ULong m_stageStates[8][32];
	Texture* m_textures[8];
	Viewport m_viewport;
	ULong m_fvf;
	VertexBuffer* m_stream;
	unsigned int m_stride;
	IndexBuffer* m_indices;
	unsigned int m_baseVertex;

	// The frame as recorded.
	List<sCommand> m_commands;
	List<sDraw> m_drawList;
	List<sUpload> m_uploads;
	List<sClear> m_clears;
	List<sVertex> m_vertices;
	List<unsigned short> m_indexArena;
	Bytes m_uploadArena;
	List<SDL_GPUTexture*> m_released;
	List<unsigned int> m_dumps;

	// A lost device.
	PresentParams m_params;
	List<Texture*> m_drawn; // all that have a GPU texture
	int m_lost;
	Uint64 m_retry; // not before this time
	unsigned int m_failures;
	int m_told;
	unsigned int m_loseAt;
	int m_loseFailures;
	bool m_drawFrame; // PresentWindow
	int m_vsync; // PLUS: what the swapchain was told
};
} // namespace

gfx::Device* gfx::GetSDLDevice()
{
	// Made at the first call and never destroyed: the game's static destructors may still release resources.
	static cSDLDevice* s_device;
	if (!s_device) {
		s_device = new cSDLDevice;
	}
	return s_device;
}
