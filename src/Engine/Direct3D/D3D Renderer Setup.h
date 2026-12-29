#ifndef DISPLAY_H
#define DISPLAY_H

// PORT: our own definitions instead of d3d8.h
#include "gfx/D3D8Names.h"

#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Renderer.h" // cRenderer (and its render group caches)
#include "Engine/Render/BGRA.h" // the D3D vertex colours (D3DCOLOR memory order)
#include "Engine/Direct3D/D3D Render States.h"
#include "Engine/Render/Texture Slot.h" // cTexture
#include "Engine/Core/Vec2.h" // the cached viewport rectangle
#include "gfx/Device.h"
class Matrix;
struct sOverlayProps;
struct cRenderGroup;
struct cTextureBlends;
class cTerrain2;
struct sMapGrid;
class cMaterial;

// Direct3D 8 display / renderer, a single global instance. Method names not from the PS2 build are
// named after the Direct3D calls they make.

// One Direct3D adapter that passed the capability checks of cDisplay::EnumAdapters.
// SIZE 0x4d8
struct sAdapterInfo {
	UINT m_Adapter;            // 0x000
	char m_Driver[0x200];      // 0x004 D3DADAPTER_IDENTIFIER8::Driver
	char m_Description[0x200]; // 0x204 D3DADAPTER_IDENTIFIER8::Description
	D3DCAPS8 m_Caps;           // 0x404
};

// Three colour bytes passed by value (one stack slot).
struct sColour3 {
	unsigned char m_R;
	unsigned char m_G;
	unsigned char m_B;
};

// Four colour bytes passed by value (one stack slot).
struct sColour4 {
	unsigned char m_R;
	unsigned char m_G;
	unsigned char m_B;
	unsigned char m_A;
};

// Vertex of the particle batch at cDisplay::m_particleVertices (4 per particle).
// SIZE 0x20
struct sBatchVertex {
	float m_X;           // 0x00
	float m_Y;           // 0x04
	float m_Z;           // 0x08
	float m_Rhw;         // 0x0c
	DWORD m_Colour;      // 0x10
	DWORD m_Specular;    // 0x14
	float m_U;           // 0x18
	float m_V;           // 0x1c
};

// Vertex of RenderShadow's full-screen shade quad.
// SIZE 0x20
struct sShadeVertex {
	sShadeVertex() : m_Z(0), m_Diffuse(0), m_Specular(0) {}

	float m_X;           // 0x00
	float m_Y;           // 0x04
	float m_Z;           // 0x08
	float m_Rhw;         // 0x0c
	cBGRA m_Diffuse;     // 0x10
	cBGRA m_Specular;    // 0x14
	float m_U;           // 0x18
	float m_V;           // 0x1c
};

// Vertex of RenderOverlay's screen quad (D3DFVF_XYZRHW | DIFFUSE | SPECULAR | TEX1).
// SIZE 0x20
struct sSpriteVertex {
	sSpriteVertex() : m_Z(0), m_Diffuse(0, 0, 0, 0), m_Specular(0) {}

	float m_X;           // 0x00
	float m_Y;           // 0x04
	float m_Z;           // 0x08
	float m_Rhw;         // 0x0c
	cBGRA m_Diffuse;     // 0x10
	cBGRA m_Specular;    // 0x14
	float m_U;           // 0x18
	float m_V;           // 0x1c
};

// Vertex of an untransformed single-texture primitive (cPolygon types 0, 2, 4, 6).
// SIZE 0x18
struct sPrimVertex {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sPrimVertex() {} // the shared empty constructor 0x409190 when emitted

	float m_X;       // 0x00
	float m_Y;       // 0x04
	float m_Z;       // 0x08
	DWORD m_Colour;  // 0x0c
	float m_U;       // 0x10
	float m_V;       // 0x14
};

// Vertex of a two-texture primitive (cPolygon types 1, 3, 5, 7).
// SIZE 0x20
struct sPrimVertex2 {
	float m_X;       // 0x00
	float m_Y;       // 0x04
	float m_Z;       // 0x08
	DWORD m_Colour;  // 0x0c
	float m_U0;      // 0x10
	float m_v0;      // 0x14
	float m_U1;      // 0x18
	float m_v1;      // 0x1c
};

// Screen-space vertices built by RenderPolygon for types 4 - 7 (D3DFVF_XYZRHW). The empty destructor
// is needed: without it RenderPolygon 0x4e0db0 drops to ~97% (the four function-local static arrays lose their
// atexit registrations, code shrinks 0x40 B); the original has them, so a dtor exists.
// SIZE 0x1c
struct sScreenVertex {
	~sScreenVertex() {}

	float m_X;       // 0x00
	float m_Y;       // 0x04
	float m_Z;       // 0x08
	float m_Rhw;     // 0x0c
	DWORD m_Colour;  // 0x10
	float m_U;       // 0x14
	float m_V;       // 0x18
};

// SIZE 0x24
struct sScreenVertex2 {
	~sScreenVertex2() {}

	float m_X;       // 0x00
	float m_Y;       // 0x04
	float m_Z;       // 0x08
	float m_Rhw;     // 0x0c
	DWORD m_Colour;  // 0x10
	float m_U0;      // 0x14
	float m_v0;      // 0x18
	float m_U1;      // 0x1c
	float m_v1;      // 0x20
};

// cPolygon::m_type (names ours, from what RenderPolygon draws). UNSURE-NAME
enum eRenderPrimitive {
	tPrimTriangle,
	tPrimTriangleTwoTextures,
	tPrimQuad,
	tPrimQuadTwoTextures,
	tPrimScreenTriangle,
	tPrimScreenTriangleTwoTextures,
	tPrimScreenQuad,
	tPrimScreenQuadTwoTextures
};

// A triangle or quad handed to cDisplay::RenderPolygon. m_type: 0 triangle, 2 quad (3 / 4
// sPrimVertex, D3DFVF 0x142); 1 / 3 the same with two textures (sPrimitive2); 4 / 6 and 5 / 7 the
// same in screen space (z is turned into a depth and 1/z with the projection).
// SIZE 0x70
class cPolygon {
public:
	cPolygon() : m_Type(tPrimQuad), m_Flags(0) {}

	int m_Type;                  // 0x00
	eTransparencyType m_Blend;                 // 0x04 SetTransparency mode
	unsigned short m_Flags;      // 0x08 bit 7: m_texture is a raw texture slot
	short m_Priority;             // 0x0a UNSURE-NAME
	int m_Texture;               // 0x0c
	sPrimVertex m_Vertices[4];   // 0x10
};

// Layout of the two-texture types.
// SIZE 0x94
struct sPrimitive2 {
	int m_Type;                  // 0x00
	eTransparencyType m_Blend;                 // 0x04
	unsigned short m_Flags;      // 0x08
	short m_Priority;             // 0x0a UNSURE-NAME
	short m_Texture0;            // 0x0c
	short m_Texture1;            // 0x0e
	int m_Effect1;               // 0x10 map type of the second texture stage
	sPrimVertex2 m_Vertices[4];  // 0x14
};

// SIZE 0x44
struct sMatrixSlot {
	sMatrixSlot() : m_Valid(0) {}

	int m_Valid;       // 0x00
	float m_M[16];     // 0x04
};

// SIZE 0x40
struct sMatrix44 {
	float m_M[16];
};

// The display's transforms: the matrices, the projection's near / far values and the flag that says
// whether the products (5 = world * view, 6 = 5 * projection, 7 = 6 * viewport matrix 4) are current.
// SIZE 0x250
struct sDisplayTransforms {
	void Multiply(float* p_dst, const float* p_a, const float* p_b); // dst = a * b (does not use this)
	// UNSURE-NAME: invented helper name.
	void UpdateMatrixProducts()
	{
		if (m_ProductsValid == 0) {
			Multiply(m_Matrices[5].m_M, m_Matrices[1].m_M, m_Matrices[2].m_M);
			Multiply(m_Matrices[6].m_M, m_Matrices[5].m_M, m_Matrices[3].m_M);
			Multiply(m_Matrices[7].m_M, m_Matrices[6].m_M, m_Matrices[4].m_M);
			m_ProductsValid = 1;
		}
	}

	sMatrix44 m_Matrices[8]; // 0x000 4x4 matrices: 1 world, 2 view, 3 projection, 5 to 7 products
	float m_Identity[16];    // 0x200 identity matrix
	float m_Near;            // 0x240 projection near plane
	float m_Far;             // 0x244 projection far plane
	float m_ScreenScale;     // 0x248 projected size per unit (screen width / 640 * projection x)
	int m_ProductsValid;     // 0x24c matrix products need recomputing when 0
};

// What SetStreamSource / SetIndices / SetVertexShader take from a cD3DVertexBuffer.
struct sSurfaceInfo {
	intptr_t m_VertexBuffer;    // 0x00 gfx::VertexBuffer* (PORT: pointer-sized)
	int m_BaseVertexIndex; // 0x04
	int m_Stride;          // 0x08
	int m_Fvf;             // 0x0c
};

// Four floats copied as one block.
struct sFloat4 {
	float m_V[4];
};

// One of the display's 16 viewport slots, 0x1c bytes.
struct sViewportSlot {
	sViewportSlot() : m_Used(0) {}

	int m_Used;               // 0x00
	D3DVIEWPORT8 m_Viewport;  // 0x04
};

// Channel layout of a D3DFORMAT (the tail of sTextureEntry). The name is a guess.
// SIZE 0x20
class cTextureEntrySub {
public:
	void SetFormat(int p_format); // fills the channel masks for a D3DFORMAT

	// Largest green / alpha value of the format. Names not attested (UNSURE-NAME); the returned local is needed for the
	// reload order in 0x4da240.
	unsigned int GetGreenMax() const
	{
		unsigned int value = m_GMask >> m_GShift;
		return value;
	}
	unsigned int GetAlphaMax() const
	{
		unsigned int value = m_AMask >> m_AShift;
		return value;
	}

	unsigned char m_RBits; // 0x00 bits lost against 8
	unsigned char m_RShift; // 0x01
	unsigned char m_GBits;  // 0x02
	unsigned char m_GShift; // 0x03
	unsigned char m_bBits;  // 0x04
	unsigned char m_bShift; // 0x05
	unsigned char m_ABits;  // 0x06
	unsigned char m_AShift; // 0x07
	unsigned int m_RMask;   // 0x08
	unsigned int m_GMask;   // 0x0c
	unsigned int m_bMask;   // 0x10
	unsigned int m_AMask;   // 0x14
	int m_Bpp;              // 0x18
	int m_Bytes;            // 0x1c
};

struct sTextureEntry {
	int m_Format;               // 0x00 D3DFORMAT
	int m_Compressed;           // 0x04 set when chosen as a DXTn format
	cTextureEntrySub m_Sub;     // 0x08
};

// The vertex and index buffer objects are declared in D3D Buffers.h.


// One of the 32 Direct3D light slots of cDisplay. m_flags: bit 0 in use, bit 1
// requested on, bit 2 set when uploaded, bit 3 enabled on the device.
// SIZE 0x70
struct sLightSlot {
	sLightSlot() : m_Flags(0) {}

	void SetEnabled(int p_enable);
	void SwitchOn(); // defined with the code that uses it (D3D Lighting.cpp)
	// UNSURE-NAME
	void SetId(int p_id) { m_Id = p_id; }
	void SetFlags(unsigned short p_flags) { m_Flags = p_flags; }

	unsigned short m_Flags; // 0x00
	unsigned short m_Id;    // 0x02 index passed to SetLight / LightEnable
	float m_Range;          // 0x04
	D3DLIGHT8 m_Light;      // 0x08
};

// Six rates computed once a second by cDisplayCounters::UpdateStats (per elapsed unit of m_Frames).
// SIZE 0x18
struct sDisplayStats {
	float m_Rates[6];
};

// SIZE 0x08
struct sCounterPair {
	sCounterPair(); // inline, defined in D3D Renderer Setup.cpp (0x4abe90)

	unsigned int m_Count; // 0x00
	int m_Extra;        // 0x04 UNSURE-NAME
};

// Renderer counters (cDisplay::m_counters; UpdateStats turns them into the sDisplayStats rates). UNSURE-NAME
// What they count is not identified; the arrays have one entry per D3DRENDERSTATETYPE and per texture stage, at
// 0x000, and the copy taken at the last rate update at 0x5b0. The members must stay flat (a nested counters struct
// changes the constructor); the copy's first two counters stay unset.
// SIZE 0xb60
class cDisplayCounters {
public:
	cDisplayCounters() : m_Primitives(0), m_Frames(0) {}
	~cDisplayCounters(); // empty

	void UpdateStats(sDisplayStats* p_out);

	int m_Primitives;                  // 0x000 UNSURE-NAME
	int m_Frames;                  // 0x004. UNSURE-NAME
	sCounterPair m_StateCounts[0xac];   // 0x008. UNSURE-NAME
	sCounterPair m_StageCounts[8];     // 0x568. UNSURE-NAME
	sCounterPair m_TextureLoads;        // 0x5a8 UNSURE-NAME
	int m_LastPrimitives;                 // 0x5b0 copy of m_Primitives UNSURE-NAME
	int m_LastFrames;                 // 0x5b4 copy of m_Frames. UNSURE-NAME
	sCounterPair m_LastStateCounts[0xac];  // 0x5b8 copy of m_StateCounts. UNSURE-NAME
	sCounterPair m_LastStageCounts[8];     // 0xb18 copy of m_StageCounts. UNSURE-NAME
	sCounterPair m_LastTextureLoads;        // 0xb58 copy of m_TextureLoads UNSURE-NAME
};

// The light direction kept by the display; starts pointing down.
struct sDisplayLightDir : public Vector {
	sDisplayLightDir()
	{
		x = 0.0f;
		y = -1.0f;
		z = 0.0f;
	}

	sDisplayLightDir& operator=(const Vector& p_v)
	{
		Vector::operator=(p_v);
		return *this;
	}
};

// The current viewport rectangle in screen pixels, cached by cDisplay::SetViewRect.
// SIZE 0x20
struct sViewRect {
	sPoint m_Pos;      // 0x00 x, y
	sPoint m_Max;      // 0x08 x + width, y + height
	sPoint m_Size;     // 0x10 width, height
	sPoint m_HalfSize; // 0x18 half width, half height
};

// One of the four named (.AVI) textures of the display (CreateAVIVideoFile). Slot 0 stays pure.
// VTABLE: LEGORACERS2 0x5356f0
// SIZE 0x124
class cDisplayMovieTexture : public cBaseTexture {
public:
	cDisplayMovieTexture() : cBaseTexture(2) {}

	virtual int Initialise(const char*) { return 0; } // PORT: was pure (arrays of this class exist)
	virtual int Load();
	virtual void Update(); // VTable0x08
	virtual void Remove(); // 0x4ea440 (D3D Buffers.cpp)
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int IsAnimated() { return 1; } // VTable0x10
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void SetAnimationFrame(unsigned int) {} // VTable0x14
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int UsesDefaultSkyBox() { return 0; } // VTable0x18

	char m_MovieState[0x124 - 0x88]; // 0x88 UNSURE-NAME
};

struct sRenderStateNode;
struct sMaterial;

// VTABLE: LEGORACERS2 0x535554
// SIZE 0xc7f2c
class cDisplay : public cRenderer {
public:
	cDisplay();           // 0x4ab9e0
	float GetAmbientAlpha() { return m_DrawMaterial.Ambient.a; } // material ambient alpha
	float GetFade() { return m_CustomAlpha; }
	// No destructor of its own: the compiler-generated teardown of g_display runs the member arrays'.

	virtual int Init();                                                 // 0x000: 0x4ac130
	virtual void Shutdown();                                            // 0x004: 0x4ad060
	virtual int SetLoadingState(int p_mode);                                // 0x008: 0x4dbab0
	virtual int BeginRendering();                                         // 0x00c: 0x4dd130
	virtual void FinishRendering();                                         // 0x010: 0x4dd230
	// 0x014, 0x018: the base's empty defaults (0x4038d0)
	virtual void SetBackgroundColour(sColour4);                                 // 0x01c: 0x4ae5c0
	virtual int EraseBackSurface(int p_flags);                               // 0x020: 0x4dc9b0 clear (bit 3: by drawing a quad)
	virtual int DisplayBackSurface();                                          // 0x024: 0x4dfb20
	virtual void SetProjectionMatrix(float, float, float, float, float, int);                                         // 0x028: 0x4de2e0
	virtual void SetWorldMatrix(const Matrix*, const Vector*);                                         // 0x030: 0x4de080
	virtual void SetWorldMatrix(const Quaternion* p_rot, const Vector* p_pos);                                         // 0x02c: 0x4ddf30
	virtual void SetNoWorldMatrix();                                         // 0x034: 0x4de110
	virtual void SetViewMatrix(const Matrix*, const Vector*);                                         // 0x038: 0x4de160
	virtual void SetupLights(const Vector* p_pos, float p_range, int p_computeDir, cActiveLights& p_lights); // 0x03c: 0x4bf150 (D3D Lighting.cpp) PS2 SetupLights
	virtual void* GetGlobalLightDirection();                                        // 0x040: 0x4abef0
	virtual cVertexBuffer* CreateVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic); // 0x044
	virtual void FinaliseRenderGroup(cRenderGroup& p_group);                   // 0x048
	virtual void ProcessAndRenderGeometry(cRenderGroup& p_group);                   // 0x04c: 0x4dd460 draw an indexed mesh
	virtual void ProcessAndRenderGeometryNoSetup(cRenderGroup& p_group);                   // 0x050: 0x4dd900
	virtual int ProcessPoint(const float* p_in, float* p_out);          // 0x054: 0x4dd9f0
	virtual float GetProjectedSize(float p_a, float p_b);                   // 0x058: 0x4ddb30
	virtual void TransformVector(const float* p_in, float* p_out);            // 0x05c: 0x4ddb70
	virtual float TransformAndProject(const Vector* p_pos, float* p_out);                                         // 0x060: 0x4ddc00
	virtual float TransformProjectAndScale(const float* p_in, float* p_out);                                         // 0x064: 0x4ddce0
	virtual void CalculateMatrices();                                         // 0x068: 0x4abf00
	virtual int DoesMapTypeUseAlphaChannel(int p_value);                              // 0x06c: 0x4e1f20
	virtual int DoesMapTypeHaveCoordSet(int p_value);                              // 0x070: 0x4e1f50
	virtual int DoesMapTypeModifyVertices(int p_value);                              // 0x074: 0x4e1f80
	virtual int IsEffectAvailable(int p_a);                                   // 0x078: 0x406cd0 (out of line, folds with cDemoManager's `return 1`, ret 4)
	virtual int IsStencilBufferPresent();                                        // 0x07c: 0x4ac030
	virtual void CreateRenderSetup(cRenderGroup& p_group);                   // 0x080: 0x4e24f0 (apply the mesh's layers)
	virtual void CreateBumpMapDirections(cRenderGroup& p_group);                   // 0x084: 0x4de460 build bump map vectors
	virtual void SetStencilBuffer(int);                                         // 0x088: 0x4dee20
	virtual void SetStencilWrites(int);                                         // 0x08c: 0x4dee90
	virtual void SetStencilTestOp(unsigned int);                                         // 0x090: 0x4deed0
	virtual void SetStencilWriteOp(int, unsigned int, int);                                         // 0x094: 0x4deff0
	virtual void SetZBuffer(int);                                      // 0x098: 0x4dc7f0
	virtual void SetZBufferBias(unsigned int);                                         // 0x09c: 0x4dc8c0
	virtual void SetZBufferWriteOnly();                                         // 0x0a0: 0x4dc900
	virtual void SetSkyBoxClearsZBuffer(int);                                         // 0x0a4: 0x4dc960
	virtual int SkyBoxClearsZBuffer();                                         // 0x0a8: 0x4dc990
	// 0x0ac: the base's default (0x4abdd0, also folded into slot 0x164)
	virtual int CreateViewport(cRect p_viewport);                                    // 0x0b0: 0x4ae360 (find a free viewport slot)
	virtual void SetViewport(int p_index, cRect p_viewport);                             // 0x0b4: 0x4ae3d0
	virtual void SetCurrentViewport(int);                                      // 0x0b8: 0x4ae430
	virtual void DeleteViewport(int);                                      // 0x0bc: 0x4ae5a0
	virtual void SetMaterialColourOverride(sColour4 p_colour);                                         // 0x0c0: 0x4df190
	virtual void RemoveMaterialColourOverride();                                         // 0x0c4: 0x4df220
	virtual void SetTransparency(eTransparencyType);                                      // 0x0c8: 0x4dccc0
	virtual void SetTransparencyOverride(eTransparencyType);                                         // 0x0cc: 0x4df230
	virtual void RemoveTransparencyOverride();                                         // 0x0d0: 0x4df250
	virtual int CreateTexture(int p_mode, int p_id, unsigned int p_width, unsigned int p_height, unsigned int p_levels, int* p_out, unsigned int p_flag); // 0x0d4: 0x4d9f20
	virtual int CreateMipMaps(const char* p_name, const char* p_ext, cTGABitmap* p_image); // 0x0d8: 0x4da5e0 build and save the mip chain
	virtual int CreateNormalMap(const char* p_name, cTGABitmap* p_image);    // 0x0dc: 0x4db650 save a normal map
	virtual int UploadTexture(int p_id, cTGABitmap& p_source, int p_type, char* p_name); // 0x0e0: 0x4d9cb0 PS2 UploadTexture(int, cTGABitmap&, eMapType, const char*)
	virtual void RemoveTexture(int p_index);                              // 0x0e4: 0x4da1e0
	virtual int AreCubeTexturesAvailable();                                          // 0x0e8: 0x4aeb30 (device caps bit: texture format flag)
	virtual int UploadCubeTexture(int p_id, cTGABitmap& p_source, char* p_name, int p_mode); // 0x0ec: 0x4d9dc0 PS2 UploadCubeTexture(int, cTGABitmap&, const char*, int) (the 3rd argument is unused)
	virtual void SetRenderTarget(cTexture*);                                         // 0x0f0: 0x4dfd80
	virtual void RenderOverlay(sOverlayProps* p_sprite, cTextureBlends& p_blends); // 0x0f4: 0x4df260 draw a screen quad (PS2 RenderOverlay)
	virtual void RenderTerrain(cTerrain2* p_terrain);                      // 0x0f8: draw the terrain tiles
	virtual void GetTerrainGeometry(cTerrain2* p_terrain, Vector* p_out, const Vector* p_points, int p_count, cRenderGroup& p_group, int p_mode); // 0x0fc: build a mesh of the terrain under a set of points
	virtual cPrimitiveBuffer* CreatePrimitiveBuffer(ePrimitiveType p_type, int p_count);  // 0x100
	virtual void SetFog(int);                                         // 0x104: 0x4dc6e0
	virtual void SetFogColour(sColour3 p_colour);                                         // 0x108: 0x4dc740
	virtual void SetFogRange(int, int);                                         // 0x10c: 0x4dc790
	virtual unsigned int GetAdditionalVertexFlags(unsigned char p_flags);            // 0x110: 0x4aeb50
	virtual cTexture* GetTexture(int p_index);                        // 0x114: 0x4ac040
	virtual cBaseTexture* CreateAVIVideoFile(char* p_name, int p_load);        // 0x118: 0x4ea460 find or create one of the 4 named textures (.AVI)
	virtual void SetupTextureRedirection(int p_index, int p_value);                  // 0x11c: 0x4db900
	virtual int SetTextureCoordModifier(cTextureBlend* p_blend, int p_modifier);                                         // 0x120: 0x4dfd10
	virtual void SetRenderPipeline(eRenderPipeline p_mode);                               // 0x124: 0x4e0560 render-pass states
	virtual float GetCustomAlpha();                                      // 0x128: 0x4ac060
	virtual void SetCustomAlpha(float p_value);                          // 0x12c: 0x4ac070
	virtual void GetPerformanceStats(sDisplayStats* p_out);                     // 0x130: 0x4ac080
	virtual UINT GetMaxTextureSize();                                   // 0x134: 0x4ac0a0
	virtual void RenderLineList(const void*, int);                                         // 0x138: 0x4e02d0
	virtual void RenderTriangleList(const void*, int);                                         // 0x13c: 0x4e03d0
	virtual void RenderPolygon(cPolygon& p_poly);                       // 0x140: 0x4e0db0
	virtual void SetupParticleRendering(int, eTransparencyType, float, float);                                         // 0x144: 0x4df6b0
	void RenderVrParticle(cParticle& p_particle);                                      // PLUS: gfx/Vr.h
	virtual void RenderParticle(cParticle& p_particle);                                // 0x148: 0x4df7d0 PS2 RenderParticle
	virtual void RenderParticleSetup(cParticle& p_particle);                                // 0x14c: 0x4df6e0 PS2 RenderParticleSetup
	virtual void RenderShadowVolume(int);                                         // 0x150: 0x4dffb0
	virtual void RenderShadow();                                         // 0x154: 0x4e00d0
	virtual cVertexBuffer* GetShadowBuffer();                              // 0x158: 0x4ac0d0
	virtual int InitialisePlatformSpecificGeometry(cFile*, cModel*, int, int, int, int);              // 0x15c: 0x4ac0e0
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void DeletePlatformSpecificGeometry(cModel*) {}                                  // 0x160: 0x403930 (folded `ret 4`)
	virtual intptr_t GetPlatformSpecificGeometry(intptr_t, int, int); // PORT: pointer-sized                             // 0x164: 0x4abdd0
	virtual void SetMapTypeTransform(int, const Matrix*, const Vector*);                                         // 0x168: 0x4e18a0
	virtual UINT GetNumScreenResolutions();                                        // 0x16c: 0x4ad5a0
	virtual void GetScreenResolution(UINT p_mode, int* p_width, int* p_height, int* p_bpp, int* p_refresh); // 0x170: 0x4ad5c0
	virtual int SetScreenResolution(int p_width, int p_height, int p_bpp, int p_refresh); // 0x174: 0x4ad640
	virtual int UseHighResolutionTextures();                                          // 0x178: 0x4dc4c0
	virtual int FollowVerticalSync(); // PLUS
	int SwitchFullscreen(int p_full, int p_width, int p_height); // PLUS
	virtual void SetMirrored(int p_value);                              // 0x17c: 0x4ac0f0
	virtual void SetLoadingTexture(int p_value);                              // 0x180: 0x4ac100
	virtual eVideoRAMScheme GetVideoRAMScheme();                                          // 0x184: 0x4ac110
	virtual void SetVideoRAMScheme(eVideoRAMScheme p_value);                              // 0x188: 0x4dc510
	virtual int DegradeVideoRAMScheme();                                          // 0x18c: 0x4dc250
	virtual int UsesShadowVolumes();                                          // 0x190: 0x4aeb70
	virtual int GetTextureMemory();                                          // 0x194: 0x4aec60 (texture memory in MB)
	virtual int UsingHardwareTransformation();                                        // 0x198: 0x4ac120

	// UNSURE-NAME: invented helper name.
	cTextureBlends* GetPrimitiveBlends() { return &m_PrimitiveBlends; }

	void CheckNVidia();
	int CreateVertexBuffers();
	int MaskToBits(DWORD p_mask);
	int EnumAdapters();
	int FormatToBpp(D3DFORMAT p_format);
	int FindMode(int* p_width, int* p_height, int* p_bpp, int* p_refresh);
	void ResetStates();
	void SetRenderState(D3DRENDERSTATETYPE p_state, int p_value);
	void SetTextureStageState(DWORD p_stage, D3DTEXTURESTAGESTATETYPE p_type, DWORD p_value);
	void ResetTextureStages();                                          // 0x4ae010
	int ChooseDepthStencilFormat();                                                  // picks the depth/stencil format
	int SupportsMultiTexture(); // two adapter caps: no separate texture memories, 2+ stages. UNSURE-NAME
	int AllocateLight();
	void FreeLight(int p_id);
	void UploadLights();
	void SetAmbientColour(float* p_colour);
	void AddTextureFormat(int p_value);
	int CopyBitmapToTexture(cTexture* p_texture, cBitmap* p_source, int p_mode);
	void ExpandBitmapTo32Bit(cBitmap* p_source);
	int GetMipLevelCount(unsigned int p_a, unsigned int p_b);
	void ClampTextureSize(int* p_width, int* p_height, int p_unused);
	int SetupTexture(cTexture* p_texture, unsigned int p_width, unsigned int p_height, unsigned int p_levels, unsigned int p_flag1,
					 unsigned int p_byte, unsigned int p_flag2);
	int IsTextureFormatSupported(D3DFORMAT p_format);
	int ChooseTextureFormat(int p_flags, int p_compressed, int p_exact);
	int LockSurface(int p_rect, gfx::Surface* p_surface, D3DLOCKED_RECT* p_out);
	int UnlockSurface(gfx::Surface* p_surface);
	void ResizeBitmap(const cBitmap* p_src, cBitmap* p_dst);
	int BuildMipLevel(int p_level, cTGABitmap* p_image); // box-filter mip level p_level
	unsigned char FindNearestPaletteEntry(const unsigned char* p_palette, class cBGRA p_colour); // nearest palette entry
	int GetSurfaceDesc(D3DSURFACE_DESC* p_desc, gfx::Surface* p_surface);
	void CopyMipToSurface(int p_level, cBitmap* p_source, sTextureEntry* p_entry, D3DLOCKED_RECT* p_rect);
	void GetLightData(int p_id, D3DLIGHT8** p_out);
	void SetLightTransform(int p_id, const Vector* p_position, const Vector* p_direction, float p_range);
	sLightSlot* GetLightSlot(int p_id);
	float GetDirectionalLightIntensity();
	int CreateVideoTexture(cTexture* p_texture);
	void ReleaseDeviceResources();
	int ResizeBackBuffer(int p_width, int p_height); // PLUS: a window's new size
	void SetViewRect(const D3DVIEWPORT8* p_viewport);
	void SetGroupMaterial(cRenderGroup& p_group); // sets up the group's material
	void SetStageTextureTransform(cTextureBlend* p_ref, int p_stage);
	void UpdateBumpMapVertices(cRenderGroup* p_call);
	void ApplyMaterial(int p_index);
	unsigned char* AllocParticleVertices();
	void FlushParticles();
	void SetDrawFlags(sRenderEffects p_flags); // D3D Rendering.cpp, expanded in VTable0x4c
	void SetGeometry(cD3DVertexBuffer* p_source, cPrimitiveBuffer* p_indices); // D3D Rendering.cpp, both draw virtuals
	HRESULT DrawGroup(cRenderGroup* p_call, cPrimitiveBuffer* p_indices);      // D3D Rendering.cpp, VTable0x4c (2 sites)
	int ClipOverlay(sOverlayProps& p_props); // clips an overlay (PS2 cPS2Renderer::ClipOverlay); this unused
	// Sets the vertex stream (0 = none) and the vertex shader, skipping what is already set. Must stay a
	// header inline: it is both expanded and emitted out of line.
	// FUNCTION: LEGORACERS2 0x4e0d40
	void SetVertexStream(intptr_t p_buffer, int p_stride, int p_shader) // PORT: pointer-sized
	{
		if (p_buffer == 0) {
			m_StreamSource = 0;
			if (m_VertexShader != p_shader) {
				m_VertexShader = p_shader;
				gfx::GetDevice()->SetVertexShader(p_shader);
			}
		}
		else if (m_StreamSource != p_buffer) {
			m_StreamSource = p_buffer;
			gfx::GetDevice()->SetStreamSource(0, (gfx::VertexBuffer*) p_buffer, p_stride);
			if (m_VertexShader != p_shader) {
				m_VertexShader = p_shader;
				gfx::GetDevice()->SetVertexShader(p_shader);
			}
		}
	}
	void BindTexture(int p_slot); // bind texture slot p_slot to stage 0. UNSURE-NAME
	void SetClampedTexture(int p_value);
	void SetVertexFormat(int p_format, DWORD p_fvf);
	void SetStageTexture(int p_stage, int p_index);
	void SetUntexturedStages();
	int ValidateMaterial(sMaterial* p_material, cRenderGroup* p_group, int p_flag);
	int SupportsDotProduct3();
	void FlushTextureFactor(); // empty on PC (FOLDED; the render pass calls it)
	int GetTextureFactor();
	unsigned int GetInverseTextureFactor();
	void RefreshSkyBoxTextures();
	int EnumTextureFormats();
	int CreateSystemTexture(cTexture* p_texture, int p_flag);
	int RestoreDeviceResources();
	void SetLinearFiltering(int p_value);
	void SetupTerrainResources(int p_value);
	void WriteTerrainTile(char** p_cursor, sMapGrid* p_mip, int p_level, int* p_indexPos, int* p_vertexBase, int p_mode);

	// Vertex / index buffer management.
	int ReuseVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic, cD3DVertexBuffer* p_vertexBuffer);
	sD3DVertexBuffer* AllocateVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic);
	unsigned int GetFVF(unsigned int p_flags, int p_texCount); // FVF for the vertex flags
	int GetFVFVertexSize(unsigned int p_fvf);                             // vertex size of an FVF

	// 0x0004 - 0x04fc: cRenderer
	int m_AddressModes[16];                       // 0x04fc D3DTEXTUREADDRESS by texture tiling bits
	sDisplayTransforms m_Transforms;              // 0x053c
	sViewRect m_View;                             // 0x078c the current viewport rectangle
	// PORT: opaque, the calls go through gfx::Device
	void* m_pD3d;                                  // 0x07ac
	void* m_pDevice;                               // 0x07b0
	int m_Adapter;                                // 0x07b4 -1 = not chosen
	D3DPRESENT_PARAMETERS m_PresentParams;        // 0x07b8
	eVideoRAMScheme m_VideoRAMScheme;                   // 0x07ec
	DWORD m_BehaviorFlags;                        // 0x07f0 D3DCREATE_*
	int m_Fullscreen;                             // 0x07f4
	D3DDISPLAYMODE m_Mode;                        // 0x07f8
	D3DFORMAT GetModeFormat() { return m_Mode.Format; } // UNSURE-NAME
	int m_Bpp;                                    // 0x0808
	int m_Mirrored;                               // 0x080c
	int m_LoadingTexture;                               // 0x0810 texture index or -1
	UINT m_TextureMem;                            // 0x0814
	int m_AvailableVideoMem;                               // 0x0818 UNSURE-NAME
	DWORD m_TotalPhys;                            // 0x081c
	sAdapterInfo* m_pCurAdapter;                   // 0x0820
	sTextureEntry* m_TextureFormats[16];          // 0x0824 chosen entries of m_entries: [0-7] plain, [8-15] compressed
	sAdapterInfo m_Adapters[10];                  // 0x0864
	int m_numAdapters;                            // 0x38d4
	cTexture m_Textures[c_textures];              // 0x38d8
	int m_WhiteTexture;                           // 0x22cd8 4x4 white texture slot
	int m_TextureRedirection[c_textures];         // 0x22cdc
	int m_numEntries;                             // 0x2395c
	sTextureEntry m_Entries[0x40];                // 0x23960
	sViewportSlot m_Viewports[16];               // 0x24360 saved viewports
	int m_FullScreenViewport;                     // 0x24520
	int m_CurrentViewport;                        // 0x24524 index into m_viewports
	D3DMATERIAL8 m_DrawMaterial;                  // 0x24528 the material being drawn, as SetMaterial gets it (filled from
	                                              //   the cMaterial; Power is tested as bits). UNSURE-NAME
	DWORD m_VbUsage;                              // 0x2456c 0 or D3DUSAGE_WRITEONLY
	int m_StencilBufferPresent;                             // 0x24570
	int m_StencilBits;                             // 0x24574 UNSURE-NAME
	sFloat4 m_AmbientValues;                      // 0x24578; the ambient colour as floats
	char m_AmbientPadding[0x24598 - 0x24588];         // 0x24588 UNSURE-NAME
	D3DCOLOR m_AmbientColour;                     // 0x24598 D3DRS_AMBIENT (SetAmbientColour packs it from floats). UNSURE-NAME
	int m_TextureFactor;                             // 0x2459c UNSURE-NAME
	D3DMATERIAL8 m_Material;                       // 0x245a0 (Diffuse 0x245a0, Ambient 0x245b0 = the clear colour, ... Power 0x245e0)
	int m_MaterialDirty;                             // 0x245e4 UNSURE-NAME
	cDisplayCounters m_Counters;                       // 0x245e8
	cMaterialList m_MaterialList;                 // 0x25148
	enum { c_buffers = 9000 }; // PLUS: 5000 in the original; the front end shows every special vehicle
	enum { c_pools = 1024 };   // PLUS: 0x80 in the original; of 64 KB or more, so the heap is full first
	cD3DVertexBuffer m_VertexBufferObjects[c_buffers];    // 0x28768
	sD3DVertexBuffer m_VertexBuffers[c_pools];      // 0x8a1e8
	cD3DPrimitiveBuffer m_IndexBuffers[c_buffers];         // 0x8b3e8
	sD3DAlloc m_Allocs[0x40];                     // 0xc5d68
	unsigned int m_SkyBoxClearsZBuffer;           // 0xc6268
	int m_FillMode;                               // 0xc626c D3DFILL_SOLID, D3DFILL_WIREFRAME with "/wireframe"
	int m_SpecularEnabled;                        // 0xc6270
	int m_MaterialColourOverride;                             // 0xc6274
	D3DCOLORVALUE m_OverrideColour;               // 0xc6278 SetMaterialColourOverride's colour (0..1). UNSURE-NAME
	int m_TransparencyOverride;                             // 0xc6288
	eTransparencyType m_OverrideTransparency;     // 0xc628c
	sLightSlot m_Lights[32];                      // 0xc6290
	int m_numLights;                              // 0xc7090 highest used slot + 1
	sDisplayLightDir m_LightDir;                  // 0xc7094 direction the lighting comes from (VTable0x3c)
	int m_MapTransformsSet;                       // 0xc70a0
	sMatrixSlot m_MapTransforms[10];              // 0xc70a4 (the constructor clears 10, SetGroupMaterial 9)
	DWORD m_RenderStates[0xac];                   // 0xc734c cache, indexed by D3DRENDERSTATETYPE
	int m_StageTextures[8];                      // 0xc75fc cache: the texture slot bound to each stage
	intptr_t m_StreamSource;                      // 0xc761c PORT: pointer-sized
	int m_VertexShader;                           // 0xc7620
	DWORD m_StageStates[8][32];                   // 0xc7624 cache, [stage][D3DTEXTURESTAGESTATETYPE]
	int m_PrimVertexFormat;                       // 0xc7a24 vertex format of the last RenderPolygon primitive
	unsigned short m_DrawEffects;                 // 0xc7a28 flags of the draw call VTable0x4c is drawing
	char m_EffectsPadding[0xc7a2c - 0xc7a2a];         // 0xc7a2a UNSURE-NAME
	float m_CustomAlpha;                          // 0xc7a2c
	cDisplayMovieTexture m_MovieTextures[4];      // 0xc7a30
	int m_MovieTextureCount;                             // 0xc7ec0 UNSURE-NAME
	int m_Nvidia;                                 // 0xc7ec4 NVIDIA chip with a known device id
	int m_StencilUsedByContours;                  // 0xc7ec8; contour passes own the stencil buffer. UNSURE-NAME
	int m_ResourcesReleased;                             // 0xc7ecc UNSURE-NAME
	int m_ResourcesLoaded;                        // 0xc7ed0; device resources exist. UNSURE-NAME
	int m_CreateImmediately;                      // 0xc7ed4; set in the editor: create device objects at once. UNSURE-NAME
	int m_TerrainMaterial;                        // 0xc7ed8 material id of the terrain
	int m_numVertices;                            // 0xc7edc
	gfx::VertexBuffer* m_pTerrainVertexBuffer; // 0xc7ee0
	gfx::VertexBuffer* m_pTerrainProcessedBuffer; // 0xc7ee4
	cPrimitiveBuffer* m_pTerrainIndexBuffer;       // 0xc7ee8 index buffer of the terrain
	cVertexBuffer* m_pShadowBuffer;               // 0xc7eec shadow volume vertices (PS2 GetShadowBuffer)
	cPrimitiveBuffer* m_pShadowIndexBuffer;        // 0xc7ef0 index buffer of quads (3000 quads)
	int m_numParticleVertices;                    // 0xc7ef4
	gfx::VertexBuffer* m_pParticleVertexBuffer; // 0xc7ef8
	cPrimitiveBuffer* m_pParticleIndexBuffer;      // 0xc7efc index buffer of quads (512 quads)
	unsigned char* m_pParticleVertices;            // 0xc7f00 locked vertex data
	cTextureBlends m_PrimitiveBlends;             // 0xc7f04 (= cTextureBlends), constructor expanded
};

// Sets a render state if it changed. Must stay a header inline with an int value: the int -> DWORD conversion
// decides where calls to it are expanded.
// FUNCTION: LEGORACERS2 0x4adfe0
inline void cDisplay::SetRenderState(D3DRENDERSTATETYPE p_state, int p_value)
{
	if (m_RenderStates[p_state] != p_value) {
		m_RenderStates[p_state] = p_value;
		gfx::GetDevice()->SetRenderState(p_state, p_value);
	}
}

// The display instance at 0x58b140 (defined in D3D Renderer Setup.cpp; its constructor is 0x4ab9e0).
extern cDisplay g_display;

inline cDisplay* GetDisplay()
{
	return &g_display;
}

void BuildRotationMatrix(const Vector* p_angles, float* p_out); // 4x4 rotation matrix from Euler angles
void MultiplyMatrixInPlace(float* p_a, const float* p_b); // a = a * b (4x4 matrices)

// Out-of-line copy at 0x4ae310 (emitted after its first user, 0x4ae010).
// FUNCTION: LEGORACERS2 0x4ae310
inline void cDisplay::SetTextureStageState(DWORD p_stage, D3DTEXTURESTAGESTATETYPE p_type, DWORD p_value)
{
	DWORD* state = &m_StageStates[0][p_stage << 5 | p_type];
	if (*state != p_value) {
		*state = p_value;
		gfx::GetDevice()->SetTextureStageState(p_stage, p_type, p_value);
	}
}

// Depth / stencil formats to try for 16 bit and 32 bit colour depths, with their counts.
extern D3DFORMAT g_depthFormats16[6];
extern int g_numDepthFormats16;
extern D3DFORMAT g_depthFormats32[6];
extern int g_numDepthFormats32;

unsigned int GetChannelLostBits(unsigned int p_max);

extern const int g_d3dPrimitiveTypes[6];
extern gfx::Surface* g_savedRenderTarget;
extern D3DVIEWPORT8* g_savedViewport;
extern HRESULT g_createDeviceResult;
extern HRESULT g_createCubeTextureResult;

#endif // DISPLAY_H
