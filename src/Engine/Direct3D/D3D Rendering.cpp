#include "Game Code/Load World.h"
#include "Engine/Render/Camera.h" // PLUS
#include "gfx/Vr.h" // PLUS
#include "Engine/Core/Asm Memory.h" // LR2_DEAD_DEBUG_ASM
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Overlay Props.h"
#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "port/touch.h" // PLUS
#include "Engine/Render/Screen Shape.h"
#include "Engine/Render/Particle.h" // cParticle (RenderParticle / RenderParticleSetup)
#include "Engine/Windows/Window Setup.h"
#include "Engine/Render/Texture UV.h"
#include "platform/Platform.h"

#include <math.h>
#include <string.h>
#include <windows.h>


// A float read through its bit pattern, as the original does: ordered compares of non-negative values and
// zero tests (the material Power, particle sizes). Inherent: the original compiles these to integer cmp / test.
#define FLOAT_BITS(p_f) (*(int*) &(p_f))

// Hand-written fill (same macro as in D3D Renderer Setup.cpp): constant size, value replicated into bytes.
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

// Same fill with a global destination named directly in the asm (`mov edi, offset g`), no local.
#ifdef __i386__
#define FILL_MEMORY_GLOBAL(p_dst, p_value, p_size, p_label)                                       \
	{                                                                                              \
		__asm mov edx, p_size __asm mov ecx, p_value __asm and ecx, 0xff __asm mov eax, ecx       \
		__asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8 __asm or eax, ecx __asm shl ecx, 8     \
		__asm or eax, ecx __asm mov ecx, edx __asm mov edi, offset p_dst __asm shr ecx, 2         \
		__asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes: __asm mov ecx, edx      \
		__asm and ecx, 3 __asm je p_label##_done __asm rep stosb __asm p_label##_done:             \
	}
#else // PORT: x86_64
#define FILL_MEMORY_GLOBAL(p_dst, p_value, p_size, p_label) { memset(&(p_dst), (p_value), (p_size)); }
#endif

// Hand-written copy: the source pointer lives in a local (which the compiler puts in a dead
// parameter slot), the size is an immediate, dwords first and then the remaining bytes.
#ifdef __i386__
#define COPY_MEMORY(p_dst, p_src, p_size, p_label)                                               \
	{                                                                                              \
		void* copySrc = (p_src);                                                                   \
		__asm mov edx, p_size __asm mov edi, p_dst __asm mov ecx, edx __asm mov esi, copySrc       \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep movsd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep movsb                \
		__asm p_label##_done:                                                                      \
	}
#else // PORT: x86_64
#define COPY_MEMORY(p_dst, p_src, p_size, p_label) { memcpy((p_dst), (p_src), (p_size)); }
#endif

// As COPY_MEMORY, but the destination is also kept in a local.
#ifdef __i386__
#define COPY_MEMORY2(p_dst, p_src, p_size, p_label)                                              \
	{                                                                                              \
		void* copySrc = (p_src);                                                                   \
		void* copyDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov edi, copyDst __asm mov ecx, edx __asm mov esi, copySrc     \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep movsd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep movsb                \
		__asm p_label##_done:                                                                      \
	}
#else // PORT: x86_64
#define COPY_MEMORY2(p_dst, p_src, p_size, p_label) { memcpy((p_dst), (p_src), (p_size)); }
#endif

// As COPY_MEMORY2 with a global as the source.
#ifdef __i386__
#define COPY_GLOBAL(p_dst, p_src, p_size, p_label)                                                \
	{                                                                                              \
		void* copyDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov edi, copyDst __asm mov ecx, edx __asm mov esi, offset p_src \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep movsd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep movsb                \
		__asm p_label##_done:                                                                      \
	}
#else // PORT: x86_64
#define COPY_GLOBAL(p_dst, p_src, p_size, p_label) { memcpy((p_dst), &(p_src), (p_size)); }
#endif

// Stores one matrix element. The by-value parameter keeps the copy on the FPU. Name UNSURE.
inline void SetMatrixElement(float* p_dst, float p_value)
{
	*p_dst = p_value;
}


// The matrices are D3DMATRIX structs: a struct global of 8 bytes or more is 8-aligned, which starts this
// unit's .data at 0x54add0 (a float array would start 4 bytes earlier).
// GLOBAL: LEGORACERS2 0x54add0
D3DMATRIX g_flipYMatrix = {1.0f, 0, 0, 0, 0, -1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f}; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x54ae10
D3DTRANSFORMSTATETYPE g_textureTransformStates[8] = {D3DTS_TEXTURE0, D3DTS_TEXTURE1, D3DTS_TEXTURE2, D3DTS_TEXTURE3,
	D3DTS_TEXTURE4, D3DTS_TEXTURE5, D3DTS_TEXTURE6, D3DTS_TEXTURE7}; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x54ae30
D3DMATRIX g_envTexMatrixQuarter = {0.25f, 0, 0, 0, 0, 0.25f, 0, 0, 0, 0, 1.0f, 0, 0.5f, 0.5f, 0, 1.0f}; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x54ae70
D3DMATRIX g_envTexMatrix = {0.5f, 0, 0, 0, 0, 0.5f, 0, 0, 0, 0, 1.0f, 0, 0.5f, 0.5f, 0, 1.0f}; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x536bac
const int g_d3dPrimitiveTypes[6] = {4, 5, 6, 2, 3, 1}; // D3DPRIMITIVETYPE per our primitive type. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x536bc4
const float g_screenScaleBase = 400.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x536bc8
const float g_shadowNearScale = 10.0f; // UNSURE-NAME

// original: the eight globals below have explicit zero initialisers; VC6 puts such variables at the
// end of the unit's .bss in declaration order, matching the original's 0x67bd58-0x67bd74 run (the
// end compares of RenderPolygon's vertex loops name 0x67bd58).
// The first of the run, 0x67bd54, is D3D Renderer Setup.h's variable (RenderPolygon's projectedVerts[3] ends there).

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd58
HRESULT g_clearResult = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd5c
DWORD g_lastStatsTime = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd60
float g_normalColourAngle = 0; // UpdateBumpMapVertices normal-colour rotation angle

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd64
float g_textureScrollAngle = 0; // UpdateBumpMapVertices texture-scroll rotation angle

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd68
gfx::Surface* g_savedRenderTarget = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd6c
D3DVIEWPORT8* g_savedViewport = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd70
eRenderPipeline g_renderPipeline = tGenericRendering; // last SetRenderPipeline mode

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bd74
int g_stencilRef = 0; // stencil reference of SetRenderPipeline modes 11 / 12

// Second part of the Direct3D renderer, 0x4dc570 - 0x4e1930: render-state helpers, the matrix
// stack, projection setup and the sprite vertex batch. Starts with the maths.h thunk (0x4dc570)
// and initialiser (0x4dc580), which are not annotated. Functions of more than 600 bytes are left
// as stubs elsewhere. Names are guesses.

// FUNCTION: LEGORACERS2 0x4dc590
void cDisplay::SetLinearFiltering(int p_linear)
{
	unsigned int i;
	if (p_linear == 1) {
		for (i = 0; i < 8; i++) {
			if ((m_pCurAdapter->m_Caps.TextureFilterCaps & D3DPTFILTERCAPS_MAGFLINEAR) != 0) {
				SetTextureStageState(i, D3DTSS_MAGFILTER, 2);
			}
			if ((m_pCurAdapter->m_Caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFLINEAR) != 0) {
				SetTextureStageState(i, D3DTSS_MINFILTER, 2);
			}
		}
	}
	else {
		for (i = 0; i < 8; i++) {
			if ((m_pCurAdapter->m_Caps.TextureFilterCaps & D3DPTFILTERCAPS_MAGFPOINT) != 0) {
				SetTextureStageState(i, D3DTSS_MAGFILTER, 1);
			}
			if ((m_pCurAdapter->m_Caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFPOINT) != 0) {
				SetTextureStageState(i, D3DTSS_MINFILTER, 1);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4dc6e0
void cDisplay::SetFog(int p_value)
{
	if (p_value == 1) {
		SetRenderState(D3DRS_FOGENABLE, 1);
	}
	else {
		SetRenderState(D3DRS_FOGENABLE, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4dc740
void cDisplay::SetFogColour(sColour3 p_colour)
{
	SetRenderState(D3DRS_FOGCOLOR, (p_colour.m_R << 8 | p_colour.m_G) << 8 | p_colour.m_B);
}

// FUNCTION: LEGORACERS2 0x4dc790
void cDisplay::SetFogRange(int p_start, int p_end)
{
	SetRenderState(D3DRS_FOGSTART, p_start);
	SetRenderState(D3DRS_FOGEND, p_end);
}

// FUNCTION: LEGORACERS2 0x4dc7f0
void cDisplay::SetZBuffer(int p_value)
{
	if (p_value == 1) {
		SetRenderState(D3DRS_ZENABLE, 1);
		SetRenderState(D3DRS_ZWRITEENABLE, 1);
		SetRenderState(D3DRS_ZFUNC, 4);
	}
	else {
		SetRenderState(D3DRS_ZENABLE, 0);
		SetRenderState(D3DRS_ZWRITEENABLE, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4dc8c0
void cDisplay::SetZBufferBias(unsigned int p_value)
{
	if (p_value > 0x10) {
		p_value = 0x10;
	}
	SetRenderState((D3DRENDERSTATETYPE) 0x2f, p_value);
}

// FUNCTION: LEGORACERS2 0x4dc900
void cDisplay::SetZBufferWriteOnly()
{
	SetRenderState(D3DRS_ZWRITEENABLE, 1);
	SetRenderState(D3DRS_ZFUNC, 8);
}

// FUNCTION: LEGORACERS2 0x4dc960
void cDisplay::SetSkyBoxClearsZBuffer(int p_value)
{
	if (p_value) {
		m_SkyBoxClearsZBuffer++;
	}
	else {
		m_SkyBoxClearsZBuffer--;
	}
}

// FUNCTION: LEGORACERS2 0x4dc990
int cDisplay::SkyBoxClearsZBuffer()
{
	if (m_FillMode != D3DFILL_SOLID) {
		return 0;
	}
	return m_SkyBoxClearsZBuffer > 0;
}

// Vertex of a primitive (the original reaches the vertices through an inline accessor: these sites exhaust the
// nested inline share of cPolygon's constructor, so its vertex array is built by the vector constructor iterator).
static inline sPrimVertex& PrimVertex(cPolygon& p_prim, int p_index)
{
	return p_prim.m_Vertices[p_index];
}

// FUNCTION: LEGORACERS2 0x4dc9b0
int cDisplay::EraseBackSurface(int p_flags)
{
	if (p_flags & 8) {
		gfx::Surface* target;
		// Clear by drawing a black screen-space quad over the whole render target.
		cPolygon prim;
		D3DSURFACE_DESC desc;
		gfx::GetDevice()->GetRenderTarget(&target);
		gfx::GetDevice()->GetSurfaceDesc(target, &desc);
		SetRenderPipeline(tPolygonRendering);
		SetZBuffer(0);
		SetRenderState(D3DRS_ZWRITEENABLE, ((unsigned int) p_flags >> 1) & 1);
		if ((p_flags & 4) && m_StencilBufferPresent == 1) {
			SetRenderState(D3DRS_STENCILENABLE, 1);
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_ZERO);
		}
		else {
			SetRenderState(D3DRS_STENCILENABLE, 0);
		}
		float z = m_Transforms.m_Far;
		PrimVertex(prim, 0).m_Z = z;
		PrimVertex(prim, 1).m_Z = z;
		PrimVertex(prim, 2).m_Z = z;
		PrimVertex(prim, 3).m_Z = z;
		float size[2];
		size[0] = (float) (int) desc.Width;
		size[1] = (float) (int) desc.Height;
		PrimVertex(prim, 0).m_Colour = 0xff000000;
		PrimVertex(prim, 1).m_Colour = 0xff000000;
		PrimVertex(prim, 2).m_Colour = 0xff000000;
		PrimVertex(prim, 3).m_Colour = 0xff000000;
		prim.m_Type = tPrimScreenQuad;
		PrimVertex(prim, 1).m_X = size[0];
		PrimVertex(prim, 3).m_X = size[0];
		PrimVertex(prim, 2).m_Y = size[1];
		PrimVertex(prim, 3).m_Y = size[1];
		prim.m_Blend = tNotTransparent;
		PrimVertex(prim, 0).m_X = 0.0f;
		PrimVertex(prim, 2).m_X = 0.0f;
		PrimVertex(prim, 0).m_Y = 0.0f;
		PrimVertex(prim, 1).m_Y = 0.0f;
		prim.m_Texture = -1;
		PrimVertex(prim, 0).m_U = 0.0f;
		PrimVertex(prim, 1).m_U = 0.0f;
		PrimVertex(prim, 2).m_U = 0.0f;
		PrimVertex(prim, 3).m_U = 0.0f;
		PrimVertex(prim, 0).m_V = 0.0f;
		PrimVertex(prim, 1).m_V = 0.0f;
		PrimVertex(prim, 2).m_V = 0.0f;
		PrimVertex(prim, 3).m_V = 0.0f;
		RenderPolygon(prim);
		SetZBuffer(1);
		SetRenderPipeline(tUndoPolygonRendering);
	}
	else {
		DWORD flags = 0;
		if (p_flags & 1) {
			flags = D3DCLEAR_TARGET;
		}
		if (p_flags & 2) {
			flags |= D3DCLEAR_ZBUFFER;
		}
		if ((p_flags & 4) && m_StencilBufferPresent == 1) {
			flags |= D3DCLEAR_STENCIL;
		}
		if (flags) {
			SetCurrentViewport(m_FullScreenViewport);
			int b = FloatToInt(m_Material.Ambient.b * 255.0f);
			int g = FloatToInt(m_Material.Ambient.g * 255.0f);
			int r = FloatToInt(m_Material.Ambient.r * 255.0f);
			int a = FloatToInt(m_Material.Ambient.a * 255.0f);
			g_clearResult = gfx::GetDevice()->Clear(flags, ((a << 8 | r) << 8 | g) << 8 | b, 1.0f, 0);
			if (g_clearResult != 0) {
				return 0;
			}
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4dccc0
void cDisplay::SetTransparency(eTransparencyType p_mode)
{
	if (m_TransparencyOverride == 1) {
		p_mode = m_OverrideTransparency;
	}
	if (p_mode == tNotTransparent) {
		SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
		SetRenderState(D3DRS_ALPHATESTENABLE, 1);
		SetRenderState(D3DRS_ZWRITEENABLE, 1);
		return;
	}
	switch (p_mode) {
	case tAdditiveAlpha:
	case tAdditiveAlphaOptimised:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	case tSaturativeAlpha:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case tAdditiveColour:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
		break;
	case tSaturativeColour:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case tSubtractiveColour:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
		break;
	case tSubtractiveAlpha:
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	}
	SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
	SetRenderState(D3DRS_ALPHATESTENABLE, 0);
	SetRenderState(D3DRS_ZWRITEENABLE, 0);
}

// FUNCTION: LEGORACERS2 0x4dcf30
void cDisplay::SetGroupMaterial(cRenderGroup& p_group)
{
	cMaterial* material = GetMaterial(p_group.Material);
	if (m_MapTransformsSet == 1) {
		sMatrixSlot* slot = m_MapTransforms;
		for (int i = 0; i < 9; i++, slot++) {
			slot->m_Valid = 0;
		}
		m_MapTransformsSet = 0;
	}
	if (material->m_pCallback != 0) {
		material->m_pCallback(material, tMaterialCallbackDraw);
	}
	material->CopyToD3DMaterial(&m_DrawMaterial);
	if (m_MaterialColourOverride == 1) {
		m_DrawMaterial.Power = 0.0f;
		m_DrawMaterial.Ambient = m_OverrideColour;
		m_DrawMaterial.Diffuse = m_OverrideColour;
		m_DrawMaterial.Emissive = m_OverrideColour;
		SetRenderState((D3DRENDERSTATETYPE) 0x94, 0);
		SetRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
	}
	gfx::GetDevice()->SetMaterial(&m_DrawMaterial);
	int value;
	if (FLOAT_BITS(m_DrawMaterial.Power) == 0) {
		value = 0;
	}
	else {
		value = m_SpecularEnabled;
	}
	SetRenderState((D3DRENDERSTATETYPE) 0x1d, value);
	SetTransparency(material->m_TransparencyType);
}

// FUNCTION: LEGORACERS2 0x4dd0b0
void cDisplay::ApplyMaterial(int p_index)
{
	cMaterial* material = GetMaterial(p_index);
	material->CopyToD3DMaterial(&m_DrawMaterial);
	gfx::GetDevice()->SetMaterial(&m_DrawMaterial);
	int value;
	if (FLOAT_BITS(m_DrawMaterial.Power) == 0) {
		value = 0;
	}
	else {
		value = m_SpecularEnabled;
	}
	SetRenderState((D3DRENDERSTATETYPE) 0x1d, value);
	SetTransparency(material->m_TransparencyType);
}

// FUNCTION: LEGORACERS2 0x4dd130
int cDisplay::BeginRendering()
{
	if (m_ResourcesLoaded != 0) {
		cApplication* app = cApplication::GetApp();
		// PORT: the original also asked for the focus (GetActiveWindow); a window without it would show nothing.
		if (app->RenderInBackground() != 0 || Platform::WindowVisible()) {
			HRESULT result = gfx::GetDevice()->TestCooperativeLevel();
			if (result != D3DERR_DEVICELOST) {
				if (result == D3DERR_DEVICENOTRESET) {
					ReleaseDeviceResources();
					if (gfx::GetDevice()->Reset(&m_PresentParams) == 0) {
						UploadLights();
						CreateVertexBuffers();
						RestoreDeviceResources();
					}
					gfx::GetDevice()->TestCooperativeLevel();
					ResetStates();
				}
				if (gfx::GetDevice()->BeginScene() == 0) {
					int value;
					if (DetailLevel <= 3 && UsingHardwareTransformation() != 1) {
						value = 0;
					}
					else {
						value = 1;
					}
					m_SpecularEnabled = value;
					SetUntexturedStages();
					return 1;
				}
			}
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4dd230
void cDisplay::FinishRendering()
{
	gfx::GetDevice()->EndScene();
}

// The destructor of m_counters: empty, the linker shares it with the other empty functions (0x479030).
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cDisplayCounters::~cDisplayCounters()
{
}

// FUNCTION: LEGORACERS2 0x4dd240
void cDisplayCounters::UpdateStats(sDisplayStats* p_out)
{
	// static local at 0x67bc78 (not a reccmp GLOBAL: D8); only this function uses the record. UNSURE-NAME
	static sDisplayStats stats;
	DWORD now = Platform::Milliseconds();
	if (g_lastStatsTime == 0) {
		FILL_MEMORY_GLOBAL(stats, 0, 0x18, fill)
	}
	if (now - g_lastStatsTime > 1000) {
		if (g_lastStatsTime != 0) {
			stats.m_Rates[0] = (float) (m_Frames - m_LastFrames);
			float count = (float) (m_Primitives - m_LastPrimitives);
			stats.m_Rates[1] = count;
			if (stats.m_Rates[0] > 0.0f) {
				count /= stats.m_Rates[0];
			}
			stats.m_Rates[2] = count;
			unsigned int sum = 0;
			for (int i = 0; i < 8; i++) {
				sum += m_StageCounts[i].m_Count - m_LastStageCounts[i].m_Count;
			}
			if (stats.m_Rates[0] > 0.0f) {
				stats.m_Rates[3] = sum / stats.m_Rates[0];
			}
			else {
				stats.m_Rates[3] = sum;
			}
			if (stats.m_Rates[0] > 0.0f) {
				stats.m_Rates[5] = (unsigned int) (m_TextureLoads.m_Count - m_LastTextureLoads.m_Count) / stats.m_Rates[0];
			}
			else {
				stats.m_Rates[5] = (unsigned int) (m_TextureLoads.m_Count - m_LastTextureLoads.m_Count);
			}
		}
		m_LastPrimitives = m_Primitives;
		m_LastFrames = m_Frames;
		COPY_MEMORY2(m_LastStateCounts, m_StateCounts, 0x560, copy1)
		COPY_MEMORY2(m_LastStageCounts, m_StageCounts, 0x40, copy2)
		COPY_MEMORY2(&m_LastTextureLoads, &m_TextureLoads, 8, copy3)
		g_lastStatsTime = now;
	}
	*p_out = stats;
}

// Applies the draw call's render-state overrides. Must stay an inline helper.
inline void cDisplay::SetDrawFlags(sRenderEffects effects)
{
	if (effects.NoClipping) {
		SetRenderState(D3DRS_CLIPPING, 0);
	}
	if (*(unsigned short*) &effects & 0xfeff) { // any override but no-clipping, as one word
		if (effects.NoCulling) {
			SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		}
		if (effects.NoLighting) {
			SetRenderState(D3DRS_LIGHTING, 0);
		}
		if (effects.NoZTesting) {
			SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		}
		if (effects.NoZWriting) {
			SetRenderState(D3DRS_ZWRITEENABLE, 0);
		}
		if (effects.ZBiased) {
			SetRenderState(D3DRS_ZBIAS, 2);
		}
		if (effects.VertexColour) {
			SetRenderState((D3DRENDERSTATETYPE) 0x94, 1);
			SetRenderState((D3DRENDERSTATETYPE) 0x8d, 1);
		}
	}
}

// The vertex buffer's stream source: Direct3D buffer, base vertex index, stride and FVF.
// FUNCTION: LEGORACERS2 0x4dd8d0
inline void cD3DVertexBuffer::GetStreamInfo(sSurfaceInfo* p_out)
{
	p_out->m_VertexBuffer = (intptr_t) m_pEntry->m_pBuffer; // PORT
	p_out->m_BaseVertexIndex = m_EntryFirst;
	p_out->m_Stride = GetVertexSize();
	p_out->m_Fvf = m_pEntry->m_Fvf;
}

// Binds a draw call's vertex stream (cached buffer and shader) and its index buffer; shared by
// both draw virtuals (0x4dd460, 0x4dd900).
inline void cDisplay::SetGeometry(cD3DVertexBuffer* p_source, cPrimitiveBuffer* p_indices)
{
	sSurfaceInfo info;
	p_source->GetStreamInfo(&info);
	if (m_StreamSource != info.m_VertexBuffer) {
		m_StreamSource = info.m_VertexBuffer;
		gfx::GetDevice()->SetStreamSource(0, (gfx::VertexBuffer*) info.m_VertexBuffer, info.m_Stride);
		if (m_VertexShader != info.m_Fvf) {
			m_VertexShader = info.m_Fvf;
			gfx::GetDevice()->SetVertexShader(info.m_Fvf);
		}
	}
	gfx::GetDevice()->SetIndices((gfx::IndexBuffer*) p_indices->GetHardwareBuffer(), info.m_BaseVertexIndex);
}

// Draws a draw call's indexed primitives with the bound stream and indices (VTable0x4c's two
// identical draws; 0x4dd900 writes its own and keeps the result).
inline HRESULT cDisplay::DrawGroup(cRenderGroup* p_call, cPrimitiveBuffer* p_indices)
{
	return gfx::GetDevice()->DrawIndexedPrimitive((D3DPRIMITIVETYPE) g_d3dPrimitiveTypes[p_indices->m_PrimitiveType], 0, p_call->NumVertices, 0, p_call->NumFaces);
}

// A material's emissive colour and opacity as a byte colour (the wireframe overlay's colour override,
// PS2 SetMaterialColourOverride(cRGBA)).
static inline sColour4 EmissiveColour(cMaterial* p_material)
{
	sColour emissive = p_material->m_Emissive;
	sColour4 colour;
	colour.m_R = FloatToInt(emissive.Red * 255.0f);
	colour.m_G = FloatToInt(emissive.Green * 255.0f);
	colour.m_B = FloatToInt(emissive.Blue * 255.0f);
	float alpha = p_material->m_Transparency;
	colour.m_A = FloatToInt((1.0f - alpha) * 255.0f);
	return colour;
}

// FUNCTION: LEGORACERS2 0x4dd460
void cDisplay::ProcessAndRenderGeometry(cRenderGroup& p_group)
{
	cD3DVertexBuffer* source = (cD3DVertexBuffer*) p_group.pVertexBuffer;
	cPrimitiveBuffer* indices = p_group.pPrimitiveBuffer;
	sRenderEffects flags = p_group.GetEffects();
	m_DrawEffects = *(unsigned short*) &flags;
	SetDrawFlags(flags);
	SetGroupMaterial(p_group);
	SetGeometry(source, indices);
	if (!p_group.GetEffects().NoPolygons) {
		if (p_group.TextureBlends.Effects & 8) {
			UpdateBumpMapVertices(&p_group);
		}
		unsigned int mask = p_group.TextureBlends.Effects;
		sMaterial* material = m_MaterialList.FindMaterial(mask);
		if (material->m_numPasses > 0) {
			sRenderPass* pass = material->m_Passes;
			int count = material->m_numPasses;
			do {
				if (pass->Apply(&p_group.TextureBlends) == 1) {
					DrawGroup(&p_group, indices);
				}
				pass++;
			} while (--count);
		}
	}
	if (p_group.GetEffects().Wireframe) {
		if (p_group.GetEffects().Wireframe) { // UNSURE-FORM: owner-approved re-read, author form not evidenced (7 exact forms)
			// Wireframe overlay in the material's emissive colour.
			cMaterial* material = GetMaterial(p_group.Material);
			SetMaterialColourOverride(EmissiveColour(material));
			SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
			SetGroupMaterial(p_group);
			SetClampedTexture(-1);
			DrawGroup(&p_group, indices);
			RemoveMaterialColourOverride();
			RemoveTransparencyOverride();
			SetRenderState(D3DRS_FILLMODE, m_FillMode);
		}
	}
	if (m_DrawEffects != 0) {
		if (m_DrawEffects & 0x20) {
			SetRenderState(D3DRS_CULLMODE, m_Mirrored != 0 ? D3DCULL_CW : D3DCULL_CCW);
		}
		if (m_DrawEffects & 0x40) {
			SetRenderState(D3DRS_LIGHTING, 1);
		}
		if (m_DrawEffects & 8) {
			SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		}
		if (m_DrawEffects & 0x10) {
			SetRenderState(D3DRS_ZWRITEENABLE, 1);
		}
		if (m_DrawEffects & 1) {
			SetRenderState(D3DRS_ZBIAS, 0);
		}
		if (m_DrawEffects & 0x200) {
			SetRenderState((D3DRENDERSTATETYPE) 0x94, 0);
			SetRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
		}
	}
	SetRenderState(D3DRS_CLIPPING, 1);
}

// FUNCTION: LEGORACERS2 0x4dd900
void cDisplay::ProcessAndRenderGeometryNoSetup(cRenderGroup& p_group)
{
	cD3DVertexBuffer* source = (cD3DVertexBuffer*) p_group.pVertexBuffer;
	cPrimitiveBuffer* indices = p_group.pPrimitiveBuffer;
	SetGeometry(source, indices);
	D3DPRIMITIVETYPE type = (D3DPRIMITIVETYPE) g_d3dPrimitiveTypes[indices->m_PrimitiveType];
	g_clearResult = gfx::GetDevice()->DrawIndexedPrimitive(type, 0, p_group.GetNumVertices(), 0, p_group.GetNumPrims());
}

// FUNCTION: LEGORACERS2 0x4dd9f0
int cDisplay::ProcessPoint(const float* p_in, float* p_out)
{
	m_Transforms.UpdateMatrixProducts();
	if (TransformProjectAndScale(p_in, p_out) > 0.0f && p_out[0] >= 0.0f && p_out[1] >= 0.0f && gpDisplayChars->m_Width > p_out[0] && gpDisplayChars->m_Height > p_out[1]) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4ddad0
void sDisplayTransforms::Multiply(float* p_dst, const float* p_lhs, const float* p_rhs)
{
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			p_dst[i * 4 + j] = p_lhs[i * 4 + 0] * p_rhs[0 + j];
			p_dst[i * 4 + j] += p_lhs[i * 4 + 1] * p_rhs[4 + j];
			p_dst[i * 4 + j] += p_lhs[i * 4 + 2] * p_rhs[8 + j];
			p_dst[i * 4 + j] += p_lhs[i * 4 + 3] * p_rhs[12 + j];
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ddb30
float cDisplay::GetProjectedSize(float p_size, float p_depth)
{
	if (p_depth < m_Transforms.m_Near) {
		p_depth = m_Transforms.m_Near;
	}
	float focal = m_Transforms.m_Matrices[3].m_M[0];
	if (m_Mirrored == 1) {
		focal = -focal;
	}
	return focal / p_depth * p_size;
}

// Hand-written x87 code in the original (ebp frame, three interleaved dot products): transforms
// p_in by the world * view matrix (m_transforms.m_matrices[5]) of the display object, not of this.
// FUNCTION: LEGORACERS2 0x4ddb70
void cDisplay::TransformVector(const float* p_in, float* p_out)
{
#ifdef __i386__
	__asm {
		mov edx, p_in
		mov eax, p_out
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x00]
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x04]
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x08]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x10]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x14]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x18]
		fxch st(2)
		faddp st(5), st
		faddp st(3), st
		faddp st(1), st
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x20]
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x24]
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x28]
		fxch st(2)
		faddp st(5), st
		faddp st(3), st
		faddp st(1), st
		fxch st(2)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x30]
		fxch st(1)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x34]
		fxch st(2)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x38]
		fxch st(1)
		fstp dword ptr [eax]
		fstp dword ptr [eax + 8]
		fstp dword ptr [eax + 4]
	}
#else // PORT: x86_64, the same operations in the same order
	const float* m = g_display.m_Transforms.m_Matrices[5].m_M;
	float x = p_in[0], y = p_in[1], z = p_in[2];
	p_out[0] = ((x * m[0] + y * m[4]) + z * m[8]) + m[12];
	p_out[2] = ((x * m[2] + y * m[6]) + z * m[10]) + m[14];
	p_out[1] = ((x * m[1] + y * m[5]) + z * m[9]) + m[13];
#endif
}


// FUNCTION: LEGORACERS2 0x4ddc00
float cDisplay::TransformAndProject(const Vector* p_pos, float* p_out)
{
	p_out[0] = ((m_Transforms.m_Matrices[6].m_M[8] * p_pos->z) + (m_Transforms.m_Matrices[6].m_M[0] * p_pos->x)) + (m_Transforms.m_Matrices[6].m_M[4] * p_pos->y);
	p_out[1] = ((m_Transforms.m_Matrices[6].m_M[9] * p_pos->z) + (m_Transforms.m_Matrices[6].m_M[1] * p_pos->x)) + (m_Transforms.m_Matrices[6].m_M[5] * p_pos->y);
	p_out[2] = ((m_Transforms.m_Matrices[6].m_M[10] * p_pos->z) + (m_Transforms.m_Matrices[6].m_M[2] * p_pos->x)) + (m_Transforms.m_Matrices[6].m_M[6] * p_pos->y);
	float w = ((m_Transforms.m_Matrices[6].m_M[11] * p_pos->z) + (m_Transforms.m_Matrices[6].m_M[3] * p_pos->x)) + (m_Transforms.m_Matrices[6].m_M[7] * p_pos->y);
	p_out[0] += m_Transforms.m_Matrices[6].m_M[12];
	p_out[1] += m_Transforms.m_Matrices[6].m_M[13];
	p_out[2] += m_Transforms.m_Matrices[6].m_M[14];
	w += m_Transforms.m_Matrices[6].m_M[15];
	if (w > 0.0f) {
		w = 1.0f / w;
		p_out[0] *= w;
		p_out[1] *= w;
		p_out[2] *= w;
	}
	return w;
}

// FUNCTION: LEGORACERS2 0x4ddce0
float cDisplay::TransformProjectAndScale(const float* p_in, float* p_out)
{
	p_out[0] = ((m_Transforms.m_Matrices[7].m_M[8] * p_in[2]) + (m_Transforms.m_Matrices[7].m_M[0] * p_in[0])) + (m_Transforms.m_Matrices[7].m_M[4] * p_in[1]);
	p_out[1] = ((m_Transforms.m_Matrices[7].m_M[9] * p_in[2]) + (m_Transforms.m_Matrices[7].m_M[1] * p_in[0])) + (m_Transforms.m_Matrices[7].m_M[5] * p_in[1]);
	p_out[2] = ((m_Transforms.m_Matrices[7].m_M[10] * p_in[2]) + (m_Transforms.m_Matrices[7].m_M[2] * p_in[0])) + (m_Transforms.m_Matrices[7].m_M[6] * p_in[1]);
	float w = ((m_Transforms.m_Matrices[7].m_M[11] * p_in[2]) + (m_Transforms.m_Matrices[7].m_M[3] * p_in[0])) + (m_Transforms.m_Matrices[7].m_M[7] * p_in[1]);
	p_out[0] += m_Transforms.m_Matrices[7].m_M[12];
	p_out[1] += m_Transforms.m_Matrices[7].m_M[13];
	p_out[2] += m_Transforms.m_Matrices[7].m_M[14];
	w += m_Transforms.m_Matrices[7].m_M[15];
	if (w > 0.0f) {
		w = 1.0f / w;
		p_out[0] *= w;
		p_out[1] *= w;
		p_out[2] *= w;
	}
	return w;
}

// Float sine / cosine: the original multiplies the fresh fsin / fcos result in place (matching_rules X19).
static inline float TrigSin(float p_x)
{
	return (float) sin(p_x);
}

static inline float TrigCos(float p_x)
{
	return (float) cos(p_x);
}

// FUNCTION: LEGORACERS2 0x4dddc0
void BuildRotationMatrix(const Vector* p_angles, float* p_out)
{
	ExtFloat sx = sinf(p_angles->x); // PORT: not rounded, as in the original
	float cx = TrigCos(p_angles->x);
	ExtFloat sy = sinf(p_angles->y); // PORT: not rounded, as in the original
	float cy = TrigCos(p_angles->y);
	float sz = TrigSin(p_angles->z);
	float cz = TrigCos(p_angles->z);
	float sysx = sy * sx;
	float sycx = sy * cx;

	p_out[0] = cz * cy;
	p_out[1] = -(sz * cy);
	p_out[2] = sy;
	p_out[4] = (sysx * cz) + (sz * cx);
	p_out[5] = (cz * cx) - (sysx * sz);
	p_out[6] = (((-(cy * sx)))); // UNSURE-PAREN: macro-like paren layers (x87 pseudo count) keep the store order
	p_out[8] = (sz * sx) - (sycx * cz);
	p_out[9] = (sycx * sz) + (cz * sx);
	float m22 = cy * cx;
	p_out[10] = m22;
	p_out[15] = 1.0f;
	p_out[3] = 0.0f;
	p_out[7] = 0.0f;
	p_out[11] = 0.0f;
	p_out[12] = 0.0f;
	p_out[13] = 0.0f;
	p_out[14] = 0.0f;
}

// FUNCTION: LEGORACERS2 0x4ddeb0
void MultiplyMatrixInPlace(float* p_lhs, const float* p_rhs)
{
	float product[4][4];
	float (*lhs)[4] = (float (*)[4]) p_lhs;
	const float (*rhs)[4] = (const float (*)[4]) p_rhs;
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			product[i][j] = ((lhs[i][0] * rhs[0][j] + lhs[i][1] * rhs[1][j]) + lhs[i][3] * rhs[3][j]) + lhs[i][2] * rhs[2][j]; // PORT: grouped as the original
		}
	}
	COPY_MEMORY(p_lhs, product, 0x40, copy)
}

// FUNCTION: LEGORACERS2 0x4ddf30
void cDisplay::SetWorldMatrix(const Quaternion* p_rot, const Vector* p_pos)
{
	float w = p_rot->R;
	float w2 = w + w;
	float xx = (p_rot->V.x * p_rot->V.x) + (p_rot->V.x * p_rot->V.x);
	float yy = (p_rot->V.y * p_rot->V.y) + (p_rot->V.y * p_rot->V.y);
	float zz = (p_rot->V.z * p_rot->V.z) + (p_rot->V.z * p_rot->V.z);
	float wx = w2 * p_rot->V.x;
	float wy = w2 * p_rot->V.y;
	float wz = w2 * p_rot->V.z;
	float xy = (p_rot->V.x * p_rot->V.y) + (p_rot->V.x * p_rot->V.y);
	float xz = (p_rot->V.z * p_rot->V.x) + (p_rot->V.z * p_rot->V.x);
	float yz = (p_rot->V.z * p_rot->V.y) + (p_rot->V.z * p_rot->V.y);
	m_Transforms.m_Matrices[1].m_M[0] = 1.0f - yy - zz;
	m_Transforms.m_Matrices[1].m_M[4] = xy - wz;
	m_Transforms.m_Matrices[1].m_M[8] = xz + wy;
	m_Transforms.m_Matrices[1].m_M[1] = xy + wz;
	m_Transforms.m_Matrices[1].m_M[5] = 1.0f - xx - zz;
	m_Transforms.m_Matrices[1].m_M[9] = yz - wx;
	m_Transforms.m_Matrices[1].m_M[2] = xz - wy;
	m_Transforms.m_Matrices[1].m_M[6] = yz + wx;
	m_Transforms.m_Matrices[1].m_M[10] = 1.0f - xx - yy;
	m_Transforms.m_Matrices[1].m_M[12] = p_pos->x;
	m_Transforms.m_Matrices[1].m_M[13] = p_pos->y;
	m_Transforms.m_Matrices[1].m_M[14] = p_pos->z;
	m_Transforms.m_Matrices[1].m_M[15] = 1.0f;
	m_Transforms.m_Matrices[1].m_M[11] = 0.0f;
	m_Transforms.m_Matrices[1].m_M[7] = 0.0f;
	m_Transforms.m_Matrices[1].m_M[3] = 0.0f;
	gfx::GetDevice()->SetTransform(D3DTS_WORLD, (D3DMATRIX*) m_Transforms.m_Matrices[1].m_M);
	m_Transforms.m_ProductsValid = 0;
}

// FUNCTION: LEGORACERS2 0x4de080
void cDisplay::SetWorldMatrix(const Matrix* p_rot, const Vector* p_pos)
{
	float* world = m_Transforms.m_Matrices[1].m_M;
	SetMatrixElement(&world[0], p_rot->m[0][0]);
	SetMatrixElement(&world[1], p_rot->m[1][0]);
	SetMatrixElement(&world[2], p_rot->m[2][0]);
	SetMatrixElement(&world[4], p_rot->m[0][1]);
	SetMatrixElement(&world[5], p_rot->m[1][1]);
	SetMatrixElement(&world[6], p_rot->m[2][1]);
	SetMatrixElement(&world[8], p_rot->m[0][2]);
	SetMatrixElement(&world[9], p_rot->m[1][2]);
	SetMatrixElement(&world[10], p_rot->m[2][2]);
	world[12] = p_pos->x;
	world[13] = p_pos->y;
	world[14] = p_pos->z;
	world[11] = 0.0f;
	world[7] = 0.0f;
	world[3] = 0.0f;
	world[15] = 1.0f;
	gfx::GetDevice()->SetTransform(D3DTS_WORLD, (D3DMATRIX*) world);
	m_Transforms.m_ProductsValid = 0;
}

// FUNCTION: LEGORACERS2 0x4de110
void cDisplay::SetNoWorldMatrix()
{
	float* src = m_Transforms.m_Identity;
	float* dst = m_Transforms.m_Matrices[1].m_M;
#ifdef __i386__
	__asm mov ecx, 0x10 __asm mov edi, dst __asm mov esi, src __asm rep movsd
#else // PORT: x86_64, the same operations in the same order
	memcpy(dst, src, 0x10 * 4);
#endif
	gfx::GetDevice()->SetTransform(D3DTS_WORLD, (D3DMATRIX*) m_Transforms.m_Matrices[1].m_M);
	m_Transforms.m_ProductsValid = 0;
}

inline float Cotangent(float p_angle)
{
	ExtFloat c = cosf(p_angle); // PORT: neither is rounded, as in the original
	ExtFloat s = sinf(p_angle);
	return c / s;
}

// FUNCTION: LEGORACERS2 0x4de160
void cDisplay::SetViewMatrix(const Matrix* p_rot, const Vector* p_pos)
{
	Matrix transposed;
	transposed.Transpose(*p_rot);
	Vector position;
	position.x = -p_pos->x;
	position.y = -p_pos->y;
	position.z = -p_pos->z;
	position *= transposed;
	float* view = m_Transforms.m_Matrices[2].m_M;
	SetMatrixElement(&view[0], transposed.m[0][0]);
	SetMatrixElement(&view[1], transposed.m[1][0]);
	SetMatrixElement(&view[2], transposed.m[2][0]);
	SetMatrixElement(&view[4], transposed.m[0][1]);
	SetMatrixElement(&view[5], transposed.m[1][1]);
	SetMatrixElement(&view[6], transposed.m[2][1]);
	SetMatrixElement(&view[8], transposed.m[0][2]);
	SetMatrixElement(&view[9], transposed.m[1][2]);
	SetMatrixElement(&view[10], transposed.m[2][2]);
	view[12] = position.x;
	view[13] = position.y;
	view[14] = position.z;
	view[11] = 0.0f;
	view[7] = 0.0f;
	view[3] = 0.0f;
	view[15] = 1.0f;
	gfx::GetDevice()->SetTransform(D3DTS_VIEW, (D3DMATRIX*) view);
	float* world = m_Transforms.m_Matrices[0].m_M;
	Vector angles(0.0f, 0.0f, 0.0f);
	position = angles; // the world matrix is built at the origin
	SetMatrixElement(&world[0], p_rot->m[0][0]);
	SetMatrixElement(&world[1], p_rot->m[1][0]);
	SetMatrixElement(&world[2], p_rot->m[2][0]);
	SetMatrixElement(&world[4], p_rot->m[0][1]);
	SetMatrixElement(&world[5], p_rot->m[1][1]);
	SetMatrixElement(&world[6], p_rot->m[2][1]);
	SetMatrixElement(&world[8], p_rot->m[0][2]);
	SetMatrixElement(&world[9], p_rot->m[1][2]);
	SetMatrixElement(&world[10], p_rot->m[2][2]);
	world[12] = 0.0f;
	world[13] = 0.0f;
	world[14] = 0.0f;
	world[11] = 0.0f;
	world[7] = 0.0f;
	world[3] = 0.0f;
	world[15] = 1.0f;
	float halfPi = g_pi * 0.5f;
	angles.x = 0.0f;
	angles.y = halfPi;
	angles.z = 0.0f;
	float rotation[16];
	BuildRotationMatrix(&angles, rotation);
	MultiplyMatrixInPlace(world, rotation);
	MultiplyMatrixInPlace(world, (float*) &g_flipYMatrix);
}

// FUNCTION: LEGORACERS2 0x4de2e0
void cDisplay::SetProjectionMatrix(float p_scale, float p_fovX, float p_fovY, float p_near, float p_far, int p_perspective)
{
	float* projection = m_Transforms.m_Matrices[3].m_M;
	FILL_MEMORY(projection, 0, 0x40, fill)
	m_Transforms.m_Near = p_near;
	m_Transforms.m_Far = p_far;
	if (p_perspective != 0) {
		m_Transforms.m_Matrices[3].m_M[11] = 1.0f;
		float depthScale = p_far / (p_far - p_near);
		projection[0] = Cotangent(p_fovX * 0.5f);
		m_Transforms.m_Matrices[3].m_M[5] = Cotangent(p_fovY * 0.5f);
		m_Transforms.m_Matrices[3].m_M[10] = depthScale;
		m_Transforms.m_Matrices[3].m_M[14] = -(p_near * depthScale);
	}
	else {
		float aspect = gpDisplayChars->m_Aspect;
		if (ScreenShape::Get() && !ScreenShape::Tiles((int) m_View.m_Size.m_X)) {
			aspect = 0.75f; // PLUS: a window onto a model has its 4:3 shape
		}
		m_Transforms.m_Matrices[3].m_M[5] = p_scale;
		m_Transforms.m_Matrices[3].m_M[10] = 0.0001f;
		m_Transforms.m_Matrices[3].m_M[15] = 1.0f;
		projection[0] = aspect * p_scale;
	}
	SetRenderState(D3DRS_CULLMODE, m_Mirrored ? 2 : 3);
	float screenWidth = (float) (unsigned int) gpDisplayChars->m_Width;
	if (ScreenShape::Get() > 0 && !ScreenShape::Tiles((int) m_View.m_Size.m_X)) {
		// PLUS: a window onto a model keeps its angles, so what grows it is the screen's height (the full views see more
		// to the sides, which the projection has in it)
		screenWidth = (float) (unsigned int) gpDisplayChars->m_Height * 4.0f / 3.0f;
	}
	m_Transforms.m_ScreenScale = ((screenWidth * 0.0015625f) * g_screenScaleBase) * projection[0];
	if (m_Mirrored == 1) {
		projection[0] = projection[0] * -1.0f;
	}
	gfx::GetDevice()->SetTransform(D3DTS_PROJECTION, (D3DMATRIX*) projection);
}

// FUNCTION: LEGORACERS2 0x4de460
void cDisplay::CreateBumpMapDirections(cRenderGroup& p_group)
{
	LR2_DEAD_DEBUG_ASM();
	// Builds the per-vertex bump map tangent / binormal pairs (p_group.pBumpData) of a triangle
	// list once: per face from the positions and the coordinates of the base texture stage, then
	// summed per vertex and normalised.
	if (SupportsDotProduct3() == 1) {
		return;
	}
	p_group.pVertexBuffer->GetVertexSize();
	int set;
	cTextureBlend* stage = 0;
	for (short i = 0; i < p_group.TextureBlends.NumEffects; i++) {
		if (p_group.TextureBlends.Blends[i].Effect == 0) {
			stage = &p_group.TextureBlends.Blends[i];
			break;
		}
	}
	if (stage != 0) {
		set = stage->CoordIndex & 0xf;
	}
	else {
		set = 0xf;
	}
	cPrimitiveBuffer* indices = p_group.pPrimitiveBuffer;
	cVertexBuffer* source = p_group.pVertexBuffer;
	if (indices->m_PrimitiveType != tTriangleListPrimitive || p_group.pBumpData != 0) {
		return;
	}
	p_group.pBumpData = cMemorySystem::GetMemorySys()->GetMemory(p_group.GetNumVertices() * 0x18, "Bump map vectors");
	float* faces = (float*) cMemorySystem::GetMemorySys()->GetMemoryHigh(p_group.GetNumPrims() * 0x18, "FaceDirections");
	unsigned short* index = indices->m_pVertexIndices;
	Vector t;
	Vector b;
	Vector* tangent = (Vector*) faces;
	Vector* binormal = (Vector*) faces + p_group.NumFaces;
	unsigned int n;
	if (source->Open(0, p_group.GetNumVertices(), 0, 0) == 1) {
		for (n = 0; n < p_group.NumFaces; n++) {
			Vector* p0 = source->GetVector(*index);
			cTextureUV* uv0 = source->GetTextureCoord(*index++, 0);
			Vector* p1 = source->GetVector(*index);
			cTextureUV* uv1 = source->GetTextureCoord(*index++, 0);
			Vector* p2 = source->GetVector(*index);
			cTextureUV* uv2 = source->GetTextureCoord(*index++, 0);
			float e1x = p0->x - p1->x;
			float e1y = p0->y - p1->y;
			float e1z = p0->z - p1->z;
			float du1 = uv0[set].U - uv1[set].U;
			float dv1 = uv0[set].V - uv1[set].V;
			float e2x = p1->x - p2->x;
			float e2y = p1->y - p2->y;
			float e2z = p1->z - p2->z;
			float du2 = uv1[set].U - uv2[set].U;
			float dv2 = uv1[set].V - uv2[set].V;
			t.x = dv2 * e1x - e2x * dv1;
			t.y = dv2 * e1y - e2y * dv1;
			t.z = dv2 * e1z - e2z * dv1;
			b.x = e2x * du1 - du2 * e1x;
			b.y = e2y * du1 - du2 * e1y;
			b.z = e2z * du1 - du2 * e1z;
			float len;
			if ((len = sqrtf(t.DotXYZ(t))) > 0.0001f) { // PORT: grouped as the original
				len = 1.0f / len;
				t.x = len * t.x;
				t.y = len * t.y;
				t.z = len * t.z;
			}
			if ((len = sqrtf(b.DotXYZ(b))) > 0.0001f) { // PORT: grouped as the original
				len = 1.0f / len;
				b.x = len * b.x;
				b.y = len * b.y;
				b.z = len * b.z;
			}
			*tangent++ = t;
			*binormal++ = b;
		}
		p_group.pVertexBuffer->Close(0);
	}
	tangent = (Vector*) faces;
	binormal = (Vector*) faces + p_group.NumFaces;
	Vector* out = (Vector*) p_group.pBumpData;
	for (n = 0; n < p_group.NumVertices; n++) {
		t = Vector(0.0f, 0.0f, 0.0f);
		b = Vector(0.0f, 0.0f, 0.0f);
		unsigned short* faceIndex = indices->m_pVertexIndices;
		for (unsigned int f = 0; f < p_group.NumFaces; f++) {
			for (int corner = 3; corner != 0; corner--) {
				if (*faceIndex++ == n) {
					t.x += tangent[f].x;
					t.y += tangent[f].y;
					t.z += tangent[f].z;
					b.x += binormal[f].x;
					b.y += binormal[f].y;
					b.z += binormal[f].z;
				}
			}
		}
		float len;
		if ((len = sqrtf(t.DotXYZ(t))) > 0.0001f) { // PORT: grouped as the original
			len = 1.0f / len;
			t.x = len * t.x;
			t.y = len * t.y;
			t.z = len * t.z;
		}
		if ((len = sqrtf(b.DotXYZ(b))) > 0.0001f) { // PORT: grouped as the original
			len = 1.0f / len;
			b.x = len * b.x;
			b.y = len * b.y;
			b.z = len * b.z;
		}
		*out++ = t;
		*out++ = b;
	}
	cMemorySystem::GetMemorySys()->FreeMemory(faces);
}

// Texture coordinates copied as one block.
// FUNCTION: LEGORACERS2 0x4de990
void cDisplay::UpdateBumpMapVertices(cRenderGroup* p_call)
{
	if (SupportsDotProduct3() == 1) {
		// Colour each vertex by its normal turned by a slowly rotating frame (normal map light).
		cVertexBuffer* source = p_call->pVertexBuffer;
		// Alpha is never set: the colour keeps whatever byte the local's stack slot holds.
		cBGRA colour;
		int count = source->GetNumVertices();
		Matrix world;
		world.SetColumn(0, m_Transforms.m_Matrices[1].m_M[0], m_Transforms.m_Matrices[1].m_M[1], m_Transforms.m_Matrices[1].m_M[2]);
		world.SetColumn(1, m_Transforms.m_Matrices[1].m_M[4], m_Transforms.m_Matrices[1].m_M[5], m_Transforms.m_Matrices[1].m_M[6]);
		world.SetColumn(2, m_Transforms.m_Matrices[1].m_M[8], m_Transforms.m_Matrices[1].m_M[9], m_Transforms.m_Matrices[1].m_M[10]);
		Vector dir;
		dir.x = (float) sin(g_normalColourAngle);
		dir.y = 1.0f;
		dir.z = (float) cos(g_normalColourAngle);
		dir.Normalise();
		g_normalColourAngle += 0.02f;
		Vector n;
		Matrix m;
		{
			Matrix rot;
			rot.CreateReorientationMatrix(Vector(0.0f, 1.0f, 0.0f), dir);
			m.GetMatMul(rot, world);
		}
		source->SetDirectAccess(1);
		if (source->Open(0, count, 0, 0) == 1) {
			source->SetVertex(0);
			for (; count > 0; count--) {
				n = *source->GetNormal();
				n *= m;
				colour.Red = FloatToInt(n.x * 127.0f + 128.0f);
				colour.Green = FloatToInt(n.z * 127.0f + 128.0f);
				colour.Blue = FloatToInt(n.y * 127.0f + 128.0f);
				source->SetColour(colour);
				source->SetNextVertex();
			}
			source->Close(1);
		}
		source->SetDirectAccess(0);
	}
	else {
		// Scroll the texture coordinates of the stage of kind 3 along a slowly rotating direction,
		// projected on the two per-vertex vectors in pBumpData.
		Vector* vectors = (Vector*) p_call->pBumpData; // per vertex: tangent, binormal (0x4de460 writes them)
		cTextureBlends* tex = &p_call->TextureBlends;
		cTextureBlend* stage = tex->FindEffect(0);
		int baseSet;
		if (stage != 0) {
			baseSet = stage->CoordIndex & 0xf;
		}
		else {
			baseSet = 0xf;
		}
		int set;
		stage = tex->FindBlend(3);
		if (stage != 0) {
			set = stage->CoordIndex & 0xf;
		}
		else {
			set = 0xf;
		}
		cVertexBuffer* source = p_call->pVertexBuffer;
		Matrix world;
		world.SetColumn(0, m_Transforms.m_Matrices[1].m_M[0], m_Transforms.m_Matrices[1].m_M[4], m_Transforms.m_Matrices[1].m_M[8]);
		world.SetColumn(1, m_Transforms.m_Matrices[1].m_M[1], m_Transforms.m_Matrices[1].m_M[5], m_Transforms.m_Matrices[1].m_M[9]);
		world.SetColumn(2, m_Transforms.m_Matrices[1].m_M[2], m_Transforms.m_Matrices[1].m_M[6], m_Transforms.m_Matrices[1].m_M[10]);
		if (baseSet == 0xf || set == 0xf || vectors == 0) {
			return;
		}
		stage = p_call->TextureBlends.FindEffect(3);
		int index;
		if (stage != 0) {
			index = stage->TextureIndex;
		}
		else {
			index = -1;
		}
		cTexture* texture = &m_Textures[m_TextureRedirection[index]];
		float scaleU = 1.0f / (float) texture->Width;
		float scaleV = 1.0f / (float) texture->Height;
		cTextureUV uv;
		Vector dir;
		dir.x = (float) sin(g_textureScrollAngle);
		dir.y = 1.0f;
		dir.z = (float) cos(g_textureScrollAngle);
		dir.Normalise();
		g_textureScrollAngle += 0.002f;
		dir *= world;
		if (source->Open(0, p_call->GetNumVertices(), 0, 0) == 1) {
			source->SetVertex(0);
			for (unsigned int v = 0; v < p_call->NumVertices; v++) {
				float s = dir.Dot(*vectors++);
				float t = dir.Dot(*vectors++);
				uv = *source->GetTextureCoord(baseSet);
				float du = s * scaleU;
				float dv = t * scaleV;
				uv.U += du;
				uv.V += dv;
				source->SetTextureCoord(set, uv);
				source->SetNextVertex();
			}
			p_call->pVertexBuffer->Close(1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4dede0
cTextureBlend* cTextureBlends::FindEffect(int p_id)
{
	for (short i = 0; i < NumEffects; i++) {
		if (Blends[i].Effect == p_id) {
			return &Blends[i];
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4dee20
void cDisplay::SetStencilBuffer(int p_value)
{
	if (p_value == 1 && m_StencilBufferPresent == 1) {
		SetRenderState((D3DRENDERSTATETYPE) 0x34, 1);
	}
	else {
		SetRenderState((D3DRENDERSTATETYPE) 0x34, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4dee90
void cDisplay::SetStencilWrites(int)
{
	if (m_StencilBufferPresent == 1) {
		SetStencilWriteOp(0, 0, 0);
		SetStencilWriteOp(1, 0, 0);
		SetStencilWriteOp(2, 0, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4deed0
void cDisplay::SetStencilTestOp(unsigned int p_func)
{
	if (m_StencilBufferPresent == 1) {
		switch (p_func) {
		case tStencilTestNever:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NEVER);
			break;
		case tStencilTestLess:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_LESS);
			break;
		case tStencilTestEqual:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			break;
		case tStencilTestLessEqual:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_LESSEQUAL);
			break;
		case tStencilTestGreater:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_GREATER);
			break;
		case tStencilTestNotEqual:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
			break;
		case tStencilTestGreaterEqual:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_GREATEREQUAL);
			break;
		case tStencilTestAlways:
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4deff0
void cDisplay::SetStencilWriteOp(int p_which, unsigned int p_op, int p_ref)
{
	if (m_StencilBufferPresent == 1) {
		// original: listing 0x4df029 reloads p_which because the switch has no default case and VC6
		// coalesces unassigned `state` with the switch temporary (rule LS7, inventory verdict original).
		int state;
		switch (p_which) {
		case tStencilFail:
			state = D3DRS_STENCILFAIL;
			break;
		case tStencilZFail:
			state = D3DRS_STENCILZFAIL;
			break;
		case tStencilPass:
			state = D3DRS_STENCILPASS;
			break;
		}
		switch (p_op) {
		case tStencilWriteKeep:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_KEEP);
			break;
		case tStencilWriteZero:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_ZERO);
			break;
		case tStencilWriteReplace:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_REPLACE);
			SetRenderState(D3DRS_STENCILREF, p_ref);
			break;
		case tStencilWriteIncrementClamp:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_INCRSAT);
			break;
		case tStencilWriteDecrementClamp:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_DECRSAT);
			break;
		case tStencilWriteInvert:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_INVERT);
			break;
		case tStencilWriteIncrement:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_INCR);
			break;
		case tStencilWriteDecrement:
			SetRenderState((D3DRENDERSTATETYPE) state, D3DSTENCILOP_DECR);
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4df190
void cDisplay::SetMaterialColourOverride(sColour4 p_colour)
{
	m_MaterialColourOverride = 1;
	m_OverrideColour.r = (int) p_colour.m_R * 0.003921569f; // 1 / 255 (0x5325a0)
	m_OverrideColour.g = (int) p_colour.m_G * 0.003921569f; // 1 / 255 (0x5325a0)
	m_OverrideColour.b = (int) p_colour.m_B * 0.003921569f; // 1 / 255 (0x5325a0)
	m_OverrideColour.a = (int) p_colour.m_A * 0.003921569f; // 1 / 255 (0x5325a0)
}

// FUNCTION: LEGORACERS2 0x4df220
void cDisplay::RemoveMaterialColourOverride()
{
	m_MaterialColourOverride = 0;
}

// FUNCTION: LEGORACERS2 0x4df230
void cDisplay::SetTransparencyOverride(eTransparencyType p_value)
{
	m_TransparencyOverride = 1;
	m_OverrideTransparency = p_value;
}

// FUNCTION: LEGORACERS2 0x4df250
void cDisplay::RemoveTransparencyOverride()
{
	m_TransparencyOverride = 0;
}

// FUNCTION: LEGORACERS2 0x4df260
void cDisplay::RenderOverlay(sOverlayProps* p_sprite, cTextureBlends& p_blends)
{
	// Draws a screen-space quad (rectangle in screen units, optionally rotated about its
	// centre), clipped to its clip rectangle first when it is not fully inside.
	sSpriteVertex vertices[4];
	sOverlayProps clipped;
	// PLUS: VR: a sprite placed in the world is moved and sized first
	Vr::sPlacing placing;
	const int placed = Vr::Wanted() && Vr::Placed(p_sprite, &placing);
	sOverlayProps moved;
	sPoint anchor(0.0f, 0.0f); // in the parts that 2D's positions are
	const int onPanel = placed && placing.m_depth == Vr::c_onPanel;
	if (placed && placing.m_depth == Vr::c_overView) {
		moved = *p_sprite; // the headset stretches it four times about the middle: the height is given back
		for (int i = 0; i < 2; i++) {
			moved.Positions[i].m_Y = 0.5f + (moved.Positions[i].m_Y - 0.5f) * 0.25f;
		}
		moved.ClipWindow[0] = sPoint(-10.0f, -10.0f);
		moved.ClipWindow[1] = sPoint(10.0f, 10.0f);
		p_sprite = &moved;
	}
	if (placed && (placing.m_depth >= 0.0f || onPanel)) {
		moved = *p_sprite;
		// the headset's rays are square; the panel is the picture's shape
		const float wide = onPanel ? placing.m_scale : placing.m_scale * m_View.m_Size.m_X / m_View.m_Size.m_Y;
		sPoint from(placing.m_from[0], placing.m_from[1]);
		sPoint to(placing.m_to[0], placing.m_to[1]);
		if (placing.m_own) {
			from = sPoint((moved.Positions[0].m_X + moved.Positions[1].m_X) * 0.5f,
				(moved.Positions[0].m_Y + moved.Positions[1].m_Y) * 0.5f);
			to = from;
		}
		anchor = to;
		for (int i = 0; i < 2; i++) {
			moved.Positions[i].m_X = to.m_X + (moved.Positions[i].m_X - from.m_X) * wide;
			moved.Positions[i].m_Y = to.m_Y + (moved.Positions[i].m_Y - from.m_Y) * placing.m_scale;
		}
		moved.ClipWindow[0] = sPoint(-10.0f, -10.0f);
		moved.ClipWindow[1] = sPoint(10.0f, 10.0f);
		p_sprite = &moved;
	}
	sOverlayProps* sprite = p_sprite;
	if (sprite->IsClipped()) {
		clipped = *p_sprite;
		if (ClipOverlay(clipped) == 0) {
			return;
		}
		sprite = &clipped;
	}
	eTransparencyType blend = sprite->Transparency;
	if (blend == tAdditiveAlphaOptimised && sprite->Colour.Alpha == 0xff) {
		blend = tNotTransparent;
	}
	SetTransparency(blend);
	SetRenderState(D3DRS_ZWRITEENABLE, 0);
	m_MaterialList.ApplyMaterialPass(&p_blends, 0);
	// PLUS: widescreen. 2D keeps to the 4:3 part of the viewport, except what was placed from the 3D picture (rain, snow,
	// the sun's flare). A sprite of half the screen or more reaches the screen's edges where it reaches the 4:3 part's, so
	// that fades and backgrounds (which are 2 x 2 sprites) fill the screen.
	sPoint viewPos = m_View.m_Pos;
	sPoint viewSize = m_View.m_Size;
	int holdLeft = 0;
	int holdRight = 0;
	if (ScreenShape::Get() && ScreenShape::Tiles((int) m_View.m_Size.m_X) && p_sprite->OverlayCamera != tOverlayCameraWorldView
		&& !(p_sprite->OverlayFlags & tOverlayFlagWholeScreen)) {
		float x = viewPos.m_X;
		float y = viewPos.m_Y;
		float width = viewSize.m_X;
		float height = viewSize.m_Y;
		ScreenShape::Fit(x, y, width, height);
		float marginX = (x - viewPos.m_X) / width;
		float marginY = (y - viewPos.m_Y) / height;
		x += (x - viewPos.m_X) * (float) (placed ? 0 : ScreenShape::Side()); // the race HUD's corners, out to the edges
		viewPos.m_X = x;
		viewPos.m_Y = y;
		viewSize.m_X = width;
		viewSize.m_Y = height;
		if (sprite != &clipped) {
			clipped = *sprite;
			sprite = &clipped;
		}
		if (ScreenShape::HoldEdges() && ScreenShape::Get() > 0 && clipped.Positions[1].m_X - clipped.Positions[0].m_X >= 0.49f) {
			holdLeft = clipped.Positions[0].m_X <= 0.001f;
			holdRight = clipped.Positions[1].m_X >= 0.999f;
		}
		else if (clipped.Positions[1].m_X - clipped.Positions[0].m_X >= 0.49f) {
			if (clipped.Positions[0].m_X <= 0.001f) {
				clipped.Positions[0].m_X -= marginX;
			}
			if (clipped.Positions[1].m_X >= 0.999f) {
				clipped.Positions[1].m_X += marginX;
			}
		}
		if (clipped.Positions[1].m_Y - clipped.Positions[0].m_Y >= 0.49f) {
			if (clipped.Positions[0].m_Y <= 0.001f) {
				clipped.Positions[0].m_Y -= marginY;
			}
			if (clipped.Positions[1].m_Y >= 0.999f) {
				clipped.Positions[1].m_Y += marginY;
			}
		}
	}
	// PLUS: the UI offset brings the race HUD's elements in from the edges they keep to
	if (!placed && (ScreenShape::Side() || ScreenShape::Rise())) {
		float inset = (float) PlusSettings::UiOffset() * 0.01f;
		viewPos.m_X -= (float) ScreenShape::Side() * inset * m_View.m_Size.m_X;
		viewPos.m_Y -= (float) ScreenShape::Rise() * inset * m_View.m_Size.m_Y;
		if (Touch::Shown() == 2 && ScreenShape::Side() == 1 && ScreenShape::Rise() == 1) {
			viewPos.m_X -= m_View.m_Size.m_Y * 0.44f; // the map: beside the pedals on the screen, not under them
		}
	}
	// original: listing 0x4df3db emits cmp dword ptr [esi+0x40], ebx (0) before fld [esi+0x40] (same bit-pattern float test as FLOAT_BITS in 0x4df7d0)
	if (*(int*) &sprite->Angle != 0) {
		float angle = -sprite->Angle;
		float sinA = F32(sinf(angle)); // PORT: rounded, as in the original
		ExtFloat cosA = cosf(angle); // PORT: not rounded, as in the original
		sPoint half = sprite->Positions[1];
		sPoint centre = sprite->Positions[0];
		half -= sprite->Positions[0];
		half *= 0.5f;
		centre.m_X = centre.m_X + half.m_X; centre.m_Y += half.m_Y;
		centre *= viewSize;
		centre += viewPos;
		half *= viewSize;
		float widthCos = half.m_X * cosA;
		float negWidthCos = -widthCos;
		float heightSin = half.m_Y * sinA;
		float negHeightSin = -heightSin;
		vertices[0].m_X = (negWidthCos - negHeightSin) + centre.m_X;
		float heightCos = half.m_Y * cosA;
		float negHeightCos = -heightCos;
		float widthSin = half.m_X * sinA;
		float negWidthSin = -widthSin;
		vertices[0].m_Y = (negWidthSin + negHeightCos) + centre.m_Y;
		vertices[1].m_X = (widthCos - negHeightSin) + centre.m_X;
		vertices[1].m_Y = (widthSin + negHeightCos) + centre.m_Y;
		vertices[2].m_X = (negWidthCos - heightSin) + centre.m_X;
		vertices[2].m_Y = (negWidthSin + heightCos) + centre.m_Y;
		vertices[3].m_X = (widthCos - heightSin) + centre.m_X;
		vertices[3].m_Y = (widthSin + heightCos) + centre.m_Y;
	}
	else {
		float left = sprite->Positions[0].m_X * viewSize.m_X + viewPos.m_X;
		vertices[0].m_X = left;
		float top = sprite->Positions[0].m_Y * viewSize.m_Y + viewPos.m_Y;
		vertices[0].m_Y = top;
		float right = sprite->Positions[1].m_X * viewSize.m_X + viewPos.m_X;
		vertices[1].m_X = right;
		vertices[1].m_Y = top;
		vertices[3].m_X = right;
		vertices[2].m_X = left;
		float bottom = sprite->Positions[1].m_Y * viewSize.m_Y + viewPos.m_Y;
		vertices[2].m_Y = bottom;
		vertices[3].m_Y = bottom;
	}
	vertices[0].m_U = sprite->Texture.Uv[0].U;
	vertices[0].m_V = sprite->Texture.Uv[0].V;
	vertices[1].m_U = sprite->Texture.Uv[1].U;
	vertices[1].m_V = sprite->Texture.Uv[0].V;
	vertices[2].m_U = sprite->Texture.Uv[0].U;
	vertices[2].m_V = sprite->Texture.Uv[1].V;
	vertices[3].m_U = sprite->Texture.Uv[1].U;
	vertices[3].m_V = sprite->Texture.Uv[1].V;
	cBGRA diffuse(sprite->Colour);
	cBGRA specular(0, 0, 0, 0);
	for (int i = 0; i < 4; i++) {
		vertices[i].m_Z = 1.0f;
		vertices[i].m_Rhw = 1.0f;
		vertices[i].m_Diffuse = diffuse;
		vertices[i].m_Specular = specular;
	}
	SetVertexStream(0, sizeof(sSpriteVertex), 0x1c4);
	if (placed && !onPanel) {
		gfx::GetDevice()->SetVrSprites(placing.m_depth < 0.0f ? 5 : 3, placing.m_depth,
			anchor.m_X * viewSize.m_X + viewPos.m_X, anchor.m_Y * viewSize.m_Y + viewPos.m_Y); // PLUS
	}
	g_clearResult = gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sSpriteVertex));
	if (placed && !onPanel) {
		gfx::GetDevice()->SetVrSprites(0); // PLUS
	}

	// PLUS: widescreen. The colours near an edge sprite's outer edge, drawn on to the side of the screen. The loading art
	// fades over its last few texels, so they are taken from just inside those, and the band covers them.
	for (int side = 0; side < 2; side++) { // 0: left, 1: right
		if (!(side ? holdRight : holdLeft)) {
			continue;
		}
		const float inset = 0.012f; // of the sprite's width
		float inner = vertices[side].m_X + (vertices[side ^ 1].m_X - vertices[side].m_X) * inset;
		float outerX = side ? m_View.m_Pos.m_X + m_View.m_Size.m_X : m_View.m_Pos.m_X;
		float u = vertices[side].m_U + (vertices[side ^ 1].m_U - vertices[side].m_U) * inset;
		sSpriteVertex band[4];
		for (int i = 0; i < 4; i++) {
			band[i] = vertices[(i & 2) | side];
			band[i].m_X = (i & 1) == side ? outerX : inner;
			band[i].m_U = u;
		}
		g_clearResult = gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, band, sizeof(sSpriteVertex));
	}
}

// FUNCTION: LEGORACERS2 0x4df6b0
void cDisplay::SetupParticleRendering(int p_a, eTransparencyType p_b, float, float)
{
	FlushParticles();
	SetTransparency(p_b);
	SetClampedTexture(p_a);
}

// FUNCTION: LEGORACERS2 0x4df6e0
void cDisplay::RenderParticleSetup(cParticle& p_particle)
{
	SetupParticleRendering(p_particle.Texture.Page, p_particle.Transparency, p_particle.GetXSize(), p_particle.GetMaxSize());
	RenderParticle(p_particle);
}

// FUNCTION: LEGORACERS2 0x4df720
unsigned char* cDisplay::AllocParticleVertices()
{
	if (m_numParticleVertices + 4 > 0x800) {
		FlushParticles();
	}
	unsigned char* entry = m_pParticleVertices + m_numParticleVertices * 0x20;
	m_numParticleVertices += 4;
	return entry;
}

// FUNCTION: LEGORACERS2 0x4df760
void cDisplay::FlushParticles()
{
	if (m_numParticleVertices != 0) {
		gfx::GetDevice()->UnlockVertexBuffer(m_pParticleVertexBuffer);
		gfx::GetDevice()->SetVrSprites(1); // PLUS
		g_clearResult = gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, m_numParticleVertices, 0, m_numParticleVertices >> 1);
		gfx::GetDevice()->SetVrSprites(0);
		m_numParticleVertices = 0;
		gfx::GetDevice()->LockVertexBuffer(m_pParticleVertexBuffer, 0, 0x10000, &m_pParticleVertices, 0x2800);
	}
}

// FLOAT_BITS through a by-value copy: the original stores each edge sum twice (the edge and a shared
// temporary that is compared), i.e. an inline function's parameter.
static inline int FloatBits(float p_f)
{
	return *(int*) &p_f;
}

// Axis-aligned sprite quad corners (0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right). The by-value
// parameters stay x87 variables in the caller (left, top and right on the FPU, bottom homed): that only happens with
// computed arguments (a named local argument is folded, FR-13) and with this parameter order (bound last to first:
// left, right, top, bottom are loaded in that order in the original). UNSURE: parameter order taken from the code.
static inline void SetQuadCorners(sBatchVertex* p_v, float p_bottom, float p_top, float p_right, float p_left)
{
	p_v[0].m_X = p_left;
	p_v[0].m_Y = p_top;
	p_v[1].m_X = p_right;
	p_v[1].m_Y = p_top;
	p_v[2].m_X = p_left;
	p_v[2].m_Y = p_bottom;
	p_v[3].m_X = p_right;
	p_v[3].m_Y = p_bottom;
}

// Projects a sprite (camera-facing quad) with the world * view * projection matrix
// (m_transforms.m_matrices[7]) and appends it to the sprite vertex batch; rotation by a 256-step sine table
// angle. The two transforms are hand-written x87 code in the original.
// PLUS: VR. A particle's quad faces the head, not the plane of the car's camera, and one behind that camera is drawn
// too: its corners are found in the world and then projected, as the camera's own projection has it (the shader takes
// them back again).
void cDisplay::RenderVrParticle(cParticle& p_particle)
{
	const float* m = m_Transforms.m_Matrices[7].m_M;
	const Vector acrossScreen(m[0], m[4], m[8]), downScreen(m[1], m[5], m[9]), ahead(m[3], m[7], m[11]);
	const float aheadSq = ahead.x * ahead.x + ahead.y * ahead.y + ahead.z * ahead.z;
	// the world's directions that go right and down on the picture, and how many pixels a unit is at distance 1
	auto square = [&](const Vector& p_column, float& p_pixels) {
		const float along = (p_column.x * ahead.x + p_column.y * ahead.y + p_column.z * ahead.z) / aheadSq;
		Vector axis(p_column.x - along * ahead.x, p_column.y - along * ahead.y, p_column.z - along * ahead.z);
		p_pixels = sqrtf(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
		const float inverse = p_pixels > 0.0f ? 1.0f / p_pixels : 0.0f;
		return Vector(axis.x * inverse, axis.y * inverse, axis.z * inverse);
	};
	auto cross = [](const Vector& a, const Vector& b) {
		return Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	};
	auto unit = [](Vector a) {
		const float length = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
		const float inverse = length > 0.000001f ? 1.0f / length : 0.0f;
		return Vector(a.x * inverse, a.y * inverse, a.z * inverse);
	};
	float pixelsX, pixelsY;
	const Vector right = square(acrossScreen, pixelsX), down = square(downScreen, pixelsY);
	const Vector up(-down.x, -down.y, -down.z);
	const Vector& at = p_particle.GetPosition();
	const Vector* eye = gpCurrentCamera->GetPosition();
	Vector from(at.x - eye->x, at.y - eye->y, at.z - eye->z);
	const float distance = sqrtf(from.x * from.x + from.y * from.y + from.z * from.z);
	if (!(distance > 0.2f) || pixelsX <= 0.0f || pixelsY <= 0.0f) {
		return;
	}
	from = unit(from);
	Vector side = unit(cross(up, from));
	const Vector usual = cross(up, unit(ahead));
	if (usual.x * right.x + usual.y * right.y + usual.z * right.z < 0.0f) { // a mirrored race
		side = Vector(-side.x, -side.y, -side.z);
	}
	Vector top = unit(cross(from, cross(up, from)));
	float halfW = p_particle.GetXSize() * m_Transforms.m_ScreenScale / pixelsX;
	float halfH = p_particle.YSize * m_Transforms.m_ScreenScale / pixelsY;
	const float largest = p_particle.GetMaxSize() * m_View.m_HalfSize.m_X * distance / pixelsX;
	if (halfW > largest) {
		halfH *= largest / halfW;
		halfW = largest;
	}
	const float turn = (float) p_particle.Angle * (6.2831853f / 256.0f);
	const float sn = sinf(turn), cs = cosf(turn);
	sBatchVertex* v = (sBatchVertex*) AllocParticleVertices();
	const DWORD colour = *(const DWORD*) &p_particle.Colour;
	for (int i = 0; i < 4; i++) {
		const float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 2) ? 1.0f : -1.0f;
		const float x = sx * cs * halfW - sy * sn * halfH, y = sx * sn * halfW + sy * cs * halfH;
		const float px = at.x + side.x * x - top.x * y, py = at.y + side.y * x - top.y * y, pz = at.z + side.z * x - top.z * y;
		float w = px * m[3] + py * m[7] + pz * m[11] + m[15];
		if (fabsf(w) < 0.05f) {
			w = w < 0.0f ? -0.05f : 0.05f;
		}
		v[i].m_X = (px * m[0] + py * m[4] + pz * m[8] + m[12]) / w;
		v[i].m_Y = (px * m[1] + py * m[5] + pz * m[9] + m[13]) / w;
		v[i].m_Z = (px * m[2] + py * m[6] + pz * m[10] + m[14] + p_particle.ZBias) / w;
		v[i].m_Rhw = 1.0f;
		v[i].m_Colour = colour;
		v[i].m_U = p_particle.Texture.Uv[i & 1].U;
		v[i].m_V = p_particle.Texture.Uv[(i >> 1) & 1].V;
	}
}

// FUNCTION: LEGORACERS2 0x4df7d0
void cDisplay::RenderParticle(cParticle& p_particle)
{
	if (Vr::Wanted()) {
		RenderVrParticle(p_particle); // PLUS
		return;
	}
	float minSize = 0.002f;
	const Vector* pos = &p_particle.GetPosition();
	Vector screen;
	cParticle* particle = &p_particle; // PORT: clang reads the object, not its address, for a reference in __asm
#ifdef __i386__
	__asm {
		mov edx, pos
		mov ecx, particle
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x08]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x18]
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x28]
		fxch st(2)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x38]
		fxch st(2)
		fadd dword ptr [ecx + 0x44]
		fxch st(2)
		faddp st(1), st
		faddp st(1), st
		fstp dword ptr [screen + 8]
	}
#else // PORT: x86_64, the same operations in the same order
	{
		const float* m = g_display.m_Transforms.m_Matrices[7].m_M;
		const float* p = (const float*) pos;
		screen.z = (p[2] * m[10] + particle->ZBias) + ((p[0] * m[2] + m[14]) + p[1] * m[6]);
	}
#endif
	if (FLOAT_BITS(screen.z) < FLOAT_BITS(m_Transforms.m_Near)) {
		return;
	}
	float w;
#ifdef __i386__
	__asm {
		mov edx, pos
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x00]
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x04]
		fld dword ptr [edx]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x0c]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x10]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x14]
		fld dword ptr [edx + 4]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x1c]
		fxch st(2)
		faddp st(5), st
		faddp st(3), st
		faddp st(1), st
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x20]
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x24]
		fld dword ptr [edx + 8]
		fmul dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x2c]
		fxch st(2)
		faddp st(5), st
		faddp st(3), st
		faddp st(1), st
		fxch st(2)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x30]
		fxch st(1)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x34]
		fxch st(2)
		fadd dword ptr [g_display.m_Transforms.m_Matrices + 7 * 0x40 + 0x3c]
		fxch st(1)
		fstp dword ptr [screen + 0]
		fstp w
		fstp dword ptr [screen + 4]
	}
#else // PORT: x86_64, the same operations in the same order
	{
		const float* m = g_display.m_Transforms.m_Matrices[7].m_M;
		const float* p = (const float*) pos;
		screen.x = ((p[0] * m[0] + p[1] * m[4]) + p[2] * m[8]) + m[12];
		w = ((p[0] * m[3] + p[1] * m[7]) + p[2] * m[11]) + m[15];
		screen.y = ((p[0] * m[1] + p[1] * m[5]) + p[2] * m[9]) + m[13];
	}
#endif
	float rw = 1.0f / w;
	float sy = screen.y;
	screen.x *= rw;
	screen.y = sy * rw;
	screen.z *= rw;
	float scale = rw * m_Transforms.m_ScreenScale;
	float sw = p_particle.GetXSize();
	float halfW = sw * scale;
	float sh = p_particle.YSize;
	float halfH = sh * scale;
	if (FLOAT_BITS(halfW) < FLOAT_BITS(minSize)) {
		return;
	}
	float size = p_particle.GetMaxSize();
	float maxW = size * m_View.m_HalfSize.m_X;
	if (ScreenShape::Get() > 0 && ScreenShape::Tiles((int) m_View.m_Size.m_X)) {
		// PLUS: the cap is a part of the 4:3 width
		float x = m_View.m_Pos.m_X;
		float y = m_View.m_Pos.m_Y;
		float width = m_View.m_Size.m_X;
		float height = m_View.m_Size.m_Y;
		ScreenShape::Fit(x, y, width, height);
		maxW = size * (width * 0.5f);
	}
	float t;
	if (FLOAT_BITS(halfW) > FLOAT_BITS(maxW)) {
		float f = maxW / halfW;
		halfW = f * halfW;
		halfH = f * halfH;
	}
	t = halfW + screen.x;
	if (FLOAT_BITS(t) <= FLOAT_BITS(m_View.m_Pos.m_X)) {
		return;
	}
	t = halfH + screen.y;
	if (FLOAT_BITS(t) <= FLOAT_BITS(m_View.m_Pos.m_Y)) {
		return;
	}
	t = screen.x - halfW;
	if (FLOAT_BITS(t) >= FLOAT_BITS(m_View.m_Max.m_X)) {
		return;
	}
	t = screen.y - halfH;
	if (FLOAT_BITS(t) >= FLOAT_BITS(m_View.m_Max.m_Y)) {
		return;
	}
	sBatchVertex* v = (sBatchVertex*) AllocParticleVertices();
	int angle = p_particle.Angle;
	if (angle == 0) {
		SetQuadCorners(v, halfH + screen.y, screen.y - halfH, halfW + screen.x, screen.x - halfW);
	}
	else {
		float sn = SineLookup(angle);
		angle += 0x40;
		if (angle > 0xff) {
			angle -= 0x100;
		}
		float cs = SineLookup(angle);
		float a = cs * halfW;
		float b = sn * halfW;
		float c = cs * halfH;
		float d = sn * halfH;
		v[0].m_X = (d - a) + screen.x;
		v[0].m_Y = (-b - c) + screen.y;
		v[1].m_X = (d + a) + screen.x;
		v[1].m_Y = (b - c) + screen.y;
		v[2].m_X = (-a - d) + screen.x;
		v[2].m_Y = (c - b) + screen.y;
		v[3].m_X = (a - d) + screen.x;
		v[3].m_Y = (c + b) + screen.y;
	}
	float rhw = 1.0f / screen.z;
	DWORD colour = *(const DWORD*) &p_particle.Colour; // the cBGRA is the D3DCOLOR
	// The texture coordinates must be copied as integers.
	FLOAT_BITS(v[0].m_U) = FLOAT_BITS(v[2].m_U) = FLOAT_BITS(p_particle.Texture.Uv[0].U);
	FLOAT_BITS(v[0].m_V) = FLOAT_BITS(v[1].m_V) = FLOAT_BITS(p_particle.Texture.Uv[0].V);
	FLOAT_BITS(v[1].m_U) = FLOAT_BITS(v[3].m_U) = FLOAT_BITS(p_particle.Texture.Uv[1].U);
	FLOAT_BITS(v[2].m_V) = FLOAT_BITS(v[3].m_V) = FLOAT_BITS(p_particle.Texture.Uv[1].V);
	for (sBatchVertex* p = &v[3]; p >= v; p--) {
		p->m_Colour = colour;
		p->m_Z = screen.z;
		p->m_Rhw = rhw;
	}
}

// FUNCTION: LEGORACERS2 0x4dfb20
int cDisplay::DisplayBackSurface()
{
	gfx::GetDevice()->Present();
	for (int i = 0; i < 8; i++) {
		m_StageTextures[i] = 0x12345678;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4dfb60
void cDisplay::SetStageTextureTransform(cTextureBlend* p_ref, int p_stage)
{
	float local[16];
	sMatrixSlot* slot = 0;
	if (m_MapTransformsSet == 1) {
		slot = &m_MapTransforms[p_ref->Effect];
		slot->m_Valid = 1;
	}
	if (p_ref->Effect == tMapTypeSpecular || p_ref->Effect == tMapTypeReflect) {
		if (m_Textures[p_ref->TextureIndex].D3d.m_Cube == 1) {
			if (slot != 0) {
				COPY_MEMORY2(local, m_Transforms.m_Matrices, 0x40, copy1)
				MultiplyMatrixInPlace(local, slot->m_M);
				gfx::GetDevice()->SetTransform(g_textureTransformStates[p_stage], (D3DMATRIX*) local);
				return;
			}
			gfx::GetDevice()->SetTransform(g_textureTransformStates[p_stage], (D3DMATRIX*) m_Transforms.m_Matrices);
			return;
		}
		if (slot != 0) {
			COPY_GLOBAL(local, g_envTexMatrix, 0x40, copy2)
			MultiplyMatrixInPlace(local, slot->m_M);
			gfx::GetDevice()->SetTransform(g_textureTransformStates[p_stage], (D3DMATRIX*) local);
			return;
		}
		gfx::GetDevice()->SetTransform(g_textureTransformStates[p_stage], &g_envTexMatrixQuarter);
	}
	else if (slot != 0) {
		gfx::GetDevice()->SetTransform(g_textureTransformStates[p_stage], (D3DMATRIX*) slot->m_M);
	}
}

// FUNCTION: LEGORACERS2 0x4dfd10
int cDisplay::SetTextureCoordModifier(cTextureBlend* p_ref, int p_flag)
{
	int bits = 0;
	if (p_ref->Effect == tMapTypeSpecular || p_ref->Effect == tMapTypeReflect) {
		if (p_ref->Effect == tMapTypeReflect && m_Textures[p_ref->TextureIndex].D3d.m_Cube == 1) {
			bits = (p_flag == 1) ? 0x10 : 0x30;
		}
		else {
			bits = 0x30;
		}
	}
	p_ref->CoordIndex = (p_ref->CoordIndex & 0xf) | bits;
	return bits;
}

// FUNCTION: LEGORACERS2 0x4dfd80
void cDisplay::SetRenderTarget(cTexture* p_texture)
{
	gfx::Surface* depth;
	gfx::GetDevice()->GetDepthStencilSurface(&depth);
	cTexture* texture = p_texture;
	if (texture == 0) {
		gfx::GetDevice()->SetRenderTarget(g_savedRenderTarget, depth);
		gfx::GetDevice()->SetViewport(g_savedViewport);
		SetViewRect(g_savedViewport);
		g_savedRenderTarget = 0;
		g_savedViewport = 0;
	}
	else {
		if (g_savedRenderTarget == 0) {
			gfx::GetDevice()->GetRenderTarget(&g_savedRenderTarget);
		}
		if (g_savedViewport == 0) {
			g_savedViewport = &m_Viewports[m_CurrentViewport].m_Viewport;
		}
		gfx::Surface* surface;
		gfx::GetDevice()->GetSurfaceLevel(texture->D3dTextures[1], 0, &surface);
		gfx::GetDevice()->SetRenderTarget(surface, depth);
		D3DVIEWPORT8 viewport;
		viewport.Width = texture->Width;
		viewport.Height = texture->Height;
		viewport.X = 0;
		viewport.Y = 0;
		viewport.MinZ = 0.0f;
		viewport.MaxZ = 1.0f;
		gfx::GetDevice()->SetViewport(&viewport);
		SetViewRect(&viewport);
	}
}

// FUNCTION: LEGORACERS2 0x4dfec0
void cDisplay::SetAmbientColour(float* p_colour)
{
	memcpy(&m_AmbientValues, p_colour, 0x10);
	unsigned char* bgra = (unsigned char*) &m_AmbientColour;
	bgra[2] = (unsigned char) FloatToInt(p_colour[0] * 255.0f);
	bgra[1] = (unsigned char) FloatToInt(p_colour[1] * 255.0f);
	bgra[0] = (unsigned char) FloatToInt(p_colour[2] * 255.0f);
	bgra[3] = (unsigned char) FloatToInt(p_colour[3] * 255.0f);
	SetRenderState((D3DRENDERSTATETYPE) 0x8b, m_AmbientColour);
}

// Empty on PC; the render pass (0x4e2160) calls it before it reads either of the next two values.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cDisplay::FlushTextureFactor()
{
}

// FUNCTION: LEGORACERS2 0x4dff90
int cDisplay::GetTextureFactor()
{
	return m_TextureFactor;
}

// FUNCTION: LEGORACERS2 0x4dffa0
unsigned int cDisplay::GetInverseTextureFactor()
{
	return ~m_TextureFactor & 0xffffff;
}

// FUNCTION: LEGORACERS2 0x4dffb0
void cDisplay::RenderShadowVolume(int p_count)
{
	if (m_StencilBufferPresent == 1) {
		g_clearResult = gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, p_count, 0, p_count >> 1);
		SetRenderState(D3DRS_CULLMODE, (m_Mirrored != 0) + 2);
		if (m_StencilUsedByContours == 0) {
			SetRenderState((D3DRENDERSTATETYPE) 0x37, 8);
		}
		g_clearResult = gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, p_count, 0, p_count >> 1);
		SetRenderState(D3DRS_CULLMODE, m_Mirrored ? 2 : 3);
		if (m_StencilUsedByContours == 0) {
			SetRenderState((D3DRENDERSTATETYPE) 0x37, 7);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e00d0
void cDisplay::RenderShadow()
{
	// With a stencil buffer: shade the whole viewport with translucent white where the stencil
	// value is at least 1 (the shadow volume pass).
	if (m_StencilBufferPresent != 1) {
		return;
	}
	sShadeVertex verts[4];
	float nearZ = m_Transforms.m_Near;
	float z = (1.0f - nearZ * g_shadowNearScale) * m_Transforms.m_Matrices[3].m_M[10];
	cBGRA diffuse(0xff, 0xff, 0xff, 0x30);
	cBGRA specular(0, 0, 0, 0);
	for (int i = 0; i < 4; i++) {
		verts[i].m_Z = z;
		verts[i].m_Rhw = 10.0f;
		verts[i].m_Diffuse = diffuse;
		verts[i].m_Specular = specular;
		verts[i].m_U = 0.0f;
		verts[i].m_V = 0.0f;
	}
	verts[0].m_X = verts[2].m_X = m_View.m_Pos.m_X;
	verts[1].m_X = verts[3].m_X = m_View.m_Size.m_X + m_View.m_Pos.m_X;
	verts[0].m_Y = verts[1].m_Y = m_View.m_Pos.m_Y;
	verts[2].m_Y = verts[3].m_Y = m_View.m_Size.m_Y + m_View.m_Pos.m_Y;
	SetZBuffer(0);
	if (m_StencilUsedByContours == 0) {
		SetRenderState(D3DRS_STENCILREF, 1);
		SetRenderState(D3DRS_STENCILFUNC, D3DCMP_LESSEQUAL);
		SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	}
	SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	SetVertexStream(0, sizeof(sShadeVertex), 0x1c4);
	g_clearResult = gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(sShadeVertex));
	SetZBuffer(1);
}

// FUNCTION: LEGORACERS2 0x4e02d0
void cDisplay::RenderLineList(const void* p_vertices, int p_count)
{
	int shader = m_VertexShader;
	m_StreamSource = 0;
	if (shader != D3DFVF_XYZ) {
		m_VertexShader = D3DFVF_XYZ;
		gfx::GetDevice()->SetVertexShader(D3DFVF_XYZ);
	}
	SetClampedTexture(-1);
	SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
	SetRenderState((D3DRENDERSTATETYPE) 0x89, 0);
	SetZBufferBias(2);
	g_clearResult = gfx::GetDevice()->DrawPrimitiveUP(D3DPT_LINELIST, p_count / 2, p_vertices, 12);
	SetZBufferBias(0);
	SetRenderState((D3DRENDERSTATETYPE) 0x89, 1);
}

// FUNCTION: LEGORACERS2 0x4e03d0
void cDisplay::RenderTriangleList(const void* p_vertices, int p_count)
{
	int shader = m_VertexShader;
	m_StreamSource = 0;
	if (shader != (D3DFVF_XYZ | D3DFVF_NORMAL)) {
		m_VertexShader = D3DFVF_XYZ | D3DFVF_NORMAL;
		gfx::GetDevice()->SetVertexShader(D3DFVF_XYZ | D3DFVF_NORMAL);
	}
	SetClampedTexture(-1);
	cMaterial* material = GetMaterial(0);
	material->CopyToD3DMaterial(&m_DrawMaterial);
	D3DCOLORVALUE zero;
	zero.r = 0.0f;
	zero.g = 0.0f;
	zero.b = 0.0f;
	zero.a = 0.0f;
	m_DrawMaterial.Ambient = zero;
	D3DCOLORVALUE one;
	one.r = 1.0f;
	one.g = 1.0f;
	one.b = 1.0f;
	one.a = 1.0f;
	m_DrawMaterial.Diffuse = one;
	m_DrawMaterial.Emissive = zero;
	gfx::GetDevice()->SetMaterial(&m_DrawMaterial);
	SetRenderState((D3DRENDERSTATETYPE) 0x1d, 0);
	SetRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
	SetTransparency(tNotTransparent);
	g_clearResult = gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLELIST, p_count / 3, p_vertices, 0x18);
}

// FUNCTION: LEGORACERS2 0x4e0560
void cDisplay::SetRenderPipeline(eRenderPipeline p_mode)
{
	// Render-pass state switch. Odd modes begin a pass, the following even mode ends it (mode 14
	// ends whichever pass was begun last): 1/2 unlit flat, 3/4 stencil shadow volumes, 5/6 the
	// sprite batch, 7/8 unlit double-sided, 9/10 no depth, 11-13 stencil masking.
	if (p_mode == tUndoLastPipelineState) {
		switch (g_renderPipeline) {
		case tShadowMapRendering:
			p_mode = tUndoShadowMapRendering;
			break;
		case tShadowVolumeRendering:
			p_mode = tUndoShadowVolumeRendering;
			break;
		case tParticleRendering:
			p_mode = tUndoParticleRendering;
			break;
		case tPolygonRendering:
			p_mode = tUndoPolygonRendering;
			break;
		case tOverlayRendering:
			p_mode = tUndoOverlayRendering;
			break;
		default:
			return;
		}
	}
	switch (p_mode) {
	case tShadowMapRendering:
		SetZBuffer(0);
		if (m_StencilUsedByContours == 0) {
			SetStencilWrites(0);
		}
		SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
		SetRenderState(D3DRS_SPECULARENABLE, 0);
		SetRenderState(D3DRS_LIGHTING, 0);
		SetClampedTexture(-1);
		break;
	case tUndoShadowMapRendering:
		SetRenderState(D3DRS_LIGHTING, 1);
		SetZBuffer(1);
		break;
	case tShadowVolumeRendering: {
		cD3DVertexBuffer* source = (cD3DVertexBuffer*) m_pShadowBuffer;
		int fvf = source->m_pEntry->m_Fvf;
		int stride = source->GetVertexSize();
		intptr_t buffer = (intptr_t) source->GetHardwareBuffer(); // PORT
		SetVertexStream(buffer, stride, fvf);
		gfx::GetDevice()->SetIndices((gfx::IndexBuffer*) m_pShadowIndexBuffer->GetHardwareBuffer(), 0);
		SetClampedTexture(-1);
		SetRenderState(D3DRS_SPECULARENABLE, 0);
		SetRenderState(D3DRS_LIGHTING, 0);
		SetRenderState(D3DRS_ZWRITEENABLE, 0);
		if (m_StencilUsedByContours == 0) {
			SetRenderState(D3DRS_STENCILENABLE, 1);
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
		}
		SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
		SetRenderState(D3DRS_ALPHATESTENABLE, 0);
		SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	}
	case tUndoShadowVolumeRendering:
		if (m_StencilUsedByContours == 0) {
			SetRenderState(D3DRS_STENCILENABLE, 0);
			SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		}
		SetRenderState(D3DRS_LIGHTING, 1);
		break;
	case tParticleRendering: {
		SetNoWorldMatrix();
		SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		SetRenderState(D3DRS_SPECULARENABLE, 0);
		SetRenderState(D3DRS_LIGHTING, 0);
		SetVertexStream((intptr_t) m_pParticleVertexBuffer, 0x20, 0x1c4);
		m_Transforms.UpdateMatrixProducts();
		gfx::GetDevice()->SetIndices((gfx::IndexBuffer*) m_pParticleIndexBuffer->GetHardwareBuffer(), 0);
		gfx::GetDevice()->LockVertexBuffer(m_pParticleVertexBuffer, 0, 0x10000, &m_pParticleVertices, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
		break;
	}
	case tUndoParticleRendering:
		FlushParticles();
		gfx::GetDevice()->UnlockVertexBuffer(m_pParticleVertexBuffer);
		SetRenderState(D3DRS_LIGHTING, 1);
		SetRenderState(D3DRS_CULLMODE, m_Mirrored != 0 ? D3DCULL_CW : D3DCULL_CCW);
		break;
	case tPolygonRendering:
		SetRenderState(D3DRS_SPECULARENABLE, 0);
		SetRenderState(D3DRS_LIGHTING, 0);
		SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		SetNoWorldMatrix();
		SetClampedTexture(-1);
		break;
	case tUndoPolygonRendering:
		SetRenderState(D3DRS_CULLMODE, m_Mirrored != 0 ? D3DCULL_CW : D3DCULL_CCW);
		SetRenderState(D3DRS_LIGHTING, 1);
		m_PrimVertexFormat = -1;
		break;
	case tOverlayRendering:
		SetZBuffer(0);
		SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
		break;
	case tUndoOverlayRendering:
		SetRenderState(D3DRS_CULLMODE, m_Mirrored != 0 ? D3DCULL_CW : D3DCULL_CCW);
		SetZBuffer(1);
		break;
	case tContourRendering:
		m_StencilUsedByContours = 1;
		g_stencilRef = 0;
		SetRenderState(D3DRS_STENCILENABLE, 1);
		SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		SetRenderState(D3DRS_STENCILREF, g_stencilRef);
		SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
		break;
	case tNextContourRendering:
		SetRenderState(D3DRS_STENCILREF, ++g_stencilRef);
		break;
	case tUndoContourRendering:
		SetRenderState(D3DRS_CULLMODE, m_Mirrored != 0 ? D3DCULL_CW : D3DCULL_CCW);
		SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		break;
	}
	g_renderPipeline = p_mode;
}

inline void cDisplay::SetVertexFormat(int p_format, DWORD p_fvf)
{
	if (m_PrimVertexFormat != p_format) {
		m_PrimVertexFormat = p_format;
		m_StreamSource = 0;
		if (m_VertexShader != (int) p_fvf) {
			m_VertexShader = p_fvf;
			gfx::GetDevice()->SetVertexShader(p_fvf);
		}
	}
}

inline void cDisplay::SetStageTexture(int p_stage, int p_index)
{
	int slot = m_TextureRedirection[p_index];
	if (m_StageTextures[p_stage] != slot) {
		m_StageTextures[p_stage] = slot;
		gfx::GetDevice()->SetTexture(p_stage, m_Textures[slot].D3dTextures[1]);
	}
}

// The names of the four static vertex arrays are ours; they keep the original .bss order. UNSURE-NAME
// FUNCTION: LEGORACERS2 0x4e0db0
void cDisplay::RenderPolygon(cPolygon& p_poly)
{
	sPrimitive2* prim2 = (sPrimitive2*) &p_poly;
	int pass;
	int i;
	switch (p_poly.m_Type) {
	case tPrimTriangle:
		if (p_poly.m_Flags & 0x80) {
			SetStageTexture(0, p_poly.m_Texture);
		}
		else {
			SetTransparency(p_poly.m_Blend);
			SetClampedTexture(p_poly.m_Texture);
		}
		SetVertexFormat(4, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, p_poly.m_Vertices, sizeof(sPrimVertex));
		return;
	case tPrimTriangleTwoTextures:
		SetVertexFormat(5, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2);
		if (prim2->m_Flags & 0x80) {
			SetStageTexture(0, prim2->m_Texture0);
			SetStageTexture(1, prim2->m_Texture1);
			gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, prim2->m_Vertices, sizeof(sPrimVertex2));
			return;
		}
		SetTransparency(prim2->m_Blend);
		GetPrimitiveBlends()->Blends[0].TextureIndex = prim2->m_Texture0;
		GetPrimitiveBlends()->Blends[1].TextureIndex = prim2->m_Texture1;
		GetPrimitiveBlends()->Blends[1].Effect = prim2->m_Effect1;
		pass = 1;
		if (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), 0) == 1) {
			do {
				gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, prim2->m_Vertices, sizeof(sPrimVertex2));
			} while (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), pass++) == 1);
		}
		break;
	case tPrimQuad:
		if (p_poly.m_Flags & 0x80) {
			SetStageTexture(0, p_poly.m_Texture);
		}
		else {
			SetTransparency(p_poly.m_Blend);
			SetClampedTexture(p_poly.m_Texture);
		}
		SetVertexFormat(4, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, p_poly.m_Vertices, sizeof(sPrimVertex));
		return;
	case tPrimQuadTwoTextures:
		SetVertexFormat(5, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2);
		if (prim2->m_Flags & 0x80) {
			SetStageTexture(0, prim2->m_Texture0);
			SetStageTexture(1, prim2->m_Texture1);
			gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, prim2->m_Vertices, sizeof(sPrimVertex2));
			return;
		}
		SetTransparency(prim2->m_Blend);
		GetPrimitiveBlends()->Blends[0].TextureIndex = prim2->m_Texture0;
		GetPrimitiveBlends()->Blends[1].TextureIndex = prim2->m_Texture1;
		GetPrimitiveBlends()->Blends[1].Effect = prim2->m_Effect1;
		pass = 1;
		if (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), 0) == 1) {
			do {
				gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, prim2->m_Vertices, sizeof(sPrimVertex2));
			} while (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), pass++) == 1);
		}
		break;
	case tPrimScreenTriangle: {
		static sScreenVertex projectedVerts[3];
		if (p_poly.m_Flags & 0x80) {
			SetStageTexture(0, p_poly.m_Texture);
		}
		else {
			SetTransparency(p_poly.m_Blend);
			SetClampedTexture(p_poly.m_Texture);
		}
		SetVertexFormat(0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		for (i = 0; i < 3; i++) {
			sPrimVertex* in = &p_poly.m_Vertices[i];
			projectedVerts[i].m_X = in->m_X;
			projectedVerts[i].m_Y = in->m_Y;
			projectedVerts[i].m_Z = (1.0f - m_Transforms.m_Near / in->m_Z) * m_Transforms.m_Matrices[3].m_M[10];
			projectedVerts[i].m_Rhw = 1.0f / in->m_Z;
			projectedVerts[i].m_Colour = in->m_Colour;
			projectedVerts[i].m_U = in->m_U;
			projectedVerts[i].m_V = in->m_V;
		}
		gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, projectedVerts, sizeof(sScreenVertex));
		return;
	}
	case tPrimScreenTriangleTwoTextures: {
		static sScreenVertex2 verts[3];
		SetVertexFormat(1, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2);
		for (i = 0; i < 3; i++) {
			sPrimVertex2* in = &prim2->m_Vertices[i];
			verts[i].m_X = in->m_X;
			verts[i].m_Y = in->m_Y;
			verts[i].m_Z = (1.0f - m_Transforms.m_Near / in->m_Z) * m_Transforms.m_Matrices[3].m_M[10];
			verts[i].m_Rhw = 1.0f / in->m_Z;
			verts[i].m_Colour = in->m_Colour;
			verts[i].m_U0 = in->m_U0;
			verts[i].m_v0 = in->m_v0;
			verts[i].m_U1 = in->m_U1;
			verts[i].m_v1 = in->m_v1;
		}
		if (prim2->m_Flags & 0x80) {
			SetStageTexture(0, prim2->m_Texture0);
			SetStageTexture(1, prim2->m_Texture1);
			gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, verts, sizeof(sScreenVertex2));
			return;
		}
		SetTransparency(prim2->m_Blend);
		GetPrimitiveBlends()->Blends[0].TextureIndex = prim2->m_Texture0;
		GetPrimitiveBlends()->Blends[1].TextureIndex = prim2->m_Texture1;
		GetPrimitiveBlends()->Blends[1].Effect = prim2->m_Effect1;
		pass = 1;
		if (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), 0) == 1) {
			do {
				gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, verts, sizeof(sScreenVertex2));
			} while (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), pass++) == 1);
		}
		break;
	}
	case tPrimScreenQuad: {
		static sScreenVertex vertices[4];
		if (p_poly.m_Flags & 0x80) {
			SetStageTexture(0, p_poly.m_Texture);
		}
		else {
			SetTransparency(p_poly.m_Blend);
			SetClampedTexture(p_poly.m_Texture);
		}
		SetVertexFormat(0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		for (i = 0; i < 4; i++) {
			sPrimVertex* in = &p_poly.m_Vertices[i];
			vertices[i].m_X = in->m_X;
			vertices[i].m_Y = in->m_Y;
			vertices[i].m_Z = (1.0f - m_Transforms.m_Near / in->m_Z) * m_Transforms.m_Matrices[3].m_M[10];
			vertices[i].m_Rhw = 1.0f / in->m_Z;
			vertices[i].m_Colour = in->m_Colour;
			vertices[i].m_U = in->m_U;
			vertices[i].m_V = in->m_V;
		}
		gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sScreenVertex));
		return;
	}
	case tPrimScreenQuadTwoTextures: {
		static sScreenVertex2 verts[4];
		SetVertexFormat(1, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2);
		for (i = 0; i < 4; i++) {
			sPrimVertex2* in = &prim2->m_Vertices[i];
			verts[i].m_X = in->m_X;
			verts[i].m_Y = in->m_Y;
			verts[i].m_Z = (1.0f - m_Transforms.m_Near / in->m_Z) * m_Transforms.m_Matrices[3].m_M[10];
			verts[i].m_Rhw = 1.0f / in->m_Z;
			verts[i].m_Colour = in->m_Colour;
			verts[i].m_U0 = in->m_U0;
			verts[i].m_v0 = in->m_v0;
			verts[i].m_U1 = in->m_U1;
			verts[i].m_v1 = in->m_v1;
		}
		if (prim2->m_Flags & 0x80) {
			SetStageTexture(0, prim2->m_Texture0);
			SetStageTexture(1, prim2->m_Texture1);
			gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(sScreenVertex2));
			return;
		}
		SetTransparency(prim2->m_Blend);
		GetPrimitiveBlends()->Blends[0].TextureIndex = prim2->m_Texture0;
		GetPrimitiveBlends()->Blends[1].TextureIndex = prim2->m_Texture1;
		GetPrimitiveBlends()->Blends[1].Effect = prim2->m_Effect1;
		pass = 0;
		while (m_MaterialList.ApplyMaterialPass(GetPrimitiveBlends(), pass++) == 1) {
			gfx::GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(sScreenVertex2));
		}
		break;
	}
	}
}

// FUNCTION: LEGORACERS2 0x4e18a0
void cDisplay::SetMapTypeTransform(int p_index, const Matrix* p_rot, const Vector* p_pos)
{
	sMatrixSlot* slot = &m_MapTransforms[p_index];
	SetMatrixElement(&slot->m_M[0], p_rot->m[0][0]);
	SetMatrixElement(&slot->m_M[1], p_rot->m[1][0]);
	SetMatrixElement(&slot->m_M[2], p_rot->m[2][0]);
	SetMatrixElement(&slot->m_M[4], p_rot->m[0][1]);
	SetMatrixElement(&slot->m_M[5], p_rot->m[1][1]);
	SetMatrixElement(&slot->m_M[6], p_rot->m[2][1]);
	SetMatrixElement(&slot->m_M[8], p_rot->m[0][2]);
	SetMatrixElement(&slot->m_M[9], p_rot->m[1][2]);
	SetMatrixElement(&slot->m_M[10], p_rot->m[2][2]);
	slot->m_M[12] = p_pos->x;
	slot->m_M[13] = p_pos->y;
	slot->m_M[14] = p_pos->z;
	slot->m_M[11] = 0.0f;
	slot->m_M[7] = 0.0f;
	slot->m_M[3] = 0.0f;
	slot->m_M[15] = 1.0f;
	slot->m_Valid = 1;
	m_MapTransformsSet = 1;
}
