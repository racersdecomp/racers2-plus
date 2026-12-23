#ifndef RENDERER_H
#define RENDERER_H

// Abstract renderer interface (cRenderer, gpRenderer), materials, texture base class, and cRenderGroup.
// Split out of Models.h so low-level rendering units (display, displayrender, renderstate) do not pull
// game-object / camera / physics headers.

class cMultiFrameTexture; // Textures.h
#include <string.h>
#include "Engine/Render/Render Group Cache.h" // cRenderer's caches
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Render/Primitive Buffer.h"
#include "Engine/Render/Texture Blend.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Render/BGRA.h" // cBGRA (SetBGRA, ConvertHSVToBGR)
#include "Engine/Render/Viewport.h" // cRect (CreateViewport / SetViewport)

// PS2 eTransparencyType (cRenderer::SetTransparency).
enum eTransparencyType {
	tNotTransparent = 0,
	tAdditiveAlpha = 1,
	tAdditiveColour = 2,
	tSaturativeAlpha = 3,
	tSaturativeColour = 4,
	tSubtractiveAlpha = 5,
	tSubtractiveColour = 6,
	tAdditiveAlphaOptimised = 7,
	tNumTransparencyModes = 8
};

// PS2 eRenderPipeline (cRenderer::LastRenderPipeState).
enum eRenderPipeline {
	tGenericRendering = 0,
	tShadowMapRendering = 1,
	tUndoShadowMapRendering = 2,
	tShadowVolumeRendering = 3,
	tUndoShadowVolumeRendering = 4,
	tParticleRendering = 5,
	tUndoParticleRendering = 6,
	tPolygonRendering = 7,
	tUndoPolygonRendering = 8,
	tOverlayRendering = 9,
	tUndoOverlayRendering = 10,
	tContourRendering = 11,
	tNextContourRendering = 12,
	tUndoContourRendering = 13,
	tUndoLastPipelineState = 14
};

// PS2 eVideoRAMScheme (cRenderer::SetVideoRAMScheme).
enum eVideoRAMScheme {
	tVRAMHighQuality = 0,
	tVRAMNormalQuality = 1,
	tVRAMNoAntiAliasing = 2,
	tVRAMLowerSurfaces = 3,
	tVRAMCompressAppropriate = 4,
	tVRAMCompressAll = 5,
	tVRAMLowerScreenResolution = 6,
	tVRAMLowerMIPLevel = 7,
	tVRAMInsufficient = 8
};

class cFile;
class cModel;
class cObject;
class cRenderObject;
class cVertexBuffer;
struct Vector;
class Matrix;
class Quaternion;
struct cRenderGroup;
struct cRenderLink;
class cTerrainList;
struct cActiveLights;
struct cModelResources;
struct sColour3;
struct sColour4;
struct cBitmap; // TGA Reader.h
struct cTGABitmap; // TGA Reader.h
class cTexture;
struct sOverlayProps;
struct sDisplayStats;
class cPolygon;
class cParticle;
class cTerrain2;
class cBaseTexture;
class cRenderer;

extern cRenderer* gpRenderer; // PS2 cRenderer* gpRenderer (D3D Renderer Setup.cpp: the display g_display)

// Copy p_size bytes: dwords with rep movsd, then the 0-3 tail bytes (PS2 fmemcpy, inline; hand-written assembly).
inline void fmemcpy(void* p_dst, const void* p_src, int p_size)
{
	memcpy(p_dst, p_src, p_size); // PORT: was rep movs
}

// UNSURE-NAME: invented helper name.
inline void cPrimitiveBuffer::AddIndices(const unsigned short* p_src, int p_count)
{
	fmemcpy(m_pCurrentIndices, p_src, p_count * 2);
	m_pCurrentIndices += p_count;
}

// Material returned by the renderer's GetMaterial. The name is a guess.
class cMaterial;
// p_mode of a material callback: Draw from cDisplay as the material is selected, Update and PreUpdate once a frame
// (cRenderer::UpdateResources), Create when the material is made. UNSURE-NAME
enum eMaterialCallbackMode {
	tMaterialCallbackDraw = 0,
	tMaterialCallbackUpdate = 1,
	tMaterialCallbackCreate = 2,
	tMaterialCallbackPreUpdate = 3
};
typedef int (*tMaterialCallback)(cMaterial* p_material, int p_mode);

// Four colour bytes (passed by value inside cShadeProps): cRGBA.
typedef cRGBA sMaterialColour;

// Compact material description, passed by value (0x1c bytes) to cMaterialProps::Convert
// (call sites 0x4be050, 0x4ec2c0, 0x4f82c0, 0x4a8140).
// SIZE 0x1c
struct cShadeProps {
	// Clears the blend flag (the model loader's record before reading it, 0x4c81e0; cTerrain2's material among its
	// member initialisers).
	cShadeProps() { m_Blend = tNotTransparent; }

	eTransparencyType m_Blend;  // 0x00
	sMaterialColour m_Diffuse;  // 0x04
	sMaterialColour m_Ambient;  // 0x08
	sMaterialColour m_Specular; // 0x0c
	float m_Emissive;           // 0x10 scale of the ambient colour
	float m_Power;              // 0x14
	float m_Opacity;            // 0x18
};

// PS2 sColour (size 0x10): four floats in D3DCOLORVALUE layout, copied as one block. The copy is implicit: PS2 lists
// sColour(const sColour&), but every PC copy site is the block-copy shape; a member-wise one gives scalar moves.
struct sColour {
	sColour() {}
	sColour(float p_r, float p_g, float p_b, float p_a) : Red(p_r), Green(p_g), Blue(p_b), Alpha(p_a) {}
	// Scales all four components.
	void operator*=(float p_s)
	{
		Red *= p_s;
		Green *= p_s;
		Blue *= p_s;
		Alpha *= p_s;
	}

	float Red;
	float Green;
	float Blue;
	float Alpha;
};

// sColour from a cBGRA (0..255 per channel). Inlined; the cBGRA temporary it is called with lives
// until the end of the call, so every int-to-float temporary of the body interferes with it (0x490e50, 0x4914b0).
inline void SetBGRA(sColour& p_dst, const cBGRA& p_c)
{
	p_dst.Red = p_c.Red * (1.0f / 255.0f);
	p_dst.Green = p_c.Green * (1.0f / 255.0f);
	p_dst.Blue = p_c.Blue * (1.0f / 255.0f);
	p_dst.Alpha = p_c.Alpha * (1.0f / 255.0f);
}

// Texture object listed by the renderer: the base of the renderer's texture slots (cTexture in
// D3D Renderer Setup.h, vtable 0x5358e4) and of the 0x20 animated sequences
// (cMultiFrameTexture, vtable 0x536394). Its own vtable (stored by 0x4be2f0) has defaults in slots 5 and 6
// (0x403930 `ret 4`, 0x403910 `return 0`), as in the PS2 cBaseTexture.
// VTABLE: LEGORACERS2 0x53570c
class cBaseTexture {
public:
	cBaseTexture() {}
	// Inline: expanded in the display's constructor, called where the renderer creates its sequences.
	// p_flags is an int: only its low byte is read (`mov cl,[esp+4]; and ecx,0xf`), computed in 32 bits.
	// FUNCTION: LEGORACERS2 0x4be2f0
	cBaseTexture(int p_flags) { m_inUse = 0; m_delayed = 0; m_type = p_flags; m_nameHash = 0; }
	static int ComputeHash(const char* p_str); // name hash (byte sum)

	virtual int Initialise(const char* p_name) = 0;         // init (0x49a640 / 0x4c0070)
	virtual int Load() = 0;                                 // load (0x4bfd70 / 0x4c00c0)
	virtual void Update() = 0;                              // VTable0x08: per-frame update (- / 0x4c03c0)
	virtual void Remove() = 0;                              // release (0x4c0050 / 0x4c0450)
	virtual int IsAnimated() = 0;                           // VTable0x10: animated (0 / 1)
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void SetAnimationFrame(unsigned int p_pos) {}   // VTable0x14: set the position (default: nothing)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int UsesDefaultSkyBox() { return 0; }           // VTable0x18

	short m_Id; // 0x04
	unsigned short m_inUse : 1;    // 0x06 bit 0: slot in use
	unsigned short m_delayed : 1;  // 0x06 bit 1: load delayed (Load runs when it is cleared)
	unsigned short m_type : 4;     // 0x06 bits 2-5: texture type (constructor argument)
	unsigned short m_nameHash : 8; // 0x06 bits 6-13: name hash (renderer hash table index)
	char m_Name[0x80]; // 0x08
};

// Material description handed to the renderer's LoadMaterial (create a material): a
// D3DMATERIAL8 (0x44 bytes) followed by the opacity, the blend flag, a name and a callback. The
// callers build it on the stack (0x58 bytes); the inline constructor clears the three fields
// 0x4be050 clears.
// SIZE 0x58
struct cMaterialProps {
	// Inline: expanded for locals, called where the renderer creates its materials.
	// FUNCTION: LEGORACERS2 0x4be320
	cMaterialProps()
	{
		m_TransparencyType = tNotTransparent;
		m_pCallback = 0;
		m_AnimName[0] = 0;
	}

	void SetAnimName(char* p_name);
	void Convert(cShadeProps p_params);
	// Address of the first dword of the D3DMATERIAL8 part that differs from p_other, or 0 (inline; 0x4c05e0).
	int* FindDifference(const cMaterialProps* p_other)
	{
		int* a = (int*) this;
		int* b = (int*) p_other;
		int* end = (int*) m_AnimName;
		while (a != end) {
			if (*a != *b) {
				return a;
			}
			a++;
			b++;
		}
		return 0;
	}

	sColour m_Diffuse;  // 0x00
	sColour m_Ambient;  // 0x10
	sColour m_Specular; // 0x20
	sColour m_Emissive; // 0x30
	float m_Power;                   // 0x40
	float m_Transparency;            // 0x44 opacity
	eTransparencyType m_TransparencyType; // 0x48 nonzero = blended
	char m_AnimName[8];              // 0x4c name; nonzero first byte = listed in m_pAnimatedMaterials
	tMaterialCallback m_pCallback;   // 0x54 callback
};

// PS2 cMaterial: a material slot of the renderer (c_materials of them at cRenderer::m_pMaterials).
// SIZE 0x5c
class cMaterial : public cMaterialProps {
public:
	cMaterial();

	cMaterial* AddRef() // UNSURE-NAME
	{
		ReferenceCount++;
		return this;
	}
	void CopyToD3DMaterial(void* p_out); // copies the material into a D3DMATERIAL8. UNSURE-NAME
	void Allocate(const cMaterialProps* p_desc, unsigned char p_shared); // PS2 name
	int IsMaterialTheSame(const cMaterialProps* p_desc); // PS2 name
	int SetUpdateCallback(tMaterialCallback p_callback); // PS2 name
	int RemoveUpdateCallback(tMaterialCallback p_callback); // PS2 name

	char InUse;     // 0x58 PS2 InUse
	char Shared;    // 0x59 PS2 Shared (may be returned for an identical description)
	short ReferenceCount; // 0x5a PS2 ReferenceCount
};

// Entry of the renderer's list at 0xa8 (12 bytes): a callback and the material name it is bound to.
struct sMaterialHook {
	tMaterialCallback m_Callback; // 0x00
	char m_Name[8];               // 0x04
};

// Entry of the renderer's texture list (0x8c), 8 bytes.
struct cTextureBind {
	cTextureBind();

	cBaseTexture* m_pObject; // 0x00
	short m_Refs;             // 0x04
	unsigned short m_Flags;   // 0x06
};

// Stencil test / write settings (type names from the PS2 SetStencilTestOp / SetStencilWriteOp signatures; the
// enumerator names are ours, from the Direct3D values cDisplay maps them to). UNSURE-NAME
enum eStencilTestOp {
	tStencilTestNever,
	tStencilTestLess,
	tStencilTestEqual,
	tStencilTestLessEqual,
	tStencilTestGreater,
	tStencilTestNotEqual,
	tStencilTestGreaterEqual,
	tStencilTestAlways
};

// UNSURE-NAME
enum eStencilTestResult {
	tStencilFail,
	tStencilZFail,
	tStencilPass
};

// UNSURE-NAME
enum eStencilWriteOp {
	tStencilWriteKeep,
	tStencilWriteZero,
	tStencilWriteReplace,
	tStencilWriteIncrementClamp,
	tStencilWriteDecrementClamp,
	tStencilWriteInvert,
	tStencilWriteIncrement,
	tStencilWriteDecrement
};

// Texture map type (PS2 eMapType): the effect a texture plays in a material; cTexture keeps it at +0x8c.
enum eMapType {
	tMapTypeUnknown = -1,
	tMapTypeBase = 0,
	tMapTypeSpecular = 1,
	tMapTypeGloss = 2,
	tMapTypeBump = 3,
	tMapTypeAdd = 4,
	tMapTypeModulate = 5,
	tMapTypeAlphaMorph = 6,
	tMapTypeMorph = 7,
	tMapTypeSubtract = 8,
	tMapTypeReflect = 9
};

// The renderer (PS2 cRenderer, Renderer.cpp; gpRenderer). The PC implementation cDisplay (D3D Renderer Setup.h)
// derives from it, as cPS2Renderer does on the PS2. Its vtable is _purecall except the inline defaults;
// its implicit constructor (expanded in cDisplay's) constructs the three render group caches.
// VTABLE: LEGORACERS2 0x535728
// SIZE 0x4fc
class cRenderer {
public:
	// The renderer singleton (gpRenderer). PS2 has no getter (it reads gpRenderer directly); the PC effect,
	// camera, overlay and model code reach it through this accessor,
	// named like the PS2 singletons cTriggerManager/cCinematicDirector/cActorFactory::Instance().
	static cRenderer* Instance() { return gpRenderer; }

	// Builds the mesh of a shadow-blob sphere. A plain (thiscall) member:
	// both callers load gpRenderer into ecx before the call, the body never reads this (PS2 cRenderer::MakeSphere).
	void MakeSphere(cRenderGroup*& p_out, int p_material, int p_texture, int p_count, float p_radius, float p_vscale);

	virtual int Init() = 0; // 0x000
	virtual void Shutdown() = 0; // 0x004
	virtual int SetLoadingState(int p_mode) = 0; // 0x008
	virtual int BeginRendering() = 0; // 0x00c
	virtual void FinishRendering() = 0; // 0x010
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void SyncDraw() {} // 0x014
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void FilterScreen() {} // 0x018
	virtual void SetBackgroundColour(sColour4) = 0; // 0x01c
	virtual int EraseBackSurface(int p_flags) = 0; // 0x020
	virtual int DisplayBackSurface() = 0; // 0x024
	virtual void SetProjectionMatrix(float, float, float, float, float, int) = 0; // 0x028
	virtual void SetWorldMatrix(const Matrix*, const Vector*) = 0; // 0x030
	virtual void SetWorldMatrix(const Quaternion* p_rot, const Vector* p_pos) = 0; // 0x02c
	virtual void SetNoWorldMatrix() = 0; // 0x034
	virtual void SetViewMatrix(const Matrix*, const Vector*) = 0; // 0x038
	virtual void SetupLights(const Vector* p_pos, float p_range, int p_computeDir, cActiveLights& p_lights) = 0; // 0x03c PS2 SetupLights
	virtual void* GetGlobalLightDirection() = 0; // 0x040
	virtual cVertexBuffer* CreateVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic) = 0; // 0x044 PS2 CreateVertexBuffer
	virtual void FinaliseRenderGroup(cRenderGroup& p_group) = 0; // 0x048 PS2 FinaliseRenderGroup
	virtual void ProcessAndRenderGeometry(cRenderGroup& p_group) = 0; // 0x04c PS2 ProcessAndRenderGeometry
	virtual void ProcessAndRenderGeometryNoSetup(cRenderGroup& p_group) = 0; // 0x050 PS2 ProcessAndRenderGeometryNoSetup
	virtual int ProcessPoint(const float* p_in, float* p_out) = 0; // 0x054
	virtual float GetProjectedSize(float p_a, float p_b) = 0; // 0x058
	virtual void TransformVector(const float* p_in, float* p_out) = 0; // 0x05c
	virtual float TransformAndProject(const Vector* p_pos, float* p_out) = 0; // 0x060
	virtual float TransformProjectAndScale(const float* p_in, float* p_out) = 0; // 0x064
	virtual void CalculateMatrices() = 0; // 0x068
	virtual int DoesMapTypeUseAlphaChannel(int p_value) = 0; // 0x06c
	virtual int DoesMapTypeHaveCoordSet(int p_value) = 0; // 0x070
	virtual int DoesMapTypeModifyVertices(int p_value) = 0; // 0x074
	virtual int IsEffectAvailable(int) = 0; // 0x078
	virtual int IsStencilBufferPresent() { return 0; } // 0x07c
	virtual void CreateRenderSetup(cRenderGroup& p_group) = 0; // 0x080 PS2 CreateRenderSetup
	virtual void CreateBumpMapDirections(cRenderGroup& p_group) = 0; // 0x084 PS2 CreateBumpMapDirections
	virtual void SetStencilBuffer(int) = 0; // 0x088
	virtual void SetStencilWrites(int) = 0; // 0x08c
	virtual void SetStencilTestOp(unsigned int) = 0; // 0x090
	virtual void SetStencilWriteOp(int, unsigned int, int) = 0; // 0x094
	virtual void SetZBuffer(int) = 0; // 0x098
	virtual void SetZBufferBias(unsigned int) = 0; // 0x09c
	virtual void SetZBufferWriteOnly() = 0; // 0x0a0
	virtual void SetSkyBoxClearsZBuffer(int) = 0; // 0x0a4
	virtual int SkyBoxClearsZBuffer() = 0; // 0x0a8
	virtual int SunIsVisibleAt(float p_x, float p_y, int* p_visible); // 0x0ac: 0x4abdd0 screen point visibility (returns 0; cDisplay keeps it)
	virtual int CreateViewport(cRect p_viewport) = 0; // 0x0b0 create a viewport, returns its handle
	virtual void SetViewport(int p_handle, cRect p_viewport) = 0; // 0x0b4 move a viewport
	virtual void SetCurrentViewport(int) = 0; // 0x0b8
	virtual void DeleteViewport(int) = 0; // 0x0bc
	virtual void SetMaterialColourOverride(sColour4 p_colour) = 0; // 0x0c0
	virtual void RemoveMaterialColourOverride() = 0; // 0x0c4
	virtual void SetTransparency(eTransparencyType) = 0; // 0x0c8
	virtual void SetTransparencyOverride(eTransparencyType) = 0; // 0x0cc
	virtual void RemoveTransparencyOverride() = 0; // 0x0d0
	virtual int CreateTexture(int p_mode, int p_id, unsigned int p_width, unsigned int p_height, unsigned int p_levels, int* p_out, unsigned int p_flag) = 0; // 0x0d4
	virtual int CreateMipMaps(const char* p_name, const char* p_ext, cTGABitmap* p_image) = 0; // 0x0d8
	virtual int CreateNormalMap(const char* p_name, cTGABitmap* p_image) = 0; // 0x0dc
	virtual int UploadTexture(int p_id, cTGABitmap& p_source, int p_type, char* p_name) = 0; // 0x0e0
	virtual void RemoveTexture(int p_index) = 0; // 0x0e4
	virtual int AreCubeTexturesAvailable() = 0; // 0x0e8
	virtual int UploadCubeTexture(int p_id, cTGABitmap& p_source, char* p_name, int p_mode) = 0; // 0x0ec
	virtual void SetRenderTarget(cTexture*) = 0; // 0x0f0
	virtual void RenderOverlay(sOverlayProps* p_sprite, cTextureBlends& p_blends) = 0; // 0x0f4 PS2 RenderOverlay(sOverlayProps&, cTextureBlends&)
	virtual void RenderTerrain(cTerrain2* p_terrain) = 0; // 0x0f8
	virtual void GetTerrainGeometry(cTerrain2* p_terrain, Vector* p_out, const Vector* p_points, int p_count, cRenderGroup& p_group, int p_mode) = 0; // 0x0fc PS2 GetTerrainGeometry
	virtual cPrimitiveBuffer* CreatePrimitiveBuffer(ePrimitiveType p_type, int p_count) = 0; // 0x100 PS2 CreatePrimitiveBuffer
	virtual void SetFog(int) = 0; // 0x104
	virtual void SetFogColour(sColour3 p_colour) = 0; // 0x108
	virtual void SetFogRange(int, int) = 0; // 0x10c
	virtual unsigned int GetAdditionalVertexFlags(unsigned char p_flags) = 0; // 0x110
	virtual cTexture* GetTexture(int p_index) = 0; // 0x114
	virtual cBaseTexture* CreateAVIVideoFile(char* p_name, int p_load) = 0; // 0x118
	virtual void SetupTextureRedirection(int p_index, int p_value) = 0; // 0x11c
	virtual int SetTextureCoordModifier(cTextureBlend* p_blend, int p_modifier) = 0; // 0x120 PS2 SetTextureCoordModifier(cTextureBlend*, eTextureModifier)
	virtual void SetRenderPipeline(eRenderPipeline p_mode) = 0; // 0x124
	virtual float GetCustomAlpha() = 0; // 0x128
	virtual void SetCustomAlpha(float p_value) = 0; // 0x12c
	virtual void GetPerformanceStats(sDisplayStats* p_out) = 0; // 0x130
	virtual unsigned int GetMaxTextureSize() = 0; // 0x134
	virtual void RenderLineList(const void*, int) = 0; // 0x138
	virtual void RenderTriangleList(const void*, int) = 0; // 0x13c
	virtual void RenderPolygon(cPolygon& p_poly) = 0; // 0x140
	virtual void SetupParticleRendering(int, eTransparencyType, float, float) = 0; // 0x144
	virtual void RenderParticle(cParticle& p_particle) = 0; // 0x148 PS2 RenderParticle
	virtual void RenderParticleSetup(cParticle& p_particle) = 0; // 0x14c PS2 RenderParticleSetup
	virtual void RenderShadowVolume(int) = 0; // 0x150
	virtual void RenderShadow() = 0; // 0x154
	virtual cVertexBuffer* GetShadowBuffer() = 0; // 0x158 PS2 GetShadowBuffer
	virtual int InitialisePlatformSpecificGeometry(cFile* p_file, cModel* p_model, int p_tag, int p_size, int p_unique, int p_flags) = 0; // 0x15c load a model chunk (P2G0) in the renderer's format
	virtual void DeletePlatformSpecificGeometry(cModel* p_model) = 0; // 0x160 forget a model that is being destroyed
	virtual intptr_t GetPlatformSpecificGeometry(intptr_t, int, int) = 0; // PORT: pointer-sized; // 0x164
	virtual void SetMapTypeTransform(int, const Matrix*, const Vector*) = 0; // 0x168
	virtual unsigned int GetNumScreenResolutions() = 0; // 0x16c
	virtual void GetScreenResolution(unsigned int p_mode, int* p_width, int* p_height, int* p_bpp, int* p_refresh) = 0; // 0x170
	virtual int SetScreenResolution(int p_width, int p_height, int p_bpp, int p_refresh) = 0; // 0x174
	virtual int UseHighResolutionTextures() { return 0; } // 0x178
	virtual int FollowVerticalSync() { return 0; } // PLUS: 1 if a change of sDisplayOptions::m_Vsync needs a reset
	virtual void SetMirrored(int) {} // 0x17c
	virtual void SetLoadingTexture(int) {} // 0x180
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual eVideoRAMScheme GetVideoRAMScheme() { return tVRAMNormalQuality; } // 0x184
	virtual void SetVideoRAMScheme(eVideoRAMScheme) {} // 0x188
	virtual int DegradeVideoRAMScheme() { return 0; } // 0x18c
	virtual int UsesShadowVolumes() { return 0; } // 0x190
	virtual int GetTextureMemory() { return 0; } // 0x194
	virtual int UsingHardwareTransformation() { return 0; } // 0x198

	// Detail / quality reads of the effect and scenery code: always inlined, no PS2 symbol. UNSURE-NAME
	int GetDetailLevel() const { return DetailLevel; }
	int GetQualityLevel() const { return QualityLevel; }

	// UNSURE-NAME: invented helper name.
	float ProjectedSize(float p_dist, float p_radius) { return GetProjectedSize(p_radius, p_dist); }

	int GetZOrder(const Vector* p_pos); // PS2 GetZOrder(const Vector*)
	void RenderLink(cRenderLink& p_entry); // draw one render group entry
	int InitialiseGeneric();
	void ShutdownGeneric(); // PS2 name: frees what InitialiseGeneric made
	void AddTerrainToShadowList(cTerrain2* p_object);
	void InitialiseProjectedShadows();
	void ShutdownProjectedShadows();
	void RenderShadowTexture(cRenderObject& p_inst); // draw the projected shadow of an instance (shadow unit)
	int GetZOrder(float p_dist);
	cMaterial* GetMaterial(int p_id);
	cBaseTexture* CreateTGATexture(const char* p_name, eMapType p_type, int p_index, int p_mode, int p_flags, int p_load);
	int LoadMaterial(const cShadeProps& p_params, int p_shared); // create a material from cShadeProps
	int LoadMaterial(const cMaterialProps& p_desc, int p_shared);      // create a material; returns its id
	cBaseTexture* CreateMultiFrameTexture(const char* p_name, int p_load);     // find or create an .IFL sequence
	int LoadTexture(const char* p_name, eMapType p_mapType, int p_b, int p_c, int p_d); // load a texture
	void SetDefaultEnvironmentMap(const struct cModelResources& p_resources, int p_value); // find the six sky box faces
	cMaterial* GetMaterial(unsigned char* p_name);
	cBGRA ConvertHSVToBGR(int p_hue, int p_saturation, int p_value); // ConvertHSVToBGR (PS2): hue (0..359) to a colour, by value
	void RegisterMaterialAnimator(unsigned char* p_name, tMaterialCallback p_callback);
	void UnregisterMaterialAnimator(tMaterialCallback p_callback); // PS2 name
	void UnloadTexture(int p_id, int p_flag);
	cTextureBind* GetTextureBind(int p_id, int p_flags);
	cTextureBind* GetTextureBind(cBaseTexture* p_object);
	int GetTextureIndex(cBaseTexture* p_object, short p_flags);
	void LoadTexture(int p_id);
	void UnloadMaterial(int p_id);
	void RemoveTerrainFromShadowList(cTerrain2* p_object);
	void SetDelayedTextureLoading(int p_flag);
	void UpdateResources(); // PS2 name: per-frame texture and material animation
	void SetOptions(int p_level, int p_quality, int p_compression); // 0x4bec30 (Renderer.cpp): detail / quality / compression levels

	enum { c_textures = 1600 }; // PLUS: 800 in the original; the front end shows every special vehicle
	enum { c_materials = 250 }; // PLUS: 0x7d in the original; eight different vehicles come to 105

	cSortedRenderCache SortedCache;     // 0x04 PS2 SortedCache
	cGroupedRenderCache GroupedCache;     // 0x2c PS2 GroupedCache
	cShadowRenderCache ShadowCache;     // 0x54 PS2 ShadowCache
	cRenderCache* Caches[3];  // 0x7c PS2 pCaches: the caches above (flushed in the order 1, 2, 0)
	cMaterial* pMaterials;      // 0x88 materials, 0x5c each
	cTextureBind* pBaseTextures;   // 0x8c texture list
	int NumBaseTextures;                 // 0x90 count
	cMultiFrameTexture* pMultiFrameTextures;            // 0x94 the 0x20 cMultiFrameTexture (Textures.h), 0x194 bytes each
	cTextureBind** pAnimatedTextures;  // 0x98 entries whose object has VTable0x10 nonzero
	int NumAnimatedTextures;                 // 0x9c count
	cMaterial** pAnimatedMaterials;       // 0xa0
	int NumAnimatedMaterials;                // 0xa4 count
	sMaterialHook* pMaterialAnimators;       // 0xa8
	int NumMaterialAnimators;                // 0xac count
	int DelayedTextureLoading;               // 0xb0 1: defer loading textures
	cBaseTexture* pHashTable[0x100];       // 0xb4 last texture created per name hash
	cRenderGroup* pShadowRenderGroup;        // 0x4b4 shadow quad mesh
	int ShadowMaterialIndex;                 // 0x4b8 its material
	int ShadowTextureIndex;                  // 0x4bc its texture
	int NumProjectedShadows;                 // 0x4c0 reference count
	cTerrainList* pShadowTerrains;           // 0x4c4 list of objects
	eRenderPipeline LastRenderPipeState;     // 0x4c8 current draw mode
	cRenderObject* pLastRenderObject;        // 0x4cc instance being drawn
	int DetailLevel;                         // 0x4d0 detail level
	int QualityLevel;                        // 0x4d4
	int CompressionLevel;                    // 0x4d8
	int DefaultSkyBox;                       // 0x4dc 1: sky box faces found
	int DefaultSkyBoxTextures[6];            // 0x4e0 sky box face texture ids
	int DefaultEnvironmentMap;               // 0x4f8
	void AddTexture(cBaseTexture* p_texture, int p_index); // PS2, unreferenced (no PC code)
	void UnloadAllTextures(); // PS2, unreferenced (no PC code)
	int LoadMaterial(int p_id); // PS2, unreferenced (no PC code)
};

// The flag word of a mesh (low byte: flags, bit 8: hidden while the model's centre is outside the frustum). It
// clears itself: a member object's constructor keeps this store in order with the mesh constructor's.
struct sRenderEffects {
	unsigned short ZBiased : 1;       // bit 0
	unsigned short Wireframe : 1;     // bit 1
	unsigned short NoPolygons : 1;    // bit 2
	unsigned short NoZTesting : 1;    // bit 3 (the hud sets / clears it for its arrow meshes)
	unsigned short NoZWriting : 1;    // bit 4
	unsigned short NoCulling : 1;     // bit 5
	unsigned short NoLighting : 1;    // bit 6
	unsigned short MinimalSetup : 1;  // bit 7
	unsigned short NoClipping : 1;    // bit 8 (rendergroupcache: set when the object needs no clipping)
	unsigned short VertexColour : 1;  // bit 9
	unsigned short Spare : 6;
};

struct sModelMeshFlags {
	sModelMeshFlags() : m_Word(0) {}

	union {
		short m_Word;
		sRenderEffects m_Effects; // the same word bit by bit
	};
};

// The flag word bit by bit: per-draw render-state overrides (PS2 DWARF sRenderEffects, the type of PS2
// cRenderGroup::Effects: 2-byte bitfield struct, same bit order). sModelMeshFlags below holds the same word.
// SIZE 0x2

// SIZE 0x3c
struct cRenderGroup {
	// FUNCTION: LEGORACERS2 0x4a8e70
	cRenderGroup() : NumFaces(0), NumVertices(0), Material(0), pBumpData(0), pVertexBuffer(0), pPrimitiveBuffer(0) {}
	~cRenderGroup();
	cRenderGroup& CopyWithOffset(const cRenderGroup& p_other, const Vector& p_offset);
	cRenderGroup& operator=(const cRenderGroup& p_other);

	// UNSURE-NAME: invented helper name.
	cTextureBlend* FindLayer(int p_id) { return TextureBlends.FindBlend(p_id); }

	// Field accessors (the original reloads the mesh pointer for every field and narrows the int arguments at
	// the store).
	// UNSURE-NAME: invented helper names (these one-liners).
	void SetVertices(cVertexBuffer* p_vertices) { pVertexBuffer = p_vertices; }
	void SetIndices(cPrimitiveBuffer* p_indices) { pPrimitiveBuffer = p_indices; }
	cVertexBuffer* GetVertices() { return pVertexBuffer; }
	cPrimitiveBuffer* GetIndices() { return pPrimitiveBuffer; }
	void SetNumPrims(int p_count) { NumFaces = (short) p_count; }
	void SetNumVertices(int p_count) { NumVertices = (short) p_count; }
	void SetMaterial(int p_material) { Material = (short) p_material; }
	int GetMaterial() { return Material; }
	unsigned short GetNumPrims() const { return NumFaces; }    // AI System.cpp, Splines.cpp, D3D Rendering.cpp (the draw widens it: unsigned short)
	// Opens the group's index buffer for p_count indices.
	// UNSURE-NAME: no PS2 symbol.
	int OpenIndices(int p_count, int p_flag) { return GetIndices()->Open(0, p_count, p_flag); }
	// The PS2 Effects NoClipping bit of the flag word. UNSURE-NAME.
	void SetNoClipping(int p_value) { Effects.m_Effects.NoClipping = p_value; }
	// UNSURE-NAME: invented helper names (these one-liners).
	cTextureBlends* GetTextureBlends() { return &TextureBlends; }         // Weapons Manager.cpp
	void SetEffectFlag(int p_flag) { Effects.m_Word |= p_flag; }
	// The flag word as the PS2 Effects bits, by value (the renderer's draw re-reads the whole word at each test).
	sRenderEffects GetEffects() const { return Effects.m_Effects; }
	unsigned short GetNumVertices() const { return NumVertices; }
	// Number of indices that draw m_numFaces primitives of the given type (PS2 cRenderGroup::GetNumIndices,
	// Rendering.cpp; no default: platform-specific primitives are not counted).
	int GetNumIndices(ePrimitiveType p_type)
	{
		int count;
		switch (p_type) {
		case tTriangleListPrimitive:
			count = NumFaces * 3;
			break;
		case tTriangleStripPrimitive:
		case tTriangleFanPrimitive:
			count = NumFaces + 2;
			break;
		case tLineListPrimitive:
			count = NumFaces << 1;
			break;
		case tLineStripPrimitive:
			count = NumFaces + 1;
			break;
		case tPointListPrimitive:
			count = NumFaces;
			break;
		}
		return count;
	}

	unsigned short NumFaces;      // 0x00 PS2 NumFaces
	unsigned short NumVertices;   // 0x02 PS2 NumVertices
	short Material;               // 0x04 material
	sModelMeshFlags Effects;        // 0x06
	void* pBumpData;              // 0x08
	cVertexBuffer* pVertexBuffer; // 0x0c
	cPrimitiveBuffer* pPrimitiveBuffer; // 0x10
	cTextureBlends TextureBlends;        // 0x14
	void FindSupportVertex(const Vector& p_dir, Vector& p_out, float& p_dot) const; // PS2, unreferenced (no PC code)
	void Setup(int p_a, int p_b, unsigned short* p_indices, int p_count, cVertexBuffer* p_buffer); // PS2, unreferenced (no PC code)
};

#endif // RENDERER_H
