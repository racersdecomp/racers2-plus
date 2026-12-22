#ifndef SKIDMARK_H
#define SKIDMARK_H

#include "Engine/Render/Particles.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Texture UV.h"
#include "Engine/Render/BGRA.h"

// Unit 0x479ba0 - 0x47a9c0: the skidmark effect ("MaxQuads in Skidmark should be power of 2.").
// A skidmark is a ribbon of quads laid behind a wheel; each quad is uploaded to a vertex buffer
// and drawn through the renderer. Names are guesses.

// One quad as uploaded to the vertex buffer.
// SIZE 0x64
struct sSkidQuad {
	int SetQuad(cRenderGroup* p_mesh); // PS2 SetQuad(cRenderGroup*)

	int m_Id;               // 0x00 first vertex index
	Vector m_Pos[4];         // 0x04
	cBGRA m_Color[4];   // 0x34
	cTextureUV m_Uv[4];        // 0x44
};

class cEffectSkidmarks;

// One segment of a ribbon.
// SIZE 0x50
struct cWheelTrack {
	cWheelTrack(); // 0x479e80

	void Close();
	int CalculateDirections(const Vector& p_pos, const Vector& p_dir, Vector& p_side, Vector& p_delta);
	void Open(float p_width, const Vector* p_pos, int p_unused, const cBGRA* p_color, cEffectSkidmarks* p_skid);
	int GenerateStrip(sSkidQuad& p_quad, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_color, cEffectSkidmarks* p_skid);

	float TrackWidth;      // 0x00
	Vector Position[2];  // 0x04 (PS2 Position Vector[2]) left, right edge of the last quad
	cBGRA Colour; // 0x1c
	Vector Pos;       // 0x20 last position
	Vector Side;       // 0x2c
	Vector Dir;      // 0x38
	int InUse;       // 0x44
	int QuadIndex;        // 0x48
	float TextureCoord;        // 0x4c
};

// Assigning through an int parameter loads the whole dword before the word store.
// UNSURE-NAME: invented helper name.
inline void SetStageTexture(cTextureBlend* p_stage, int p_tex)
{
	p_stage->TextureIndex = (short) p_tex;
}

// Kind of trail (PS2 eTrailType): picks the textures and the ribbon shape.
enum eTrailType {
	tTyreSkidmarks = 0,
	tCorkScrewTrail = 1,
	tIceCracks = 2
};

// VTABLE: LEGORACERS2 0x533100
class cEffectSkidmarks : public cEffectRenderer {
public:
	cEffectSkidmarks(eTrailType p_type, int p_maxQuads, int p_capacity); // 0x47a2d0

	void Initialise();        // 0x47a3f0 initialise
	int Update();         // VTable0x04: 0x47a8d0 update: counts frames
	void Render();        // VTable0x08: 0x47a8e0 draw
	void RenderDirectly(void* p_a); // 0x47a920 draw (cork)
	void Shutdown();        // 0x47a6d0 shut down

	void Reset(); // after the effects manager's init (not decompiled)

	int GetNewQuadIndex();
	int StartSkidmark(float p_life, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_colour);
	int GetRealNumQuads(); // PS2 name: min(counter, max quads)
	void AddSkidmark(int p_index, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_color);
	void CloseSkidmark(int& p_index);
	float GetTextureAspectRatio();
	int IsInitialised() const;

	cWheelTrack* WheelTracks; // 0x04
	int WheelTracksNum;           // 0x08
	int QuadsNum;        // 0x0c
	int MaxQuads;       // 0x10
	int MaxWheelTracks;       // 0x14
	int QuadsWarper;           // 0x18
	cRenderGroup* pRenderGroup; // 0x1c (PS2 pRenderGroup)
	int MaterialIndex;            // 0x20
	int Textures[2];    // 0x24 (PS2 Textures int[2])
	eTrailType Type;    // 0x2c
	int RenderFrameCounter;          // 0x30
	void ResetQuad(int p_index, const Vector& p_pos); // PS2, unreferenced (no PC code)
public: // PS2 method names
};

int IsPower2(int p_n); // PS2 name

#endif // SKIDMARK_H
