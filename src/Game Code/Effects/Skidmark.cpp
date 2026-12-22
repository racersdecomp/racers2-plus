#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Skidmark.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Core/Debug Handling.h"
#include <new.h>
#include <math.h>

// Static initialiser: 0x479bb0 (2 pi, from maths.h).

// FUNCTION: LEGORACERS2 0x479bc0
int sSkidQuad::SetQuad(cRenderGroup* p_mesh)
{
	Vector edge = Vector(m_Pos[3].x - m_Pos[0].x, m_Pos[3].y - m_Pos[0].y, m_Pos[3].z - m_Pos[0].z);
	if (edge.GetLengthSquared() < 0.0001f) {
		return 0;
	}

	cVertexBuffer* vb = p_mesh->FUN_inline_GetVertices();
	int bytes = m_Id << 2;
	if (!vb->Open(bytes, 4, 1, 0)) {
		return 0;
	}
	vb->SetVertex(bytes);

	const Vector* pos = m_Pos;
	const cTextureUV* uv = m_Uv;
	const cBGRA* color = m_Color;
	for (int i = 4; i != 0; i--) {
		vb->SetVector(*pos);
		vb->SetColour(*color);
		vb->SetTextureCoord(0, *uv);
		vb->SetNextVertex();
		color++;
		pos++;
		uv++;
	}
	vb->Close(1);
	return 1;
}

// FUNCTION: LEGORACERS2 0x479ca0
int cWheelTrack::CalculateDirections(const Vector& p_pos, const Vector& p_dir, Vector& p_side, Vector& p_delta)
{
	p_delta = p_pos;
	p_delta -= Pos;
	float x = (p_dir.z * p_delta.y) - (p_delta.z * p_dir.y);
	float y = (p_delta.z * p_dir.x) - (p_dir.z * p_delta.x);
	p_side.z = (p_delta.x * p_dir.y) - (p_dir.x * p_delta.y);
	p_side.x = x;
	p_side.y = y;
	float len = (float) sqrt((y * y + p_side.z * p_side.z) + x * x); // PORT: grouped as the original
	if (len < 0.0001f) {
		return 0;
	}
	len = 1.0f / len;
	x = len * x;
	p_side.x = x;
	y = len * y;
	p_side.y = y;
	p_side.z = len * p_side.z;
	float half = TrackWidth * 0.5f;
	float hx = x;
	float hy = y;
	p_side.x = hx * half;
	p_side.y = hy * half;
	p_side.z = p_side.z * half;
	if (Side.x * Side.x + Side.y * Side.y + Side.z * Side.z < 0.00001f) {
		Position[0] = Pos;
		Position[1] = Pos;
		Position[0] -= p_side;
		Position[1] += p_side;
	}
	Pos = p_pos;
	Side = p_side;
	Dir = p_delta;
	return 1;
}

// FUNCTION: LEGORACERS2 0x479e80
cWheelTrack::cWheelTrack()
{
	TrackWidth = 0.0f;
	Position[0] = Vector(0.0f, 0.0f, 0.0f);
	Position[1] = Vector(0.0f, 0.0f, 0.0f);
	Colour = cBGRA(0, 0, 0, 0);
	Pos = Vector(0.0f, 0.0f, 0.0f);
	Side = Vector(0.0f, 0.0f, 0.0f);
	Dir = Vector(0.0f, 0.0f, 0.0f);
	InUse = 0;
	QuadIndex = 0;
	TextureCoord = 0.0f;
}

// FUNCTION: LEGORACERS2 0x479f30
void cWheelTrack::Open(float p_width, const Vector* p_pos, int p_unused, const cBGRA* p_color, cEffectSkidmarks* p_skid)
{
	TrackWidth = p_width;
	Position[0] = *p_pos;
	Position[1] = *p_pos;
	Colour = *p_color;
	Pos = *p_pos;
	Side = Vector(0.0f, 0.0f, 0.0f);
	InUse = 1;
	Dir = Vector(0.0f, 0.0f, 0.0f);
	QuadIndex = p_skid->GetNewQuadIndex();
}

// A texture coordinate pair built in place (the original builds each one in a stack temporary).
struct sSkidUVC : public cTextureUV {
	sSkidUVC(float p_u, float p_v)
	{
		U = p_u;
		V = p_v;
	}
};

// FUNCTION: LEGORACERS2 0x47a000
int cWheelTrack::GenerateStrip(sSkidQuad& p_quad, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_color, cEffectSkidmarks* p_skid)
{
	Vector delta;
	Vector side;
	p_quad.m_Id = QuadIndex;
	if (!CalculateDirections(p_pos, p_dir, side, delta)) {
		return 0;
	}
	float dist = delta.GetLength();
	float t = dist / TrackWidth * p_skid->GetTextureAspectRatio() + TextureCoord;
	p_quad.m_Pos[0] = Position[0];
	p_quad.m_Pos[1] = Position[1];
	p_quad.m_Pos[2] = p_pos;
	p_quad.m_Pos[3] = p_pos;
	p_quad.m_Pos[2] -= side;
	p_quad.m_Pos[3] += side;
	p_quad.m_Color[0] = Colour;
	p_quad.m_Color[1] = Colour;
	p_quad.m_Color[2] = p_color;
	p_quad.m_Color[3] = p_color;
	p_quad.m_Uv[0] = sSkidUVC(0.0f, TextureCoord);
	p_quad.m_Uv[1] = sSkidUVC(1.0f, TextureCoord);
	p_quad.m_Uv[2] = sSkidUVC(0.0f, t);
	p_quad.m_Uv[3] = sSkidUVC(1.0f, t);
	if ((p_skid->RenderFrameCounter & 3) == 0) {
		Position[1] = p_quad.m_Pos[3];
		Position[0] = p_quad.m_Pos[2];
		Colour = p_quad.m_Color[2];
		TextureCoord = t;
		QuadIndex = p_skid->GetNewQuadIndex();
		return 1;
	}
	p_quad.m_Id = QuadIndex;
	return 1;
}

// FUNCTION: LEGORACERS2 0x47a200
void cWheelTrack::Close()
{
	TrackWidth = 0.0f;
	Position[0] = Vector(0.0f, 0.0f, 0.0f);
	Position[1] = Vector(0.0f, 0.0f, 0.0f);
	Pos = Vector(0.0f, 0.0f, 0.0f);
	Side = Vector(0.0f, 0.0f, 0.0f);
	Dir = Vector(0.0f, 0.0f, 0.0f);
	Colour = cBGRA(0, 0, 0, 0);
	InUse = 0;
	QuadIndex = 0;
}

// FUNCTION: LEGORACERS2 0x47a2b0
int IsPower2(int p_value)
{
	if (p_value == 0) {
		return 1;
	}
	while ((p_value & 1) == 0) {
		p_value >>= 1;
	}
	return (p_value & ~1) == 0;
}

// FUNCTION: LEGORACERS2 0x47a2d0
cEffectSkidmarks::cEffectSkidmarks(eTrailType p_type, int p_maxQuads, int p_capacity)
	: Type(p_type)
{
	RenderFrameCounter = 0;
	MaxWheelTracks = p_capacity;
	WheelTracksNum = 0;
	QuadsNum = 0;
	MaxQuads = p_maxQuads;
	QuadsWarper = p_maxQuads - 1;
	WheelTracks = 0;
	pRenderGroup = 0;
	if (!IsPower2(p_maxQuads)) {
		Fatal("MaxQuads in Skidmark should be power of 2.");
	}
}

// Clear the counters and fill the vertex buffer with zeroed vertices.
// FUNCTION: LEGORACERS2 0x47a330
void cEffectSkidmarks::Reset()
{
	WheelTracksNum = 0;
	QuadsNum = 0;
	cVertexBuffer* vb = pRenderGroup->FUN_inline_GetVertices();
	int count = MaxQuads * 4;
	if (vb->Open(0, count, 1, 0) == 1) {
		vb->SetVertex(0);
		for (int i = count; i > 0; i--) {
			Vector pos;
			pos.x = 0;
			pos.y = 0;
			pos.z = 0;
			vb->SetVector(pos);
			cBGRA color;
			color.Blue = 0;
			color.Green = 0;
			color.Red = 0;
			color.Alpha = 0;
			vb->SetColour(color);
			cTextureUV uv;
			uv.U = 0;
			uv.V = 0;
			vb->SetTextureCoord(0, uv);
			vb->SetNextVertex();
		}
		vb->Close(1);
	}
}

#include "Engine/Core/Timer bars.h"
#include "Engine/Render/Texture UV.h"

// Initialise the effect: the segment pool, the material, the texture(s), and the mesh with its
// vertex buffer (4 vertices per quad) and index buffer (6 indices per quad).
// FUNCTION: LEGORACERS2 0x47a3f0
void cEffectSkidmarks::Initialise()
{
	if (IsInitialised() != 0) {
		Fatal("Skidmark Effects already initialised.");
	}

	WheelTracks = new cWheelTrack[MaxWheelTracks];
	QuadsNum = 0;
	WheelTracksNum = 0;

	cShadeProps desc;
	desc.m_Diffuse = cRGBA(0, 0, 0, 0);
	desc.m_Ambient = cRGBA(0, 0, 0, 0);
	desc.m_Specular = cRGBA(0, 0, 0, 0);
	desc.m_Emissive = 0.0f;
	desc.m_Opacity = 1.0f;
	desc.m_Blend = tSubtractiveColour;
	desc.m_Power = 0.0f;
	MaterialIndex = gpRenderer->LoadMaterial(desc, 0);

	switch (Type) {
	case tIceCracks:
		Textures[0] = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\Ice_Cracks\\IceCracks.tga", tMapTypeBase, -1, 1, 1);
		break;
	case tCorkScrewTrail:
		Textures[0] = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\CorkScrew_Furrow_01.tga", tMapTypeBase, -1, 1, 1);
		Textures[1] = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\CorkScrew_Furrow_02.tga", tMapTypeBase, -1, 1, 1);
		break;
	case tTyreSkidmarks:
		Textures[0] = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\Roadmarks\\Skidmark1.tga", tMapTypeBase, -1, 1, 1);
		break;
	}

	pRenderGroup = new cRenderGroup;
	int numVerts = MaxQuads * 4;
	int numIndices = MaxQuads * 6;
	pRenderGroup->pVertexBuffer = cRenderer::Instance()->CreateVertexBuffer(0xd, numVerts, 1, 1);
	pRenderGroup->pPrimitiveBuffer = cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleListPrimitive, numIndices);
	pRenderGroup->FUN_inline_SetMaterial(MaterialIndex);
	pRenderGroup->FUN_inline_SetFlag(0x40);
	pRenderGroup->FUN_inline_SetFlag(1);
	pRenderGroup->FUN_inline_GetLayers()->FUN_inline_Reset(1);
	pRenderGroup->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, Textures[0], 0, 3);

	short pattern[6] = {0, 1, 2, 2, 1, 3};
	cPrimitiveBuffer* indices = pRenderGroup->FUN_inline_GetIndices();
	if (indices->Open(0, 0, 1) == 1) {
		unsigned short* index = indices->m_pVertexIndices;
		for (int i = 0; i < MaxQuads; i++) {
			int base = i * 4;
			for (int corner = 0; corner < 6; corner++) {
				*index++ = base + pattern[corner];
			}
		}
		indices->Close(1, 1);
	}

	Reset();
	cRenderer::Instance()->FinaliseRenderGroup(*pRenderGroup);
}

// FUNCTION: LEGORACERS2 0x47a6d0
void cEffectSkidmarks::Shutdown()
{
	if (!IsInitialised()) {
		Fatal("Skidmark Effect already shut down.");
	}
	delete pRenderGroup;
	pRenderGroup = 0;
	switch (Type) {
	case tTyreSkidmarks:
		gpRenderer->UnloadTexture(Textures[0], 1);
		break;
	case tCorkScrewTrail:
		gpRenderer->UnloadTexture(Textures[1], 1);
		gpRenderer->UnloadTexture(Textures[0], 1);
		break;
	case tIceCracks:
		gpRenderer->UnloadTexture(Textures[0], 1);
		break;
	}
	gpRenderer->UnloadMaterial(MaterialIndex);
	delete WheelTracks;
	WheelTracks = 0;
}

// FUNCTION: LEGORACERS2 0x47a770
int cEffectSkidmarks::GetNewQuadIndex()
{
	return QuadsWarper & QuadsNum++;
}

// FUNCTION: LEGORACERS2 0x47a780
int cEffectSkidmarks::StartSkidmark(float p_life, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_colour)
{
	int used = WheelTracksNum;
	int i;
	for (i = 0; i < used; i++) {
		if (WheelTracks[i].InUse == 0) {
			WheelTracks[i].Open(p_life, &p_pos, (int) (intptr_t) &p_dir, /* PORT: unused */ &p_colour, this);
			return i;
		}
	}
	if (used >= MaxWheelTracks) {
		return -1;
	}
	WheelTracks[used].Open(p_life, &p_pos, (int) (intptr_t) &p_dir, /* PORT: unused */ &p_colour, this);
	WheelTracksNum++;
	return used;
}

// FUNCTION: LEGORACERS2 0x47a810
int cEffectSkidmarks::GetRealNumQuads()
{
	int n = QuadsNum;
	if (n > MaxQuads) {
		n = MaxQuads;
	}
	return n;
}

// FUNCTION: LEGORACERS2 0x47a820
void cEffectSkidmarks::AddSkidmark(int p_index, const Vector& p_pos, const Vector& p_dir, const cBGRA& p_color)
{
	sSkidQuad quad;
	if (gpRenderer->GetDetailLevel() > 5 && p_index >= 0) {
		if (WheelTracks[p_index].GenerateStrip(quad, p_pos, p_dir, p_color, this)) {
			if (quad.SetQuad(pRenderGroup)) {
				int n = GetRealNumQuads();
				pRenderGroup->FUN_inline_SetNumPrims(n * 2);
				pRenderGroup->FUN_inline_SetNumVertices(n << 2);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x47a8a0
void cEffectSkidmarks::CloseSkidmark(int& p_index)
{
	if (p_index >= 0) {
		WheelTracks[*&p_index].Close();
		p_index = -1;
	}
}

// FUNCTION: LEGORACERS2 0x47a8d0
int cEffectSkidmarks::Update()
{
	RenderFrameCounter++;
	return 1;
}

// FUNCTION: LEGORACERS2 0x47a8e0
void cEffectSkidmarks::Render()
{
	if (pRenderGroup->NumFaces > 0) { // PS2 NumFaces: unsigned short
		cRenderCache* drawer = gpRenderer->Caches[0];
		cRenderCache* drawer2 = drawer;
		int n = drawer2->m_TableSize - 1;
		int sh = drawer->m_Shift;
		cRenderer* renderer = gpRenderer;
		renderer->Caches[0]->Add(tEffectRenderer, 0, this, n << sh);
	}
}

// FUNCTION: LEGORACERS2 0x47a920
void cEffectSkidmarks::RenderDirectly(void*)
{
	gpRenderer->SetNoWorldMatrix();
	gpRenderer->ProcessAndRenderGeometry(*pRenderGroup);
	if (Type == tCorkScrewTrail) {
		int* material = (int*) gpRenderer->GetMaterial(pRenderGroup->FUN_inline_GetMaterial());
		material[0x12] = 2;
		FUN_inline_SetStageTex(&pRenderGroup->FUN_inline_GetLayers()->Blends[0], Textures[1]);
		gpRenderer->ProcessAndRenderGeometry(*pRenderGroup);
		material[0x12] = 6;
		FUN_inline_SetStageTex(&pRenderGroup->FUN_inline_GetLayers()->Blends[0], Textures[0]);
	}
}

// FUNCTION: LEGORACERS2 0x47a990
float cEffectSkidmarks::GetTextureAspectRatio()
{
	switch (Type) {
	case tTyreSkidmarks:
		return 4.0f;
	case tCorkScrewTrail:
		return 4.0f;
	case tIceCracks:
		return 1.0f;
	}
	return 1.0f;
}

// FUNCTION: LEGORACERS2 0x47a9b0
int cEffectSkidmarks::IsInitialised() const
{
	return WheelTracks != 0;
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cEffectSkidmarks::ResetQuad is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cEffectSkidmarks::ResetQuad(int p_index, const Vector& p_pos)
{
	ForceGameObjectLinking();
}
