#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"

#include "Game Code/Load World.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Memory Operations.h"
#include "Engine/Windows/Platform Support.h"
#include "Engine/Direct3D/D3D Render States.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Engine/Render/Texture UV.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "gfx/Device.h"
#include "platform/Platform.h"

#include <new>
#include <string.h>
#include <windows.h>

// Hand-written fill macros. The original has the same sequences with immediate sizes and the
// destination in a spilled local (which also forces an ebp frame); a macro is the only shape that
// gives both. p_label makes the asm labels unique when a function uses a macro twice.
#ifdef __i386__
#define ZERO_MEMORY(p_dst, p_size, p_label)                                                       \
	{                                                                                              \
		void* zeroDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, zeroDst          \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                \
		__asm p_label##_done:                                                                      \
	}
#else // PORT: x86_64
#define ZERO_MEMORY(p_dst, p_size, p_label) { memset((p_dst), 0, (p_size)); }
#endif

#ifdef __i386__
#define FILL_MEMORY(p_dst, p_value, p_size, p_label)                                              \
	{                                                                                              \
		void* fillDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov ecx, p_value __asm and ecx, 0xff __asm mov eax, ecx       \
		__asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8     \
		__asm or eax, ecx __asm mov ecx, edx __asm mov edi, fillDst __asm shr ecx, 2              \
		__asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes: __asm mov ecx, edx      \
		__asm and ecx, 3 __asm je p_label##_done __asm rep stosb __asm p_label##_done:             \
	}
#else // PORT: x86_64
#define FILL_MEMORY(p_dst, p_value, p_size, p_label) { memset((p_dst), (p_value), (p_size)); }
#endif

// LIBRARY: LEGORACERS2 0x51a08f
// __purecall

// The display (renderer) object. Its dynamic initialiser is 0x4ab450 (mov ecx, 0x58b140; jmp 0x4ab9e0).
// GLOBAL: LEGORACERS2 0x58b140
cDisplay g_display;

// GLOBAL: LEGORACERS2 0x549dfc
cRenderer* gpRenderer = &g_display;

#if __SIZEOF_POINTER__ != 8 // PORT: the sizes are the 32-bit ones
// Layout checks.
typedef char cRendererSizeCheck[sizeof(cRenderer) == 0x4fc ? 1 : -1];
const int c_moreBuffers = (cDisplay::c_buffers - 5000) * (sizeof(cD3DVertexBuffer) + sizeof(cD3DPrimitiveBuffer))
	+ (cDisplay::c_pools - 0x80) * sizeof(sD3DVertexBuffer); // PLUS
const int c_moreTextures = (cRenderer::c_textures - 800) * (sizeof(cTexture) + sizeof(int)); // PLUS
typedef char cDisplaySizeCheck[sizeof(cDisplay) == 0xc7f2c + c_moreTextures + c_moreBuffers ? 1 : -1];
typedef char cDisplayMaterialListCheck[offsetof(cDisplay, m_MaterialList) == 0x25148 + c_moreTextures ? 1 : -1];
typedef char cDisplayBindingCheck[offsetof(cDisplay, m_PrimitiveBlends) == 0xc7f04 + c_moreTextures + c_moreBuffers ? 1 : -1];
#endif
// dst = a * b for 4x4 matrices, in the operation order of 0x4abf00.
static inline void MultiplyMatrices(float* p_dst, const float* p_a, const float* p_b)
{
	for (int r = 0; r < 4; r++) {
		for (int c = 0; c < 4; c++) {
			p_dst[r * 4 + c] = p_b[c] * p_a[r * 4];
			p_dst[r * 4 + c] += (p_b[c + 4] * p_a[r * 4 + 1]); // paren layers: x87 term order (SUMWALK)
			p_dst[r * 4 + c] += p_b[c + 8] * p_a[r * 4 + 2];
			p_dst[r * 4 + c] += (p_b[c + 12] * p_a[r * 4 + 3]);
		}
	}
}

// The one-over-255 factor of 0x4ae5c0, shared with D3D Lighting.cpp.

// The thunk and the 2 pi initialiser at 0x4ab430 are compiler-generated (maths.h). 0x4ab440 /
// 0x4ab450 / 0x4ab460 are the static initialiser and atexit registration of the display instance at
// 0x58b140 (g_display above: constructed by cDisplay::cDisplay; its teardown 0x4ab470 is registered
// with atexit); they and the teardown are compiler-generated and not annotated.

// FUNCTION: LEGORACERS2 0x4ab560
void cPrimitiveBuffer::Delete()
{
	if (m_ManagedIndices == 1 && m_pVertexIndices) {
		cMemorySystem* manager = cMemorySystem::GetMemorySys();
		manager->FreeMemory(m_pVertexIndices);
		m_pVertexIndices = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4ab590
void* cD3DVertexBuffer::GetHardwareBuffer()
{
	return m_pEntry->m_pBuffer;
}

// FUNCTION: LEGORACERS2 0x4ab5a0
int cD3DVertexBuffer::GetFlags()
{
	return m_Format;
}

// 0x4ab850 returns the dword at +0x18 (shared by cD3DVertexBuffer::GetVertexSize and
// cD3DPrimitiveBuffer::GetHardwareBuffer).
// FUNCTION: LEGORACERS2 0x4ab850 FOLDED
int cD3DVertexBuffer::GetVertexSize()
{
	return m_Stride;
}

// FUNCTION: LEGORACERS2 0x4ab5b0
int cD3DVertexBuffer::GetNumVertices()
{
	return m_numVertices;
}

// FUNCTION: LEGORACERS2 0x4ab5c0
int cD3DVertexBuffer::GetNumTextureCoords()
{
	return m_TexCount;
}

// FUNCTION: LEGORACERS2 0x4ab5d0
char* cD3DVertexBuffer::GetVertexOffset(int p_index)
{
	return m_pData + m_Stride * p_index;
}

// FUNCTION: LEGORACERS2 0x4ab5e0
int cD3DVertexBuffer::GetVectorOffset()
{
	return m_PositionOffset;
}

// FUNCTION: LEGORACERS2 0x4ab5f0
int cD3DVertexBuffer::GetNormalOffset()
{
	return m_NormalOffset;
}

// FUNCTION: LEGORACERS2 0x4ab600
int cD3DVertexBuffer::GetTextureCoordsOffset()
{
	return m_TexCoordOffset;
}

// FUNCTION: LEGORACERS2 0x4ab610
void cD3DVertexBuffer::SetVertex(int p_index)
{
	m_pCursor = m_pData + m_Stride * p_index;
}

// FUNCTION: LEGORACERS2 0x4ab630
void cD3DVertexBuffer::SetNextVertex()
{
	m_pCursor += m_Stride;
}

// FUNCTION: LEGORACERS2 0x4ab640
Vector* cD3DVertexBuffer::GetVector()
{
	return (Vector*) (m_pCursor + m_PositionOffset);
}

// FUNCTION: LEGORACERS2 0x4ab650
Vector* cD3DVertexBuffer::GetVector(int p_index)
{
	return (Vector*) (m_pData + m_Stride * p_index + m_PositionOffset);
}

// FUNCTION: LEGORACERS2 0x4ab670
Vector* cD3DVertexBuffer::GetNormal()
{
	return (Vector*) (m_pCursor + m_NormalOffset);
}

// FUNCTION: LEGORACERS2 0x4ab680
Vector* cD3DVertexBuffer::GetNormal(int p_index)
{
	return (Vector*) (m_pData + m_Stride * p_index + m_NormalOffset);
}

// FUNCTION: LEGORACERS2 0x4ab6a0
cBGRA* cD3DVertexBuffer::GetColour()
{
	return (cBGRA*) (m_pCursor + m_DiffuseOffset);
}

// FUNCTION: LEGORACERS2 0x4ab6b0
cBGRA* cD3DVertexBuffer::GetColour(int p_index)
{
	return (cBGRA*) (m_pData + m_Stride * p_index + m_DiffuseOffset);
}

// One texture coordinate pair of a vertex (8 bytes per set).
// FUNCTION: LEGORACERS2 0x4ab6d0
cTextureUV* cD3DVertexBuffer::GetTextureCoord(int p_set)
{
	return (cTextureUV*) GetTextureCoords() + p_set;
}

// FUNCTION: LEGORACERS2 0x4ab6f0
cTextureUV* cD3DVertexBuffer::GetTextureCoord(int p_index, int p_set)
{
	return (cTextureUV*) GetTextureCoords(p_index) + p_set;
}

// FUNCTION: LEGORACERS2 0x4ab710
void cD3DVertexBuffer::SetVector(const Vector& p_pos)
{
	*(Vector*) (m_pCursor + m_PositionOffset) = p_pos;
}

// FUNCTION: LEGORACERS2 0x4ab730
void cD3DVertexBuffer::SetVector(int p_index, const Vector& p_pos)
{
	*(Vector*) (m_pData + m_Stride * p_index + m_PositionOffset) = p_pos;
}

// FUNCTION: LEGORACERS2 0x4ab760
void cD3DVertexBuffer::SetNormal(const Vector& p_normal)
{
	*(Vector*) (m_pCursor + m_NormalOffset) = p_normal;
}

// FUNCTION: LEGORACERS2 0x4ab780
void cD3DVertexBuffer::SetNormal(int p_index, const Vector& p_normal)
{
	*(Vector*) (m_pData + m_Stride * p_index + m_NormalOffset) = p_normal;
}

// FUNCTION: LEGORACERS2 0x4ab7b0
void cD3DVertexBuffer::SetColour(const cBGRA& p_colour)
{
	*(cBGRA*) (m_pCursor + m_DiffuseOffset) = p_colour;
}

// FUNCTION: LEGORACERS2 0x4ab7d0
void cD3DVertexBuffer::SetColour(int p_index, const cBGRA& p_colour)
{
	*(cBGRA*) (m_pData + m_Stride * p_index + m_DiffuseOffset) = p_colour;
}

// FUNCTION: LEGORACERS2 0x4ab7f0
void cD3DVertexBuffer::SetTextureCoord(int p_set, const cTextureUV& p_src)
{
	((cTextureUV*) GetTextureCoords())[p_set] = p_src;
}

// FUNCTION: LEGORACERS2 0x4ab820
void cD3DVertexBuffer::SetTextureCoord(int p_index, int p_set, const cTextureUV& p_src)
{
	((cTextureUV*) GetTextureCoords(p_index))[p_set] = p_src;
}

// Out of line in the original: the slot points at the extern body shared with cD3DVertexBuffer::GetVertexSize (D39).
// FUNCTION: LEGORACERS2 0x4ab850 FOLDED
void* cD3DPrimitiveBuffer::GetHardwareBuffer()
{
	return m_pBuffer;
}

// FUNCTION: LEGORACERS2 0x4ab860
void cD3DPrimitiveBuffer::Delete()
{
	if (m_pAlloc) {
		m_pAlloc->Release();
		m_pAlloc = 0;
	}
	ReleaseDeviceBuffer();
	m_Flags.m_Used = 0;
}

// Locks the range [p_start, p_start + p_count) of the Direct3D buffer for writing (a count of 0
// means up to the end), and redirects m_data to the locked memory.
// FUNCTION: LEGORACERS2 0x4ab890
int cD3DPrimitiveBuffer::Open(int p_first, int p_count, int p_mode)
{
	int count = p_count;

	if (count == 0) {
		count = m_maxIndices - p_first;
	}
	m_LockStart = p_first;
	m_LockCount = count;

	if ((m_FlagsRaw & 4) == 4) {
		m_pSaved = m_pVertexIndices;
		BYTE* locked; // PORT: was written into p_count, which holds no 64-bit pointer
		if (gfx::GetDevice()->LockIndexBuffer(m_pBuffer, p_first, count * 2, &locked, 0)) {
			return 0;
		}
		m_pVertexIndices = (unsigned short*) locked - m_LockStart;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4ab900
void cD3DPrimitiveBuffer::Close(int p_written, int p_unused)
{
	if (p_written == 1) {
		if (m_pCurrentIndices - m_pVertexIndices < m_LockCount + m_LockStart) {
			m_pCurrentIndices = m_pVertexIndices + (m_LockCount + m_LockStart);
		}
	}

	if ((m_FlagsRaw & 4) == 4) {
		gfx::GetDevice()->UnlockIndexBuffer(m_pBuffer);
		m_pVertexIndices = m_pSaved;
		return;
	}

	if (p_written == 1 && m_pBuffer) {
		BYTE* locked; // PORT: was written into p_written
		if (!gfx::GetDevice()->LockIndexBuffer(m_pBuffer, m_LockStart, m_LockCount * 2, &locked, 0)) {
			MemCopy((void*) locked, m_pVertexIndices + m_LockStart, m_LockCount * 2);
			gfx::GetDevice()->UnlockIndexBuffer(m_pBuffer);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ab9c0
void cD3DPrimitiveBuffer::SetModifiable(int p_modifiable)
{
	m_Flags.m_Modifiable = p_modifiable & 1;
}

// The display's constructor. The abstract base (its three render group caches) and the members are built by
// their own constructors (init list and member types, in declaration order); the body numbers the lights and the
// texture slots and sets the default render modes.
// The light numbering must go through sLightSlot::SetId: its call site is an inline candidate that the constructor's
// inlining depends on.

// FUNCTION: LEGORACERS2 0x4ab9e0
cDisplay::cDisplay()
	: m_pD3d(0), m_pDevice(0), m_VideoRAMScheme(tVRAMHighQuality), m_Mirrored(0), m_LoadingTexture(-1), m_TextureMem(0), m_VbUsage(0),
	  m_StencilBufferPresent(0), m_MaterialDirty(0), m_SkyBoxClearsZBuffer(0), m_FillMode(D3DFILL_SOLID), m_SpecularEnabled(1), m_MaterialColourOverride(0),
	  m_TransparencyOverride(0), m_numLights(0), m_MapTransformsSet(0), m_StreamSource(0), m_VertexShader(0), m_PrimVertexFormat(-1),
	  m_DrawEffects(0), m_CustomAlpha(1.0f), m_MovieTextureCount(0), m_StencilUsedByContours(0), m_ResourcesReleased(1), m_ResourcesLoaded(0),
	  m_CreateImmediately(0), m_TerrainMaterial(-1), m_pTerrainVertexBuffer(0), m_pTerrainProcessedBuffer(0), m_pTerrainIndexBuffer(0), m_pShadowBuffer(0),
	  m_pShadowIndexBuffer(0), m_numParticleVertices(0), m_pParticleVertexBuffer(0), m_pParticleIndexBuffer(0)
{
	int i;

	for (i = 0; i < 0x20; i++) {
		m_Lights[i].SetId(i);
	}
	for (i = 0; i < c_textures; i++) {
		m_TextureRedirection[i] = i;
	}
	for (i = 0; i < 0x10; i++) {
		m_AddressModes[i] = 3;
	}
	m_AddressModes[1] = 1;
	m_AddressModes[2] = 1;
	m_AddressModes[4] = 2;
	m_AddressModes[8] = 2;

	if (cApplication::GetApp()->IsEditor()) {
		m_CreateImmediately = 1;
		m_ResourcesReleased = 1;
		m_ResourcesLoaded = 1;
	}
}

// 0x4abdb0 is cRenderCache's inline constructor (Render Group Cache.h), emitted here.

// cRenderer's slot 0xac, inherited by cDisplay; also cDisplay's slot 0x164 (identical, folded by the linker).
// FUNCTION: LEGORACERS2 0x4abdd0 FOLDED
int cRenderer::SunIsVisibleAt(float, float, int*)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x4abde0
cD3DVertexBuffer::cD3DVertexBuffer()
{
	m_pEntry = 0;
	m_UploadCount = 0;
	m_FlagsRaw &= 0xffffffcc;
}

// FUNCTION: LEGORACERS2 0x4abe30
cD3DPrimitiveBuffer::cD3DPrimitiveBuffer()
{
	m_pBuffer = 0;
	m_pAlloc = 0;
	m_FlagsRaw &= 0xffffff98;
}

// FUNCTION: LEGORACERS2 0x4abe50
cTexture::cTexture() : cBaseTexture(0)
{
	D3d.m_Bit1 = 0;
	D3d.m_Bit2 = 0;
	D3d.m_Cube = 0;
	D3dTextures[0] = 0;
	D3dTextures[1] = 0;
}

// Inline constructors defined after their user cDisplay::cDisplay: expanded there, and the copy for the
// array constructor iterator is emitted here.
// FUNCTION: LEGORACERS2 0x4abe90
inline sCounterPair::sCounterPair()
	: m_Count(0), m_Extra(0)
{
}

// FUNCTION: LEGORACERS2 0x4abea0
inline sRenderStateNode::sRenderStateNode()
{
}

// FUNCTION: LEGORACERS2 0x4abeb0
sMaterial::sMaterial()
{
	for (int i = 0; i < 4; i++) {
		sRenderPass* pass = &m_Passes[i];

		pass->m_pHead = 0;
		pass->m_DrawsGeometry = 1;
		pass->m_maxIndex = 0;
		for (int j = 0; j < 8; j++) {
			pass->m_StageMapTypes[j] = -1;
		}
	}
	m_numPasses = 0;
}

// FUNCTION: LEGORACERS2 0x4abef0
void* cDisplay::GetGlobalLightDirection()
{
	return &m_LightDir;
}

// Recomputes the cached matrix products when they are stale: [5] = world * view,
// [6] = [5] * projection, [7] = [6] * [4].
// FUNCTION: LEGORACERS2 0x4abf00
void cDisplay::CalculateMatrices()
{
	if (m_Transforms.m_ProductsValid == 0) {
		MultiplyMatrices(m_Transforms.m_Matrices[5].m_M, m_Transforms.m_Matrices[1].m_M, m_Transforms.m_Matrices[2].m_M);
		MultiplyMatrices(m_Transforms.m_Matrices[6].m_M, m_Transforms.m_Matrices[5].m_M, m_Transforms.m_Matrices[3].m_M);
		MultiplyMatrices(m_Transforms.m_Matrices[7].m_M, m_Transforms.m_Matrices[6].m_M, m_Transforms.m_Matrices[4].m_M);
		m_Transforms.m_ProductsValid = 1;
	}
}

// STAND-IN: 4 zero bytes nothing refers to (0x653074; 0x653070 is D3D Renderer Setup.h's variable), declared before the next two (= 0 variables keep declaration
// order). UNSURE-NAME, UNSURE-TYPE.
int g_unusedDeviceFlag = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x653078
HRESULT g_createDeviceResult = 0;

// GLOBAL: LEGORACERS2 0x65307c
sDisplayOptions* gpDisplayChars = 0;

// Out of line: the original's slot 0x78 is 0x406cd0, the extern cDemoManager::StateMenu group (PS2 global),
// not the inline `return 1` (ret 4) group 0x49a640 of app's unit.
// FUNCTION: LEGORACERS2 0x406cd0 FOLDED
int cDisplay::IsEffectAvailable(int p_a)
{
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ac030
int cDisplay::IsStencilBufferPresent()
{
	return m_StencilBufferPresent;
}

// FUNCTION: LEGORACERS2 0x4ac040
cTexture* cDisplay::GetTexture(int p_index)
{
	return &m_Textures[p_index];
}

// FUNCTION: LEGORACERS2 0x4ac060
float cDisplay::GetCustomAlpha()
{
	return m_CustomAlpha;
}

// FUNCTION: LEGORACERS2 0x4ac070
void cDisplay::SetCustomAlpha(float p_value)
{
	m_CustomAlpha = p_value;
}

// FUNCTION: LEGORACERS2 0x4ac080
void cDisplay::GetPerformanceStats(sDisplayStats* p_out)
{
	m_Counters.UpdateStats(p_out);
}

// FUNCTION: LEGORACERS2 0x4ac0a0
UINT cDisplay::GetMaxTextureSize()
{
	return min(min(m_pCurAdapter->m_Caps.MaxTextureWidth, m_pCurAdapter->m_Caps.MaxTextureHeight), 0x400);
}

// FUNCTION: LEGORACERS2 0x4ac0d0
cVertexBuffer* cDisplay::GetShadowBuffer()
{
	return m_pShadowBuffer;
}

// FUNCTION: LEGORACERS2 0x4ac0e0
int cDisplay::InitialisePlatformSpecificGeometry(cFile*, cModel*, int, int, int, int)
{
	return 0;
}

// Out of line and not annotated: the original's copy is folded into the shared function named in the comment
// (an inline body folds into a different shared group in our link).
// Slot 0x164: 0x4abdd0 (cRenderer::SunIsVisibleAt above).
// FUNCTION: LEGORACERS2 0x4abdd0 FOLDED
intptr_t cDisplay::GetPlatformSpecificGeometry(intptr_t, int, int)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x4ac0f0
void cDisplay::SetMirrored(int p_value)
{
	m_Mirrored = p_value;
}

// FUNCTION: LEGORACERS2 0x4ac100
void cDisplay::SetLoadingTexture(int p_value)
{
	m_LoadingTexture = p_value;
}

// FUNCTION: LEGORACERS2 0x4ac110
eVideoRAMScheme cDisplay::GetVideoRAMScheme()
{
	return m_VideoRAMScheme;
}

// FUNCTION: LEGORACERS2 0x4ac120
int cDisplay::UsingHardwareTransformation()
{
	return !(m_BehaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING);
}

// Creates Direct3D and the device. Parses the command-line switches through 0x4b4a60 (switch
// present) / 0x4b4b30 (integer value): "/width", "/height", "/bpp", "/hz", "/device",
// "/wireframe" (m_fillMode = D3DFILL_WIREFRAME), "/windowed", "/options" (cApplication slot 0x90).
// Allocates gpDisplayChars, Direct3DCreate8(D3D_SDK_VERSION), EnumAdapters, picks the first
// adapter with hardware T&L (or "/device"), FindMode, CreateDevice, CheckNVidia, ResetStates, a
// 4x4 white texture, the vertex buffer of 12000 vertices and the two quad index buffers.
// FUNCTION: LEGORACERS2 0x4ac130
int cDisplay::Init()
{
	int width;
	int height;
	int bpp;
	int hz;
	int windowed;
	int i;
	int n;
	int created;
	MEMORYSTATUS status;

	sAppGraphicsSettings mode = cApplication::GetApp()->GetGraphicsSettings();
	width = mode.m_Width;
	height = mode.m_Height;
	bpp = mode.m_Bpp;
	hz = 0x3c;
	m_Adapter = -1;
#if __SIZEOF_POINTER__ == 8 // PORT: larger with a 64-bit pointer or size
	memset(&status, 0, sizeof(status));
#else
	ZERO_MEMORY(&status, 0x20, zeroStatus);
#endif
	GlobalMemoryStatus(&status);
	#if __SIZEOF_POINTER__ == 8 // PORT: a 32-bit process is told at most 2 GB
	m_TotalPhys = status.dwTotalPhys > 0x7fffffff ? 0x7fffffff : status.dwTotalPhys;
#else
	m_TotalPhys = status.dwTotalPhys;
#endif

	gpDisplayChars = new sDisplayOptions;

	strcpy(g_appState.m_Title, cApplication::GetApp()->GetAppName());

#ifndef __EMSCRIPTEN__ // the page sets the canvas
	// PLUS: the size chosen in the menu; one that the desktop has no room for (a Steam Deck taken off its dock) is left for later
	if (PlusSettings::Get(PlusSettings::eWidth) != PlusSettings::c_unset) {
		int desktopWidth;
		int desktopHeight;
		Platform::GetDesktopSize(&desktopWidth, &desktopHeight);
		width = PlusSettings::Get(PlusSettings::eWidth);
		height = PlusSettings::Get(PlusSettings::eHeight);
		bpp = 32;
		if (width < 640 || height < 480 || width > desktopWidth || height > desktopHeight) {
			width = 640;
			height = 480;
			bpp = 16; // none chosen: below
		}
	}
	gfx::ScaledSizes() = !HasCommandLineSwitch("/stretch");
	// PLUS: without a size asked for, the desktop's: full screen at its resolution, a window of three quarters of it (size
	// 0 to Platform::OpenWindow). 640 x 480 x 16 in LR2.cfg is what the original writes with every save when nothing was
	// chosen, so it counts as that.
	if (width == 640 && height == 480 && bpp == 16) {
		Platform::GetDesktopSize(&width, &height);
		bpp = 32;
		if (width == 0 || height == 0) {
			width = 640;
			height = 480;
		}
		else if (PlusSettings::WantsWindow()) {
			width = height = 0;
		}
	}
	else if (PlusSettings::WantsWindow()) {
		int desktopWidth;
		int desktopHeight;
		Platform::GetDesktopSize(&desktopWidth, &desktopHeight);
		if (width >= desktopWidth && height >= desktopHeight) {
			width = height = 0; // a saved full-screen size would not fit in a window
		}
	}
#endif

	if (HasCommandLineSwitch("/width")) {
		width = GetCommandLineSwitchInt("/width");
	}
	if (HasCommandLineSwitch("/height")) {
		height = GetCommandLineSwitchInt("/height");
	}
	if (HasCommandLineSwitch("/bpp")) {
		bpp = GetCommandLineSwitchInt("/bpp");
	}
	if (HasCommandLineSwitch("/hz")) {
		hz = GetCommandLineSwitchInt("/hz");
	}
	if (HasCommandLineSwitch("/device")) {
		m_Adapter = GetCommandLineSwitchInt("/device");
	}
	if (HasCommandLineSwitch("/wireframe")) {
		m_FillMode = D3DFILL_WIREFRAME;
	}

	if (cApplication::GetApp()->IsEditor()) {
		windowed = 1;
	}
	else {
		windowed = PlusSettings::WantsWindow(); // PLUS: or the player's choice
	}

	gpDisplayChars->SetMode(width, height, bpp, windowed == 0);
	gpDisplayChars->m_Device = m_Adapter;

	if (HasCommandLineSwitch("/options")) {
		cApplication::GetApp()->RenderingOptions();
	}

	m_VbUsage = gpDisplayChars->m_WriteOnlyVBs == 1 ? D3DUSAGE_WRITEONLY : 0;

	CreateMainWindow();
	if (windowed == 0) {
		Platform::ShowCursor(0);
	}
	SaveFpuControlWord();
	InitFpu();

	PlusSettings::ApplyFrameLimit();
	m_pD3d = gfx::GetDevice()->Open();
	if (!m_pD3d && gfx::OtherDevice()) { // PLUS: no Vulkan and no Direct3D 12
		m_pD3d = gfx::GetDevice()->Open();
	}
	if (m_pD3d) {
		if (!EnumAdapters()) {
			return 0;
		}

		n = m_numAdapters;
		if (n < 1) {
			return 0;
		}

		// The first adapter with hardware transform and lighting, unless "/device" names one.
		for (i = 0; i < n; i++) {
			if (m_Adapters[i].m_Caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) {
				break;
			}
		}
		if (i == n) {
			i = 0;
		}
		if (m_Adapter != -1 && m_Adapter < n) {
			i = m_Adapter;
		}
		m_Adapter = i;
		m_pCurAdapter = &m_Adapters[i];

		if (windowed == 1) {
			D3DDISPLAYMODE displayMode;
			int clientWidth;
			int clientHeight;

			gfx::GetDevice()->GetAdapterDisplayMode(0, &displayMode);
			width = displayMode.Width;
			height = displayMode.Height;
			bpp = FormatToBpp(displayMode.Format);
			hz = displayMode.RefreshRate;
			FindMode(&width, &height, &bpp, &hz);

			Platform::GetWindowSize(&clientWidth, &clientHeight);
			m_Mode.Width = clientWidth;
			m_Mode.Height = clientHeight;
			if (!cApplication::GetApp()->IsEditor()) {
				gpDisplayChars->SetMode(clientWidth, clientHeight, bpp, 0);
			}
			m_pCurAdapter->m_Adapter = 0;
		}
		else {
			if (FindMode(&width, &height, &bpp, &hz) != 1) {
				hz = 0;
				if (FindMode(&width, &height, &bpp, &hz) != 1) {
					bpp = 0x10;
					if (FindMode(&width, &height, &bpp, &hz) != 1) {
						// PORT: Windows lists no 16-bit modes for a program without its compatibility fix, and the
						// default is 16-bit: full screen quit at once.
						bpp = 0x20;
						if (FindMode(&width, &height, &bpp, &hz) != 1) {
							return 0;
						}
					}
				}
			}
		}

		if ((m_pCurAdapter->m_Caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) && gpDisplayChars->m_HardwareTnL == 1) {
			m_BehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
			if (m_pCurAdapter->m_Caps.DevCaps & D3DDEVCAPS_PUREDEVICE) {
				m_BehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_PUREDEVICE;
			}
		}
		else {
			m_BehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
		}
		if (cApplication::GetApp()->IsEditor()) {
			m_BehaviorFlags |= D3DCREATE_MULTITHREADED;
		}

#if __SIZEOF_POINTER__ == 8 // PORT: larger with a 64-bit pointer or size
		memset(&m_PresentParams, 0, sizeof(m_PresentParams));
#else
		ZERO_MEMORY(&m_PresentParams, 0x34, zeroPresent);
#endif
		m_PresentParams.Windowed = windowed;
		m_PresentParams.EnableAutoDepthStencil = TRUE;
		m_PresentParams.hDeviceWindow = g_appState.m_View;
		m_PresentParams.SwapEffect = D3DSWAPEFFECT_DISCARD;
		m_PresentParams.MultiSampleType = D3DMULTISAMPLE_NONE;
		m_PresentParams.BackBufferWidth = m_Mode.Width;
		m_PresentParams.BackBufferHeight = m_Mode.Height;
		m_PresentParams.BackBufferFormat = m_Mode.Format;
		ChooseDepthStencilFormat();

		if (windowed == 1) {
			m_Fullscreen = 0;
			m_PresentParams.BackBufferCount = 1;
			g_createDeviceResult = gfx::GetDevice()->CreateDevice(m_pCurAdapter->m_Adapter, g_appState.m_View, m_BehaviorFlags,
												&m_PresentParams, &m_pDevice);
			if (g_createDeviceResult != 0) {
				return 0;
			}
		}
		else {
			m_Fullscreen = 1;

			// Multisampling: the first of 2, 3 and 4 samples the adapter supports.
			if (gpDisplayChars->m_AntiAliasing == 1) {
				if (gfx::GetDevice()->CheckDeviceMultiSampleType(m_pCurAdapter->m_Adapter, m_Mode.Format, windowed,
													  D3DMULTISAMPLE_2_SAMPLES) == 0) {
					m_PresentParams.MultiSampleType = D3DMULTISAMPLE_2_SAMPLES;
				}
				else if (gfx::GetDevice()->CheckDeviceMultiSampleType(m_pCurAdapter->m_Adapter, m_Mode.Format, windowed,
														   D3DMULTISAMPLE_3_SAMPLES) == 0) {
					m_PresentParams.MultiSampleType = D3DMULTISAMPLE_3_SAMPLES;
				}
				else if (gfx::GetDevice()->CheckDeviceMultiSampleType(m_pCurAdapter->m_Adapter, m_Mode.Format, windowed,
														   D3DMULTISAMPLE_4_SAMPLES) == 0) {
					m_PresentParams.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
				}
			}

			m_PresentParams.FullScreen_RefreshRateInHz = m_Mode.RefreshRate;
			m_PresentParams.FullScreen_PresentationInterval = gpDisplayChars->m_Vsync != 0 ? 1 : D3DPRESENT_INTERVAL_IMMEDIATE;
			if (gpDisplayChars->m_TripleBuffer == 1 && gpDisplayChars->m_Vsync == 1) {
				m_PresentParams.BackBufferCount = 2;
			}
			else {
				m_PresentParams.BackBufferCount = 1;
			}

			g_createDeviceResult = gfx::GetDevice()->CreateDevice(m_pCurAdapter->m_Adapter, g_appState.m_View, m_BehaviorFlags,
												&m_PresentParams, &m_pDevice);
			if (g_createDeviceResult != 0) {
				// Fall back to 640x480x16.
				width = 0x280;
				height = 0x1e0;
				bpp = 0x10;
				hz = 0;
				if (FindMode(&width, &height, &bpp, &hz) != 1) {
					return 0;
				}
				m_PresentParams.BackBufferWidth = m_Mode.Width;
				m_PresentParams.BackBufferHeight = m_Mode.Height;
				m_PresentParams.BackBufferFormat = m_Mode.Format;
				g_createDeviceResult = gfx::GetDevice()->CreateDevice(m_pCurAdapter->m_Adapter, g_appState.m_View,
													m_BehaviorFlags, &m_PresentParams, &m_pDevice);
				if (g_createDeviceResult != 0) {
					return 0;
				}
			}

			gpDisplayChars->SetMode(m_Mode.Width, m_Mode.Height, bpp, windowed == 0);
		}

		m_TextureMem = gfx::GetDevice()->GetAvailableTextureMem();

		ZERO_MEMORY(m_Transforms.m_Identity, 0x40, zeroMatrix);
		m_Transforms.m_Identity[0] = 1.0f;
		m_Transforms.m_Identity[5] = 1.0f;
		m_Transforms.m_Identity[10] = 1.0f;
		m_Transforms.m_Identity[15] = 1.0f;

		CheckNVidia();

		if (!EnumTextureFormats()) {
			return 0;
		}

		{
			cRect rect(0, 0, m_Mode.Width, m_Mode.Height);
			m_FullScreenViewport = CreateViewport(rect);
		}
		if (m_FullScreenViewport == -1) {
			return 0;
		}
		SetCurrentViewport(m_FullScreenViewport);
		ResetStates();

		sColour4 black;
		black.m_R = black.m_G = black.m_B = black.m_A = (unsigned char) FloatToInt(0.0f);
		SetBackgroundColour(black);
		m_MaterialList.InitializeTables();
		ResetStates();

		gfx::GetDevice()->LightEnable(0x1f, TRUE);
		gfx::GetDevice()->LightEnable(0x1f, FALSE);

		for (i = 4; i != 0; i--) {
			EraseBackSurface(7);
			DisplayBackSurface();
		}

		// A 4x4 white texture (the texture of the empty name).
		int pixels[16];
		cBitmap source;
		m_WhiteTexture = LoadTexture("", tMapTypeBase, -1, 0, 1);
		CreateTexture(1, m_WhiteTexture, 4, 4, 1, &created, 0);
		source.m_FlagBits &= 0xfe00;
		source.m_Kind = 1;
		source.m_Width = 4;
		source.m_Height = 4;
		source.m_Bpp = 0x20;
		source.m_pData = (unsigned char*) pixels;
		FILL_MEMORY(pixels, -1, 0x40, fillPixels);
		GetTexture(m_WhiteTexture)->UploadBitmap(source);

		m_pShadowBuffer = CreateVertexBuffer(1, 12000, 0, 1);
		m_pShadowBuffer->SetDirectAccess(1);

		m_pShadowIndexBuffer = CreatePrimitiveBuffer(tTriangleListPrimitive, 18000);
		if (m_pShadowIndexBuffer->Open(0, 18000, 1) == 1) {
			unsigned short* index = m_pShadowIndexBuffer->m_pVertexIndices;
			for (i = 0; i < 3000; i++) {
				*index++ = (short) ((i << 2) + 0);
				*index++ = (short) ((i << 2) + 1);
				*index++ = (short) ((i << 2) + 2);
				*index++ = (short) ((i << 2) + 1);
				*index++ = (short) ((i << 2) + 3);
				*index++ = (short) ((i << 2) + 2);
			}
			m_pShadowIndexBuffer->Close(1, 1);
		}

		m_pParticleIndexBuffer = CreatePrimitiveBuffer(tTriangleListPrimitive, 0xc00);
		if (m_pParticleIndexBuffer->Open(0, 0xc00, 1) == 1) {
			unsigned short* index = m_pParticleIndexBuffer->m_pVertexIndices;
			for (i = 0; i < 0x200; i++) {
				*index++ = (short) ((i << 2) + 0);
				*index++ = (short) ((i << 2) + 1);
				*index++ = (short) ((i << 2) + 2);
				*index++ = (short) ((i << 2) + 1);
				*index++ = (short) ((i << 2) + 3);
				*index++ = (short) ((i << 2) + 2);
			}
			m_pParticleIndexBuffer->Close(1, 1);
		}

		SetupTerrainResources(1);

		m_PrimitiveBlends.Reset(2);
		m_PrimitiveBlends.AddLayer(0, -1, 0, 0);
		m_PrimitiveBlends.AddLayer(4, -1, 1, 0);

		cRenderGroup mesh;
		mesh.GetTextureBlends()->Reset(1);
		mesh.GetTextureBlends()->AddLayer(0, 0, 0, 0);
		CreateRenderSetup(mesh);

		if (m_CreateImmediately == 1) {
			CreateVertexBuffers();
		}
		return 1;
	}
	return 0;
}

// Flags NVIDIA chips up to the GeForce3 by PCI device id; write-only vertex buffers are then
// turned off. The "NVidia" option can veto the flag.
// FUNCTION: LEGORACERS2 0x4acd00
void cDisplay::CheckNVidia()
{
	// match-only AGG-FRAME: the original frame holds three identifiers and the middle one is filled. Probably
	// stands for two more identifier-sized locals of the original whose use was compiled out (UNVERIFIED).
	D3DADAPTER_IDENTIFIER8 ids[3];

	m_Nvidia = 0;
	if (gfx::GetDevice()->GetAdapterIdentifier(m_Adapter, D3DENUM_NO_WHQL_LEVEL, &ids[1]) == D3D_OK) {
		switch (ids[1].VendorId) {
		case 0x10de:
			switch (ids[1].DeviceId) {
			case 0x20:
			case 0x28:
			case 0x29:
			case 0x2c:
			case 0x2d:
			case 0xa0:
			case 0x100:
			case 0x101:
			case 0x103:
			case 0x110:
			case 0x111:
			case 0x113:
			case 0x150:
			case 0x151:
			case 0x152:
			case 0x153:
			case 0x200:
				m_Nvidia = 1;
				break;
			}
			break;
		// UNSURE-FORM: the original tests a second vendor above 0x10de whose body compiles to nothing: here a
		// device switch with no affected device. Neither the vendor number (3dfx here) nor the body is recoverable.
		case 0x121a:
			switch (ids[1].DeviceId) {
			default:
				break;
			}
			break;
		}
	}

	if (m_Nvidia == 1) {
		m_VbUsage = 0;
	}

	if (!gpDisplayChars->m_Nvidia) {
		m_Nvidia = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4acfb0
int cDisplay::CreateVertexBuffers()
{
	gfx::GetDevice()->CreateVertexBuffer(
		0x10000,
		m_VbUsage | D3DUSAGE_DYNAMIC,
		D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1,
		D3DPOOL_DEFAULT,
		&m_pParticleVertexBuffer
	);
	gfx::GetDevice()->CreateVertexBuffer(
		m_numVertices * 0x24,
		m_VbUsage | D3DUSAGE_DYNAMIC,
		D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1,
		D3DPOOL_DEFAULT,
		&m_pTerrainVertexBuffer
	);

	if (!UsingHardwareTransformation()) {
		gfx::GetDevice()->CreateVertexBuffer(
			m_numVertices * 0x1c,
			m_VbUsage | D3DUSAGE_DYNAMIC,
			D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1,
			D3DPOOL_DEFAULT,
			&m_pTerrainProcessedBuffer
		);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4ad060
void cDisplay::Shutdown()
{
	int i;

	SetupTerrainResources(0);

	for (i = 0; i < cDisplay::c_buffers; i++) {
		if (m_VertexBufferObjects[i].m_pEntry) {
			m_VertexBufferObjects[i].Delete();
		}
	}

	for (i = 0; i < cDisplay::c_buffers; i++) {
		if (m_IndexBuffers[i].m_Flags.m_Used) {
			m_IndexBuffers[i].Delete();
		}
	}

	for (i = 0; i < 16; i++) {
		DeleteViewport(i);
	}

	if (m_pDevice) {
		gfx::GetDevice()->ReleaseDevice();
		m_pDevice = NULL;
	}

	if (m_pD3d) {
		gfx::GetDevice()->Close();
		m_pD3d = NULL;
	}

	RestoreFpuControlWord();

	if (m_Fullscreen == 1) {
		Platform::ShowCursor(1);
	}

	if (gpDisplayChars) {
		delete gpDisplayChars;
		gpDisplayChars = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x4ad130
int cDisplay::MaskToBits(DWORD p_mask)
{
	switch (p_mask) {
	case 0x01:
		return 1;
	case 0x03:
		return 2;
	case 0x07:
		return 3;
	case 0x0f:
		return 4;
	case 0x1f:
		return 5;
	case 0x3f:
		return 6;
	case 0x7f:
		return 7;
	case 0xff:
		return 8;
	default:
		return 0;
	}
}

// Collects the HAL adapters that have the capabilities the renderer needs (at most 10).
// FUNCTION: LEGORACERS2 0x4ad2c0
int cDisplay::EnumAdapters()
{
	int count = gfx::GetDevice()->GetAdapterCount();
	m_numAdapters = 0;

	for (int i = 0; i < count; i++) {
		D3DCAPS8 caps;
		D3DADAPTER_IDENTIFIER8 id;
		FILL_MEMORY(&caps, 0, 0xd4, fillCaps);
		FILL_MEMORY(&id, 0, 0x42c, fillId);

		g_createDeviceResult = gfx::GetDevice()->GetDeviceCaps(i, &caps);
		if (g_createDeviceResult == D3D_OK) {
			g_createDeviceResult = gfx::GetDevice()->GetAdapterIdentifier(i, D3DENUM_NO_WHQL_LEVEL, &id);
			if (g_createDeviceResult == D3D_OK) {
				sAdapterInfo* info = &m_Adapters[m_numAdapters];
				if (m_numAdapters < 10 && caps.DeviceType == D3DDEVTYPE_HAL &&
					(caps.DevCaps & D3DDEVCAPS_HWRASTERIZATION) && (caps.DevCaps & D3DDEVCAPS_DRAWPRIMTLVERTEX) &&
					(caps.ShadeCaps & (D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND)) ==
						(D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND) &&
					(caps.TextureOpCaps & (D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_ADD)) ==
						(D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_ADD) &&
					(caps.PrimitiveMiscCaps & (D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW)) ==
						(D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW) &&
					(caps.ZCmpCaps & (D3DPCMPCAPS_LESSEQUAL | D3DPCMPCAPS_ALWAYS)) ==
						(D3DPCMPCAPS_LESSEQUAL | D3DPCMPCAPS_ALWAYS) &&
					(caps.AlphaCmpCaps & (D3DPCMPCAPS_LESSEQUAL | D3DPCMPCAPS_ALWAYS)) ==
						(D3DPCMPCAPS_LESSEQUAL | D3DPCMPCAPS_ALWAYS) &&
					(caps.SrcBlendCaps & (D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCALPHA)) ==
						(D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCALPHA) &&
					(caps.DestBlendCaps &
					 (D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCCOLOR | D3DPBLENDCAPS_INVSRCCOLOR |
					  D3DPBLENDCAPS_INVSRCALPHA)) ==
						(D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCCOLOR | D3DPBLENDCAPS_INVSRCCOLOR |
						 D3DPBLENDCAPS_INVSRCALPHA) &&
					(caps.TextureCaps & (D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_MIPMAP)) ==
						(D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_MIPMAP) &&
					(caps.TextureAddressCaps & (D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_CLAMP)) ==
						(D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_CLAMP)) {
					info->m_Adapter = i;
					info->m_Caps = caps;
					strcpy(info->m_Driver, id.Driver);
					strcpy(info->m_Description, id.Description);
					m_numAdapters++;
				}
			}
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4ad540
int cDisplay::FormatToBpp(D3DFORMAT p_format)
{
	int bpp = 0;

	switch (p_format) {
	case D3DFMT_R8G8B8:
		return 24;
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		return 32;
	case D3DFMT_R5G6B5:
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A1R5G5B5:
	case D3DFMT_A4R4G4B4:
	case D3DFMT_R3G3B2:
	case D3DFMT_X4R4G4B4:
		bpp = 16;
	}

	return bpp;
}

// FUNCTION: LEGORACERS2 0x4ad5a0
UINT cDisplay::GetNumScreenResolutions()
{
	return gfx::GetDevice()->GetAdapterModeCount(m_pCurAdapter->m_Adapter);
}

// FUNCTION: LEGORACERS2 0x4ad5c0
void cDisplay::GetScreenResolution(UINT p_mode, int* p_width, int* p_height, int* p_bpp, int* p_refresh)
{
	D3DDISPLAYMODE mode;
	ZERO_MEMORY(&mode, 0x10, zero);
	gfx::GetDevice()->EnumAdapterModes(m_pCurAdapter->m_Adapter, p_mode, &mode);
	*p_width = mode.Width;
	*p_height = mode.Height;
	*p_refresh = mode.RefreshRate;
	*p_bpp = FormatToBpp(mode.Format);
}

// PLUS: the back buffer of a window that has another size now; the reset is SetScreenResolution's, without its full-screen
// choice of a mode.
int cDisplay::ResizeBackBuffer(int p_width, int p_height)
{
	m_Mode.Width = p_width;
	m_Mode.Height = p_height;
	m_PresentParams.BackBufferWidth = p_width;
	m_PresentParams.BackBufferHeight = p_height;
	gpDisplayChars->SetMode(p_width, p_height, gpDisplayChars->m_Bpp, 0);
	cRect rect(0, 0, p_width, p_height);
	SetViewport(m_FullScreenViewport, rect);
	return SetScreenResolution(p_width, p_height, m_Bpp, -1);
}

int cDisplay::FollowVerticalSync()
{
	if (m_Fullscreen != 1) {
		return 0;
	}
	m_PresentParams.FullScreen_PresentationInterval = gpDisplayChars->m_Vsync != 0 ? 1 : D3DPRESENT_INTERVAL_IMMEDIATE;
	return 1;
}

int ResizeBackBuffer(int p_width, int p_height)
{
	return g_display.ResizeBackBuffer(p_width, p_height);
}

// PLUS: between a window and full screen while the game runs. 0: the device did not take it.
int cDisplay::SwitchFullscreen(int p_full, int p_width, int p_height)
{
	m_Fullscreen = p_full;
	gpDisplayChars->m_Fullscreen = p_full;
	m_PresentParams.Windowed = !p_full;
	m_PresentParams.BackBufferCount = 1;
	m_PresentParams.MultiSampleType = D3DMULTISAMPLE_NONE;
	if (p_full) {
		FollowVerticalSync();
		Platform::SetFullscreen(1, p_width, p_height);
		return SetScreenResolution(p_width, p_height, 32, 0);
	}
	m_PresentParams.FullScreen_RefreshRateInHz = 0;
	m_PresentParams.FullScreen_PresentationInterval = 0;
	// The device leaves full screen before the window changes: until then the display is not the desktop's.
	if (!ResizeBackBuffer(p_width, p_height)) {
		return 0;
	}
	Platform::SetFullscreen(0, p_width, p_height);
	int width;
	int height;
	Platform::GetWindowSize(&width, &height);
	return (width == p_width && height == p_height) || width < 64 || height < 64 || ResizeBackBuffer(width, height);
}

int SwitchFullscreen(int p_full, int p_width, int p_height)
{
	return g_display.SwitchFullscreen(p_full, p_width, p_height);
}

// Changes the full-screen mode: finds the closest mode (retrying with any refresh rate), resets the
// device to it and redraws the loading texture on four buffers. PORT: in a window it resizes the window
// instead (the original does nothing there). Returns 0 when the display asks to quit afterwards (0x7ec == 8).
// FUNCTION: LEGORACERS2 0x4ad640
int cDisplay::SetScreenResolution(int p_width, int p_height, int p_bpp, int p_refresh)
{
	if (p_refresh == -1) {
		// PLUS: ResizeBackBuffer has set the size: only the reset below
	}
	else if (gpDisplayChars->m_Fullscreen != 1) {
		// PORT: a window takes the size asked for, or what the system allows of it; the depth stays the desktop's.
		int width;
		int height;
		Platform::SetWindowSize(p_width, p_height);
		Platform::GetWindowSize(&width, &height);
		m_Mode.Width = width;
		m_Mode.Height = height;
		m_PresentParams.BackBufferWidth = width;
		m_PresentParams.BackBufferHeight = height;
		gpDisplayChars->SetMode(width, height, gpDisplayChars->m_Bpp, 0);

		cRect rect(0, 0, width, height);
		SetViewport(m_FullScreenViewport, rect);
	}
	else {
		while (p_refresh != -1) {
			if (FindMode(&p_width, &p_height, &p_bpp, &p_refresh) != 1) {
				if (p_refresh == 0) {
					p_refresh = -1;
				}
				else if (p_refresh > 0) {
					p_refresh = 0;
				}
				continue;
			}

			m_PresentParams.BackBufferWidth = m_Mode.Width;
			m_PresentParams.BackBufferHeight = m_Mode.Height;
			m_PresentParams.BackBufferFormat = m_Mode.Format;
			ChooseDepthStencilFormat();

			gpDisplayChars->SetMode(m_Mode.Width, m_Mode.Height, m_Bpp, gpDisplayChars->m_Fullscreen);

			cRect rect(0, 0, m_Mode.Width, m_Mode.Height);
			SetViewport(m_FullScreenViewport, rect);
			break;
		}
	}

	{
		ReleaseDeviceResources();
		while (1) {
			if (gfx::GetDevice()->TestCooperativeLevel() == D3DERR_DEVICELOST) {
				return 1;
			}
			gfx::GetDevice()->Reset(&m_PresentParams);
			gfx::GetDevice()->TestCooperativeLevel();
			ResetStates();

			sOverlayProps desc;
			cTextureBlends state;
			cTextureRect texture;
			int tex = m_LoadingTexture;
			texture.Page = tex;
			cTextureUV uv0(0.0f, 1.0f);
			cTextureUV uv1(1.0f, 0.0f);
			texture.Uv[0] = uv0;
			texture.Uv[1] = uv1;
			desc.Texture = texture;
			desc.Positions[0] = sPoint(0.375f, 0.47f);
			desc.Positions[1] = sPoint(0.625f, 0.53f);
			state.Reset(1);
			state.AddLayer(0, tex, 0, 0);

			if (m_LoadingTexture != -1 && m_Textures[m_LoadingTexture].m_inUse) {
				CreateVideoTexture(&m_Textures[m_LoadingTexture]);
				m_Textures[m_LoadingTexture].UpdateVideoTexture();
			}

			for (int k = 0; k < 4; k++) {
				EraseBackSurface(7);
				if (m_LoadingTexture != -1) {
					SetRenderPipeline(tOverlayRendering);
					RenderOverlay(&desc, state);
					SetRenderPipeline(tUndoOverlayRendering);
				}
				DisplayBackSurface();
			}

			if (m_LoadingTexture != -1 && m_Textures[m_LoadingTexture].m_inUse) {
				m_Textures[m_LoadingTexture].ReleaseSystemCopy();
			}

			UploadLights();
			CreateVertexBuffers();
			if (RestoreDeviceResources() == 1) {
				break;
			}
			ReleaseDeviceResources();
			if (DegradeVideoRAMScheme() == 0) {
				break;
			}
		}

		ResetStates();
		if (GetVideoRAMScheme() == tVRAMInsufficient) {
			return 0;
		}
	}
	return 1;
}

// Picks the mode of the current adapter with the given depth (and refresh rate, unless it is 0)
// that is closest to, but not larger than, the requested size.
// FUNCTION: LEGORACERS2 0x4ada60
int cDisplay::FindMode(int* p_width, int* p_height, int* p_bpp, int* p_refresh)
{
	int count = gfx::GetDevice()->GetAdapterModeCount(m_pCurAdapter->m_Adapter);
	int best = 0x7fffffff;
	D3DDISPLAYMODE bestMode;

	for (int i = 0; i < count; i++) {
		D3DDISPLAYMODE mode;
		ZERO_MEMORY(&mode, 0x10, zero);
		gfx::GetDevice()->EnumAdapterModes(m_pCurAdapter->m_Adapter, i, &mode);

		if (*p_bpp == FormatToBpp(mode.Format) && (int) mode.Width <= *p_width &&
			(int) mode.Height <= *p_height && (*p_refresh == 0 || mode.RefreshRate == *p_refresh)) {
			int diff = (*p_width - mode.Width) + (*p_height - mode.Height);
			if (best > diff) {
				best = diff;
				bestMode = mode;
			}
		}
	}

	if (best == 0x7fffffff) {
		return 0;
	}

	*p_width = bestMode.Width;
	*p_height = bestMode.Height;
	m_Bpp = *p_bpp;
	m_Mode = bestMode;
	return 1;
}

// Invalidates the state caches and sets the default render states.
// FUNCTION: LEGORACERS2 0x4adba0
void cDisplay::ResetStates()
{
	int i;

	for (i = 0; i < 0xac; i++) {
		m_RenderStates[i] = 0x12345678;
	}
	for (i = 0; i < 0x100; i++) {
		m_StageStates[0][i] = 0x12345678;
	}
	for (i = 0; i < 8; i++) {
		m_StageTextures[i] = 0x12345678;
	}

	m_VertexShader = 0;
	m_StreamSource = 0;

	if (m_pDevice) {
		SetRenderState(D3DRS_FILLMODE, m_FillMode);
		SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
		SetRenderState(D3DRS_ZBIAS, 0);
		SetRenderState(D3DRS_COLORVERTEX, FALSE);
		SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
		SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
		SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
		SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

		if (m_Bpp > 16) {
			SetRenderState(D3DRS_DITHERENABLE, FALSE);
		}
		else {
			SetRenderState(D3DRS_DITHERENABLE, gpDisplayChars->m_Dithering);
		}

		SetRenderState(D3DRS_CULLMODE, m_Mirrored ? D3DCULL_CW : D3DCULL_CCW);
		SetRenderState(D3DRS_EDGEANTIALIAS, FALSE);
		SetRenderState(D3DRS_SPECULARENABLE, FALSE);
		SetRenderState(D3DRS_LASTPIXEL, FALSE);
		SetRenderState(D3DRS_FOGENABLE, FALSE);
		SetRenderState(D3DRS_FOGCOLOR, 0);
		SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
		SetRenderState(D3DRS_FOGSTART, 0);
		SetRenderState(D3DRS_FOGEND, 0);
		SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);
		SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
		SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderState(D3DRS_ALPHAREF, 0x7f);
		SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
		SetRenderState(D3DRS_STENCILMASK, 0xffffffff);
		SetRenderState(D3DRS_STENCILWRITEMASK, 0xffffffff);
		SetRenderState(D3DRS_CLIPPING, TRUE);
		SetRenderState(D3DRS_LIGHTING, TRUE);
		SetRenderState(D3DRS_TEXTUREFACTOR, 0xffffffff);
		SetRenderState(D3DRS_STENCILENABLE, FALSE);
		SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		SetRenderState(D3DRS_STENCILREF, 0);
		SetRenderState(D3DRS_LOCALVIEWER, TRUE);
		SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
		SetRenderState(D3DRS_VERTEXBLEND, D3DVBF_DISABLE);
		SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
		SetRenderState(D3DRS_AMBIENT, m_AmbientColour);

		if (m_PresentParams.MultiSampleType != D3DMULTISAMPLE_NONE) {
			SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
		}

		SetLinearFiltering(1);
		SetZBuffer(1);
		SetTransparency(tNotTransparent);
	}

	ResetTextureStages();
	SetRenderPipeline(tGenericRendering);
}

// FUNCTION: LEGORACERS2 0x4ae010
void cDisplay::ResetTextureStages()
{
	if (m_pDevice) {
		for (int i = 0; i < 8; i++) {
			gfx::GetDevice()->SetTexture(i, NULL);
			m_StageTextures[i] = 0x12345678;

			SetTextureStageState(i, D3DTSS_COLOROP, D3DTOP_DISABLE);
			SetTextureStageState(i, D3DTSS_COLORARG1, D3DTA_TEXTURE);
			SetTextureStageState(i, D3DTSS_COLORARG2, D3DTA_CURRENT);
			SetTextureStageState(i, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
			SetTextureStageState(i, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
			SetTextureStageState(i, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
			SetTextureStageState(i, D3DTSS_TEXCOORDINDEX, 0);
			SetTextureStageState(i, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			SetTextureStageState(i, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			SetTextureStageState(i, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			SetTextureStageState(i, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			SetTextureStageState(i, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			SetTextureStageState(i, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			SetTextureStageState(i, D3DTSS_MIPMAPLODBIAS, 0);
			SetTextureStageState(i, D3DTSS_MAXMIPLEVEL, 0);
			SetTextureStageState(i, D3DTSS_BORDERCOLOR, 0);
			SetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, 0);
		}
		SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	}
}

// FUNCTION: LEGORACERS2 0x4ae360
int cDisplay::CreateViewport(cRect p_viewport)
{
	int i;

	for (i = 0; i < 16; i++) {
		if (!m_Viewports[i].m_Used) {
			break;
		}
	}
	if (i == 16) {
		return -1;
	}

	m_Viewports[i].m_Used = 1;
	SetViewport(i, p_viewport);
	return i;
}

// FUNCTION: LEGORACERS2 0x4ae3d0
void cDisplay::SetViewport(int p_index, cRect p_viewport)
{
	sViewportSlot* slot = &m_Viewports[p_index];

	memset(&slot->m_Viewport, 0, sizeof(slot->m_Viewport));
	slot->m_Viewport.X = p_viewport.X;
	slot->m_Viewport.Y = p_viewport.Y;
	slot->m_Viewport.Width = p_viewport.Width;
	slot->m_Viewport.Height = p_viewport.Height;
	slot->m_Viewport.MinZ = 0.0f;
	slot->m_Viewport.MaxZ = 1.0f;
}

// Makes a viewport slot the current viewport.
// FUNCTION: LEGORACERS2 0x4ae430
void cDisplay::SetCurrentViewport(int p_index)
{
	sViewportSlot* slot = &m_Viewports[p_index];

	g_createDeviceResult = gfx::GetDevice()->SetViewport(&slot->m_Viewport);
	m_CurrentViewport = p_index;
	SetViewRect(&slot->m_Viewport);
}

// Caches the viewport rectangle (signed: fild; x, y, x + width, y + height, width, height, half sizes) and
// rebuilds the matrix at m_transforms.m_matrices[4], which maps clip space to the viewport.
// FUNCTION: LEGORACERS2 0x4ae480
void cDisplay::SetViewRect(const D3DVIEWPORT8* p_viewport)
{
	m_View.m_Pos.m_X = (float) (int) p_viewport->X;
	m_View.m_Pos.m_Y = (float) (int) p_viewport->Y;
	m_View.m_Size.m_X = (float) (int) p_viewport->Width;
	m_View.m_Size.m_Y = (float) (int) p_viewport->Height;
	m_View.m_HalfSize = m_View.m_Size;
	m_View.m_HalfSize *= 0.5f;
	m_View.m_Max.m_X = m_View.m_Size.m_X + m_View.m_Pos.m_X;
	m_View.m_Max.m_Y = m_View.m_Size.m_Y + m_View.m_Pos.m_Y;

	FILL_MEMORY(m_Transforms.m_Matrices[4].m_M, 0, 0x40, fillMatrix);
	m_Transforms.m_Matrices[4].m_M[5] = -m_View.m_HalfSize.m_Y;
	m_Transforms.m_Matrices[4].m_M[10] = 1.0f;
	m_Transforms.m_Matrices[4].m_M[15] = 1.0f;
	m_Transforms.m_Matrices[4].m_M[0] = m_View.m_HalfSize.m_X;
	float vx = m_View.m_Pos.m_X;
	m_Transforms.m_Matrices[4].m_M[12] = vx + m_View.m_HalfSize.m_X;
	float vy = m_View.m_Pos.m_Y;
	m_Transforms.m_Matrices[4].m_M[13] = vy + m_View.m_HalfSize.m_Y;
}

// FUNCTION: LEGORACERS2 0x4ae5a0
void cDisplay::DeleteViewport(int p_index)
{
	m_Viewports[p_index].m_Used = 0;
}

// Sets the material (and ambient colour) from a packed colour: diffuse / ambient / specular /
// emissive colours of m_Material (a D3DMATERIAL8 with alpha 1).
// FUNCTION: LEGORACERS2 0x4ae5c0
void cDisplay::SetBackgroundColour(sColour4 p_colour)
{
	D3DMATERIAL8* material = &m_Material;
	memset(material, 0, sizeof(D3DMATERIAL8));

	material->Ambient.r = material->Diffuse.r = material->Specular.r = (float) p_colour.m_R * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	material->Ambient.g = material->Diffuse.g = material->Specular.g = (float) p_colour.m_G * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	material->Ambient.b = material->Diffuse.b = material->Specular.b = (float) p_colour.m_B * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	material->Ambient.a = material->Diffuse.a = material->Specular.a = 1.0f;
	material->Emissive.r = 1.0f;
	material->Emissive.g = 1.0f;
	material->Emissive.b = 1.0f;
	material->Emissive.a = 1.0f;
	material->Power = 5.0f;
}

// Fills the channel description of a texture format: the shifts and widths of the red, green, blue
// and alpha channels (as the number of bits lost against 8), their masks and the pixel size.
// Formats that are not listed keep the previous values.
// FUNCTION: LEGORACERS2 0x4ae660
void cTextureEntrySub::SetFormat(int p_format)
{
	unsigned int rMask;
	unsigned int gMask;
	unsigned int bMask;
	unsigned int mask;

	switch (p_format) {
	case 0x14:
		m_RMask = 0xff0000;
		m_GMask = 0xff00;
		m_bMask = 0xff;
		m_AMask = 0;
		m_Bpp = 0x18;
		break;
	case 0x15:
		m_RMask = 0xff0000;
		m_GMask = 0xff00;
		m_bMask = 0xff;
		m_AMask = 0xff000000;
		m_Bpp = 0x20;
		break;
	case 0x16:
		m_RMask = 0xff0000;
		m_GMask = 0xff00;
		m_bMask = 0xff;
		m_AMask = 0;
		m_Bpp = 0x20;
		break;
	case 0x17:
		m_RMask = 0xf800;
		m_GMask = 0x7e0;
		m_bMask = 0x1f;
		m_AMask = 0;
		m_Bpp = 0x10;
		break;
	case 0x18:
		m_RMask = 0x7c00;
		m_GMask = 0x3e0;
		m_bMask = 0x1f;
		m_AMask = 0;
		m_Bpp = 0x10;
		break;
	case 0x19:
		m_RMask = 0x7c00;
		m_GMask = 0x3e0;
		m_bMask = 0x1f;
		m_AMask = 0x8000;
		m_Bpp = 0x10;
		break;
	case 0x1a:
		m_RMask = 0xf00;
		m_GMask = 0xf0;
		m_bMask = 0xf;
		m_AMask = 0xf000;
		m_Bpp = 0x10;
		break;
	case 0x1b:
		m_RMask = 0xe0;
		m_GMask = 0x1c;
		m_bMask = 3;
		m_AMask = 0;
		m_Bpp = 8;
		break;
	case 0x1c:
		m_RMask = 0;
		m_GMask = 0;
		m_bMask = 0;
		m_AMask = 0xff;
		m_Bpp = 8;
		break;
	case 0x1d:
		m_RMask = 0xe0;
		m_GMask = 0x1c;
		m_bMask = 3;
		m_AMask = 0xff00;
		m_Bpp = 0x10;
		break;
	case 0x1e:
		m_RMask = 0xf00;
		m_GMask = 0xf0;
		m_bMask = 0xf;
		m_AMask = 0;
		m_Bpp = 0x10;
		break;
	// Formats without channel masks: palettised, depth, bump-map and FOURCC formats.
	case 0:
	case 0x28:
		m_AMask = 0;
		m_bMask = 0;
		m_GMask = 0;
		m_RMask = 0;
		m_Bpp = 0;
		break;
	case 0x29:
	case 0x32:
	case 0x33:
	case 0x34:
	case 0x3c:
	case 0x3d:
	case 0x3e:
	case 0x3f:
	case 0x40:
	case 0x41:
	case 0x46:
	case 0x47:
	case 0x49:
	case 0x4b:
	case 0x4d:
	case 0x4f:
	case 0x50:
	case 100:
	case 0x65:
	case 0x66:
	case 0x31545844: // DXT1
	case 0x32545844: // DXT2
	case 0x33545844: // DXT3
	case 0x34545844: // DXT4
	case 0x35545844: // DXT5
	case 0x32595559: // YUY2
	case 0x59565955: // UYVY
		m_AMask = 0;
		m_bMask = 0;
		m_GMask = 0;
		m_RMask = 0;
		m_Bpp = 0;
		break;
	}

	rMask = m_RMask;
	gMask = m_GMask;
	bMask = m_bMask;
	mask = m_RMask;
	m_AShift = 0;
	m_bShift = 0;
	m_GShift = 0;
	m_RShift = 0;

	if (mask != 0 && gMask != 0 && bMask != 0) {
		for (; (mask & 1) == 0; mask = (int) mask >> 1) {
			m_RShift++;
		}
		for (; (gMask & 1) == 0; gMask = (int) gMask >> 1) {
			m_GShift++;
		}
		for (; (bMask & 1) == 0; bMask = (int) bMask >> 1) {
			m_bShift++;
		}
	}

	mask = m_AMask;
	if (mask != 0) {
		for (; (mask & 1) == 0; mask = (int) mask >> 1) {
			m_AShift++;
		}
	}

	m_RBits = GetChannelLostBits(rMask >> m_RShift);
	m_GBits = GetChannelLostBits(m_GMask >> m_GShift);
	m_bBits = GetChannelLostBits(m_bMask >> m_bShift);
	m_ABits = GetChannelLostBits(m_AMask >> m_AShift);
	m_Bytes = m_Bpp >> 3;
}

// The number of bits a channel of the given maximum value lacks to fill 8 bits.
// FUNCTION: LEGORACERS2 0x4ae9d0
unsigned int GetChannelLostBits(unsigned int p_max)
{
	switch (p_max) {
	case 0x7f:
		return 1;
	case 0x3f:
		return 2;
	case 0x1f:
		return 3;
	case 0xf:
		return 4;
	case 7:
		return 5;
	case 3:
		return 6;
	case 1:
		return 7;
	default:
		return 0;
	}
}

// FUNCTION: LEGORACERS2 0x4aeac0
int cDisplay::LockSurface(int p_rect, gfx::Surface* p_surface, D3DLOCKED_RECT* p_out)
{
	if (p_surface) {
		return gfx::GetDevice()->LockSurface(p_surface, p_out, (const RECT*) p_rect, 0) == 0;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4aeaf0
int cDisplay::UnlockSurface(gfx::Surface* p_surface)
{
	return gfx::GetDevice()->UnlockSurface(p_surface) == 0;
}

// FUNCTION: LEGORACERS2 0x4aeb10
int cDisplay::GetSurfaceDesc(D3DSURFACE_DESC* p_desc, gfx::Surface* p_surface)
{
	g_createDeviceResult = gfx::GetDevice()->GetSurfaceDesc(p_surface, p_desc);
	return 1;
}

// Whether the current adapter supports cube textures.
// FUNCTION: LEGORACERS2 0x4aeb30
int cDisplay::AreCubeTexturesAvailable()
{
	return (m_pCurAdapter->m_Caps.TextureCaps >> 11) & 1;
}

// FUNCTION: LEGORACERS2 0x4aeb50
unsigned int cDisplay::GetAdditionalVertexFlags(unsigned char p_flags)
{
	unsigned int result = 0;
	if (p_flags & 8) {
		if (SupportsDotProduct3() == 1) {
			result = 0x10;
		}
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4aeb70
int cDisplay::UsesShadowVolumes()
{
	if (UsingHardwareTransformation() && IsStencilBufferPresent() == 1 && DetailLevel > 9 && QualityLevel > 8) {
		return 1;
	}
	return 0;
}

// Picks the first depth / stencil format of the table for the current colour depth that the
// adapter supports.
// FUNCTION: LEGORACERS2 0x4aebb0
int cDisplay::ChooseDepthStencilFormat()
{
	const D3DFORMAT* formats = g_depthFormats32;
	int count = g_numDepthFormats32;
	int i;

	if (m_Bpp <= 16) {
		formats = g_depthFormats16;
		count = g_numDepthFormats16;
	}

	m_StencilBits = 0;
	m_StencilBufferPresent = 0;
	for (i = 0; i < count; i++) {
		if (gfx::GetDevice()->CheckDeviceFormat(m_pCurAdapter->m_Adapter, m_Mode.Format, D3DUSAGE_DEPTHSTENCIL,
									 D3DRTYPE_SURFACE, formats[i]) == D3D_OK) {
			if (formats[i] == D3DFMT_D24S8) {
				m_StencilBufferPresent = 1;
			}
			m_PresentParams.AutoDepthStencilFormat = formats[i];
			return 1;
		}
	}
	return 0;
}

// Texture memory in megabytes.
// FUNCTION: LEGORACERS2 0x4aec60
int cDisplay::GetTextureMemory()
{
	return (int) m_TextureMem >> 20;
}

// FUNCTION: LEGORACERS2 0x4aec70
int cDisplay::SupportsMultiTexture()
{
	sAdapterInfo* adapter = m_pCurAdapter;

	if (!(adapter->m_Caps.DevCaps & 0x4000) && adapter->m_Caps.MaxTextureBlendStages >= 2 &&
		adapter->m_Caps.MaxSimultaneousTextures >= 2) {
		return 1;
	}
	return 0;
}

// Depth / stencil formats tried in order: the 16 list when m_bpp <= 16, the 32 list above 16 bpp.
// D3DFORMAT arrays (an enum array keeps 4-byte alignment; the second list is at 0x549e1c). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x549e00
D3DFORMAT g_depthFormats16[6] = { D3DFMT_D16, D3DFMT_D15S1, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D32, D3DFMT_D24X8 };
// GLOBAL: LEGORACERS2 0x549e18
int g_numDepthFormats16 = 6;
// GLOBAL: LEGORACERS2 0x549e1c
D3DFORMAT g_depthFormats32[6] = { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16, D3DFMT_D15S1 };
// GLOBAL: LEGORACERS2 0x549e34
int g_numDepthFormats32 = 6;

// The destructors of the display's member arrays. They are only run by the compiler's teardown of
// g_display (0x4ab470: index buffers, vertex buffers, vertex buffer objects, then m_counters, the
// reverse of the declaration order), which expands them inline over each array.
inline cD3DPrimitiveBuffer::~cD3DPrimitiveBuffer()
{
	if (m_pAlloc) {
		m_pAlloc->Release();
		m_pAlloc = 0;
	}
	ReleaseDeviceBuffer();
	m_Flags.m_Used = 0;
}

inline cPrimitiveBuffer::~cPrimitiveBuffer()
{
	if (m_ManagedIndices == 1 && m_pVertexIndices) {
		cMemorySystem* manager = cMemorySystem::GetMemorySys();
		manager->FreeMemory(m_pVertexIndices);
		m_pVertexIndices = 0;
	}
}

inline sD3DVertexBuffer::~sD3DVertexBuffer()
{
	Release();
}

inline cD3DVertexBuffer::~cD3DVertexBuffer()
{
	Delete();
}
