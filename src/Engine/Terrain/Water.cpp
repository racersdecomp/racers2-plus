#include "Engine/Render/BGRA.h"
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Terrain/Water.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Render/Camera.h"
#include "Engine/Core/Memory Operations.h"
#include "Engine/Core/Net Sim.h"
#include "Engine/Core/Random.h"
#include "Engine/Terrain/Water Courses.h"
#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// Compilation unit 0x4f6f50 - 0x4f8450. 0x4f6f50 (jmp thunk) / 0x4f6f60: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI, from maths.h. Not annotated.
// 0x4f71c0 is cWaterSheet's scalar deleting destructor (not annotated). 0x4f8260 (jmp thunk) /
// 0x4f8270 is the static initialiser of gRegisterWaterSheet.

// FUNCTION: LEGORACERS2 0x4f6f70
cWaterSheet::cWaterSheet(sInitWaterSheet* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
	if (cRenderer::Instance()->GetDetailLevel() <= 3) {
		if (m_Desc.m_GridW > 1 && m_Desc.m_GridH > 1) {
			m_Desc.m_GridW--;
			m_Desc.m_GridH--;
			m_Desc.m_WaveSpeed *= 0.5f;
		}
	}
	else if (cRenderer::Instance()->GetDetailLevel() > 9 && m_Desc.m_GridW < 4 && m_Desc.m_GridH < 4) {
		m_Desc.m_GridW++;
		m_Desc.m_GridH++;
		m_Desc.m_WaveSpeed *= 2.0f;
	}

	int w = 1 << (m_Desc.m_GridW + 3);
	m_RowShift = 0;
	m_Desc.m_GridH = (1 << (m_Desc.m_GridH + 3)) + 1;
	m_Desc.m_GridW = w;
	m_DropCounter = m_Desc.m_DropInterval;
	m_numSamples = m_Desc.m_GridH * w;
	m_ColumnMask = w - 1;
	m_GridAspect = (float) w / (float) m_Desc.m_GridH;
	while (!(w & 1)) {
		w >>= 1;
		m_RowShift++;
	}

	m_SheetSizeX = p_desc->m_SizeX;
	m_UScale = p_desc->m_UScale / p_desc->m_SizeX;
	m_SheetSizeZ = p_desc->m_SizeZ;
	m_VScale = p_desc->m_vScale / p_desc->m_SizeZ;
	float half = __max(m_SheetSizeX, m_SheetSizeZ) * 0.5f;
	m_Radius = sqrt(half * half * 2.0f);
	for (int i = 0; i < 4; i++) {
		m_numIndices[i] = 0;
		m_numVertices[i] = 0;
		m_IndexBuffers[i] = 0;
	}

	m_pSamples = 0;
	m_pVertexBuffer = 0;
	m_pRenderGroup = 0;
	m_Lod = -1;
}

// SYNTHETIC: LEGORACERS2 0x4f71c0
// cWaterSheet::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4f71e0
cWaterSheet::~cWaterSheet()
{
}

// FUNCTION: LEGORACERS2 0x4f71f0
void cWaterSheet::InitialiseObject()
{
	cObject::InitialiseObject();
	int i;
	for (i = 0; i < 4; i++) {
		m_numIndices[i] = (((m_Desc.m_GridW >> i) * 2 + 1) * ((m_Desc.m_GridH - 1) >> i));
		m_numVertices[i] = ((((m_Desc.m_GridH - 1) >> i) + 1) * (m_Desc.m_GridW >> i));
		m_IndexBuffers[i] = gpRenderer->CreatePrimitiveBuffer(tTriangleStripPrimitive, m_numIndices[i]);
		if (m_IndexBuffers[i] && m_IndexBuffers[i]->Open(0, 0, 1) == 1) {
			m_IndexBuffers[i]->SetRectangleStripIndices(m_Desc.m_GridW >> i, ((m_Desc.m_GridH - 1) >> i) + 1);
			m_IndexBuffers[i]->Close(1, 1);
		}
	}

	m_pSamples = (sWaterSheetSample*) operator new(m_numSamples << 3);
	MemSet(m_pSamples, 0, m_numSamples << 3);
	m_Desc.m_Material.m_TransparencyType = m_Desc.m_Material.m_Transparency < 0.01f ? tNotTransparent : tAdditiveAlpha;
	m_MaterialId = gpRenderer->LoadMaterial(m_Desc.m_Material, 1);
	m_pRenderGroup = new cRenderGroup;
	m_SecondTextureId = -1;
	m_TextureId = -1;
	m_pVertexBuffer = gpRenderer->CreateVertexBuffer(0xf, m_numVertices[0], 1, 1);
	m_pVertexBuffer->SetDirectAccess(1);
	m_pRenderGroup->SetVertices(m_pVertexBuffer);
	m_pRenderGroup->SetIndices(m_IndexBuffers[0]);
	m_pRenderGroup->SetNumPrims(m_numIndices[0] - 2);
	m_pRenderGroup->SetNumVertices(m_numVertices[0]);
	m_TextureId = gpRenderer->LoadTexture(m_Desc.m_TextureName.Name, tMapTypeBase, -1, 1, 1);
	m_pRenderGroup->SetMaterial(m_MaterialId);
	m_pRenderGroup->TextureBlends.Reset(1);
	m_pRenderGroup->TextureBlends.AddLayer(0, m_TextureId, 0, 3);

	if (m_Desc.m_ReflectStrength < 0.05f) {
		m_Desc.m_SecondTextureName.Name[0] = 0;
	}

	if (m_Desc.m_SecondTextureName.Name[0] != 0) {
		m_SecondTextureId = gpRenderer->LoadTexture(m_Desc.m_SecondTextureName.Name, tMapTypeReflect, m_TextureId, 1, 1);
		m_pRenderGroup->TextureBlends.AddLayer(9, m_SecondTextureId, 1, 0);
		m_pRenderGroup->TextureBlends.AddLayer(6, -1, 0, 0);
	}
	else {
		m_Desc.m_ReflectStrength = 1.0f;
	}

	gpRenderer->FinaliseRenderGroup(*m_pRenderGroup);
	for (i = 0; i < 0x100; i++) {
		m_AlphaTable[i] = (unsigned char) FloatToInt((float) ((i * i) >> 8) * m_Desc.m_ReflectStrength);
	}

	for (i = 0; i < (int) cAtomPhysics::PhysicsFPS; i++) {
		m_NeedsUpdate = 1;
		UpdateObject(0.0f);
	}
}

// FUNCTION: LEGORACERS2 0x4f75c0
void cWaterSheet::ShutDownObject()
{
	if (!GetControl().GetNeedsIniting()) {
		gpRenderer->UnloadTexture(m_SecondTextureId, 1);
		gpRenderer->UnloadTexture(m_TextureId, 1);
		m_pRenderGroup->pPrimitiveBuffer = 0;
		delete m_pRenderGroup;
		m_pRenderGroup = 0;
		gpRenderer->UnloadMaterial(m_MaterialId);
		if (m_pSamples) {
			delete m_pSamples;
		}

		m_pSamples = 0;
		cPrimitiveBuffer** p = &m_IndexBuffers[3];
		for (int i = 4; i != 0; i--, p--) {
			if (*p) {
				(*p)->Delete();
				*p = 0;
			}
		}
	}

	cObject::ShutDownObject();
}

// STAND-IN, size fitted: PS2 cWaterSheet::GetObjectSize is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
int cWaterSheet::GetObjectSize()
{
	return sizeof(*this);
}

// FUNCTION: LEGORACERS2 0x4f7690
void cWaterSheet::Drop()
{
	unsigned int bits;
	if (m_GridAspect > 2.0f) {
		bits = 1;
	}
	else if (m_GridAspect < 0.5f) {
		bits = 0;
	}
	else {
		cRandom* rnd = cRandom::GetRandomWrapper();
		bits = rnd->m_Int1.Next();
	}

	int x;
	int y;
	if ((bits & 1) != 0) {
		cRandom* rnd = cRandom::GetRandomWrapper();
		int cols = m_Desc.m_GridW;
		float range = (float) cols - 3.1f;
		x = FloatToInt((rnd->m_Float1.Next01()) * range + 1.1f);
		y = 2;
	}
	else {
		x = 2;
		cRandom* rnd = cRandom::GetRandomWrapper();
		int rows = m_Desc.m_GridH;
		float range = (float) rows - 3.1f;
		y = FloatToInt(rnd->m_Float1.GetScaledRand(range) + 1.1f);
	}

	int row = y - 1;
	m_pSamples[(row << m_RowShift) + x - 1].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(row << m_RowShift) + x].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(row << m_RowShift) + x + 1].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(y << m_RowShift) + x - 1].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(y << m_RowShift) + x].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(y << m_RowShift) + x + 1].m_Velocity -= m_Desc.m_DropStrength;
	row = y + 1;
	m_pSamples[(row << m_RowShift) + x - 1].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(row << m_RowShift) + x].m_Velocity -= m_Desc.m_DropStrength;
	m_pSamples[(row << m_RowShift) + x + 1].m_Velocity -= m_Desc.m_DropStrength;
}

// FUNCTION: LEGORACERS2 0x4f78b0
int cWaterSheet::UpdateObject(float p_time)
{
	if (m_NeedsUpdate != 0 || NetSim()) { // PLUS: m_NeedsUpdate is set by drawing
		m_NeedsUpdate = 0;
		if (gpRenderer->GetDetailLevel() > 2) {
			SubFrame::Track(&m_pSamples[0].m_Height, m_numVertices[0], 0.0f, sizeof(sWaterSheetSample) / sizeof(float)); // PLUS
			SubFrame::Touch(&m_Lod, -1); // PLUS: the vertices
			int w = m_Desc.m_GridW;
			if (m_Desc.m_DropInterval != 0) {
				m_DropCounter++;
				if (m_DropCounter >= m_Desc.m_DropInterval) {
					m_DropCounter = 0;
					Drop();
				}
			}

			m_AverageHeight = 0.0f;

			// One wave step over the grid: first row, middle rows (interior cells through a walking
			// pointer), last row. The rows and columns wrap around.
			int x;
			int y;
			// The first cell's column must stay a named local, and the loop bound below the member.
			int left = 0;
			StepCell(left, 0, w - 1, 1, m_Desc.m_GridH - 1, 1, true); // PORT: grouped as the original
			for (x = 1; x < m_Desc.m_GridW - 1; x++) {
				StepCell(x, 0, x + 1, x - 1, m_Desc.m_GridH - 1, 1); // PORT: right before left, as the original groups the sum
			}

			StepCell(x, 0, 0, x - 1, m_Desc.m_GridH - 1, 1); // PORT: the same

			sWaterSheetSample* p = &m_pSamples[m_Desc.m_GridW];
			for (y = 1; y < m_Desc.m_GridH - 1; y++) {
				StepCell(0, y, w - 1, 1, y - 1, y + 1, true); // PORT: grouped as the original
				p++;
				for (x = 1; x < m_Desc.m_GridW - 1; x++) {
					StepInteriorCell(p);
				}

				StepCell(w - 1, y, w - 2, 0, y - 1, y + 1);
				p++;
			}

			StepCell(0, y, w - 1, 1, m_Desc.m_GridH - 2, 0);
			for (x = 1; x < m_Desc.m_GridW - 1; x++) {
				StepCell(x, y, x - 1, x + 1, m_Desc.m_GridH - 2, 0);
			}

			StepCell(x, y, x - 1, 0, m_Desc.m_GridH - 2, 0);

			int count = m_numVertices[0];
			m_AverageHeight = m_AverageHeight / (float) count;
			sWaterSheetSample* sample = m_pSamples;
			if (count > 0) {
				do {
					sample->m_Height = (sample->m_Velocity - m_AverageHeight) + sample->m_Height;
					sample++;
				} while (--count != 0);
			}

			m_Lod = -1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f7d10
void cWaterSheet::UpdateVertexBuffer()
{
	int step = 1 << m_Lod;
	float x0 = m_SheetSizeX * -0.5f;
	int rowStep = m_Desc.m_GridW << m_Lod;
	int perRow = m_Desc.m_GridW >> m_Lod;
	int rows = ((m_Desc.m_GridH - 1) >> m_Lod) + 1;
	float dx = 1.0f / (float) (perRow - 1);
	float dy = 1.0f / (float) (rows - 1);
	float xStep = dx * m_SheetSizeX;
	float zStep = dy * m_SheetSizeZ;
	float uStep = dx * m_Desc.m_UScale;
	float vStep = dy * m_Desc.m_vScale;
	if (m_pVertexBuffer->Open(0, rows * perRow, 1, 0) == 1) {
		int stride = m_pVertexBuffer->GetVertexSize();
		char* vertex = (char*) m_pVertexBuffer->GetVector(0);
		int normalOff = m_pVertexBuffer->GetNormalOffset();
		int colourOff = m_pVertexBuffer->GetColourOffset();
		int uvOff = m_pVertexBuffer->GetTextureCoordsOffset(); int vOff = uvOff + 4;
		cBGRA colour;
		colour.Red = FloatToInt(
			(m_Desc.m_Material.m_Ambient.Red > 1.0f ? 1.0f : m_Desc.m_Material.m_Ambient.Red) * 255.0f
		);
		colour.Green = FloatToInt(
			(m_Desc.m_Material.m_Ambient.Green > 1.0f ? 1.0f : m_Desc.m_Material.m_Ambient.Green) * 255.0f
		);
		colour.Blue = FloatToInt(
			(m_Desc.m_Material.m_Ambient.Blue > 1.0f ? 1.0f : m_Desc.m_Material.m_Ambient.Blue) * 255.0f
		);
		Vector pos;
		Vector normal;
		pos.z = m_SheetSizeZ * -0.5f;
		float v = 0.0f;
		int cur = 0;
		int next = rowStep;
		do {
			pos.x = x0;
			float u = 0.0f;
			int xi = step;
			float h = m_pSamples[cur].m_Height;
			do {
				pos.y = h;
				h = m_pSamples[cur + xi].m_Height;
				float gx = pos.y - h;
				normal.z = (pos.y - m_pSamples[next + xi].m_Height);
				float inv = 1.0f / (float) sqrt((normal.z * normal.z) + (gx * gx) + 1.0f);
				normal.x = inv * gx;
				normal.y = inv;
				normal.z = inv * normal.z;
				colour.Alpha = m_AlphaTable[FloatToInt(inv * 255.0f)];
				*(Vector*) vertex = pos;
				*(Vector*) (vertex + normalOff) = normal;
				*(cBGRA*) (vertex + colourOff) = colour;
				float du = normal.x * -0.05f;
				*(float*) (vertex + uvOff) = du + u;
				float dv = normal.z * -0.05f;
				*(float*) (vertex + vOff) = dv + v;
				vertex += stride;
				pos.x += xStep;
				u += uStep;
				xi = (xi + step) & m_ColumnMask;
			} while (xi != step);

			pos.z += zStep;
			cur = next;
			next += rowStep;
			v += vStep;
			if (next >= m_numSamples) {
				next -= m_numSamples;
			}
		} while (cur != 0);

		m_pVertexBuffer->Close(1);
	}
}

// FUNCTION: LEGORACERS2 0x4f8050
void cWaterSheet::Render()
{
	if (gpCurrentCamera->IsSphereVisible(&m_Desc.m_Pos, m_Radius) == 1) {
		m_NeedsUpdate = 1;
		Vector pos = m_Desc.m_Pos;
		float thr = 2.0f;
		Vector* cam = gpCurrentCamera->GetPosition();
		pos -= *cam;
		float len = sqrtf(pos.GetLengthSquared());
		float dist = len / m_Radius;
		int lod = 3;
		for (int i = 0; i < 4; i++) {
			if (dist < thr) {
				lod = i;
				break;
			}

			thr += thr;
		}

		if (m_Lod != lod) {
			m_Lod = lod;
			UpdateVertexBuffer();
			int count = m_numIndices[m_Lod] - 2;
			m_pRenderGroup->SetNumPrims(count);
			int first = m_numVertices[m_Lod];
			m_pRenderGroup->SetNumVertices(first);
			m_pRenderGroup->SetIndices(m_IndexBuffers[m_Lod]);
		}

		if (m_Desc.m_Material.m_TransparencyType == tNotTransparent) {
			RenderDirectly(0);
		}
		else {
			int key = GetZOrder();
			gpRenderer->Caches[0]->Add(tGenericObject, 0, this, key);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4f81b0
int cWaterSheet::GetZOrder()
{
	cRenderCache* sub = gpRenderer->Caches[0];
	return (sub->m_TableSize - 1) << sub->m_Shift;
}

// FUNCTION: LEGORACERS2 0x4f81d0
void cWaterSheet::RenderDirectly(void* p_a)
{
	cActiveLights lights;
	gpRenderer->SetWorldMatrix(&m_Desc.m_Rot, &m_Desc.m_Pos);
	gpRenderer->SetupLights(&m_Desc.m_Pos, m_Radius, 0, lights);
	gpRenderer->SetCustomAlpha(1.0f - m_Desc.m_ReflectStrength);
	gpRenderer->ProcessAndRenderGeometry(*m_pRenderGroup);
}

// GLOBAL: LEGORACERS2 0x6e4eb0
cRegisterWaterSheet gRegisterWaterSheet = cRegisterWaterSheet("cWaterSheet");

// GLOBAL: LEGORACERS2 0x54b940
cObjectFactory* pRegisterWaterSheet = &gRegisterWaterSheet;
