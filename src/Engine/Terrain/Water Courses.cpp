#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Terrain/Water Courses.h"

#include "Engine/Splines/Bezier.h"
#include "Engine/Render/Camera.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Overlay.h" // sPoint
#include <math.h>
#include <string.h>
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Render/Sub Frame.h" // PLUS


// VC6 leaks the variable of a for loop into the enclosing scope; give it standard scoping.
#define for if (0) {} else for

// Compilation unit 0x500280 - 0x501b20. 0x500270 (jmp thunk) / 0x500280 is the compiler-generated
// dynamic initialiser of this unit's copy of TWOPI, from maths.h (not annotated).
// 0x501ac0 (jmp thunk) / 0x501ad0 is the static initialiser of gRegisterWaterCourse.

// Four floats built as one temporary and copied (the description's colours).

// FUNCTION: LEGORACERS2 0x500290
sInitWaterCourse::sInitWaterCourse()
	: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")), m_Origin(0.0f, 0.0f, 0.0f)
{
	m_numPoints = 8;

	Vector p(-15.0f, 0.0f, 0.0f);
	for (int i = 0; i < m_numPoints; i++) {
		m_Points[i].m_Pos = p;
		m_Points[i].m_Length = 1.0f;
		m_Points[i].m_Width = 5.0f;
		p += Vector(10.0f, 0.0f, 0.0f);
	}

	m_Material.m_Diffuse = sColour(0.5f, 0.5f, 0.5f, 0.0f);
	m_Material.m_Ambient = sColour(1.0f, 1.0f, 1.0f, 0.0f);
	m_Material.m_Specular = sColour(0.2f, 0.2f, 0.2f, 0.0f);
	sColour& em = m_Material.m_Emissive; // UNSURE-REF: reference local reproduces original order; author intent unverified
	em = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	m_Material.m_Power = 10.0f;
	m_Material.m_Transparency = 0.0f;
	m_Material.m_TransparencyType = tNotTransparent;
	sFileName& tex = m_Texture0; // UNSURE-REF: reference local reproduces original order; author intent unverified
	tex.Name[0] = 0;
	m_ScrollSpeed0 = 1.0f;
	m_ScrollSpeed1 = 1.0f;
	m_RippleScale = 1.0f;
	m_RippleBuild = 1.0f;
	m_RippleType = 0;
	m_Texture1.Name[0] = 0;
	m_Detail = 1;
	m_Reverse = 0;
}

// STAND-IN, size fitted: PS2 cWaterCourse::GetObjectSize is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
int cWaterCourse::GetObjectSize()
{
	return sizeof(*this);
}

// FUNCTION: LEGORACERS2 0x5004e0
cWaterCourse::cWaterCourse(sInitWaterCourse* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
	m_pPathMesh = 0;
	m_pGridMesh = 0;
	m_pSegments = 0;
	if (gpRenderer->GetDetailLevel() <= 4) {
		if (--m_Desc.m_Detail < 1) {
			m_Desc.m_Detail = 1;
		}
	}

	m_Grid = (1 << (m_Desc.m_Detail + 2)) + 1;
}

// FUNCTION: LEGORACERS2 0x500580
void cWaterCourse::InitialiseObject()
{
	cObject::InitialiseObject();

	int count = m_Desc.m_numPoints;
	int i;
	m_Texture1 = -1;
	m_Texture0 = -1;
	m_Frame = 0;

	m_pSegments = new cWaterCourseGrid[count];
	m_Material = gpRenderer->LoadMaterial(m_Desc.m_Material, 1);
	if (m_Desc.m_Texture0.Name[0]) {
		m_Texture0 = gpRenderer->LoadTexture(m_Desc.m_Texture0.Name, tMapTypeBase, -1, 1, 1);
	}

	if (m_Desc.m_Texture1.Name[0]) {
		m_Texture1 = gpRenderer->LoadTexture(m_Desc.m_Texture1.Name, tMapTypeAdd, -1, 1, 1);
	}

	// The curve itself: one vertex per control point, drawn in the development build.
	m_pPathMesh = new cRenderGroup;
	int segCount = m_Desc.m_numPoints - 1;
	int numIndices = segCount * 3;
	cVertexBuffer* pathVertices = gpRenderer->CreateVertexBuffer(0xb, m_Desc.m_numPoints, 1, 1);
	cPrimitiveBuffer* pathIndices = gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, numIndices);
	m_pPathMesh->SetVertices(pathVertices);
	m_pPathMesh->SetIndices(pathIndices);
	m_pPathMesh->SetNumPrims(segCount);
	m_pPathMesh->SetNumVertices(m_Desc.m_numPoints);
	m_pPathMesh->SetMaterial(m_Material);
	m_pPathMesh->TextureBlends.Reset(1);
	m_pPathMesh->TextureBlends.AddLayer(0, m_Texture0, 0, 3);

	if (pathVertices->Open(0, 0, 1, 0) == 1) {
		for (i = 0; i < m_Desc.m_numPoints; i++) {
			pathVertices->SetVector(i, m_Desc.m_Points[i].m_Pos);
			Vector normal;
			normal.Set(0.0f, 0.0f, -1.0f);
			pathVertices->SetNormal(i, normal);
			cTextureUV uv;
			uv.U = 0.0f;
			uv.V = 0.0f;
			pathVertices->SetTextureCoord(i, 0, uv);
		}

		pathVertices->Close(1);
	}

	if (pathIndices->Open(0, 0, 1) == 1) {
		unsigned short* temp = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(numIndices * 2, "Temp indices");
		unsigned short* cursor = temp;
		for (int i = 0; i < segCount; i++) {
			*cursor++ = (short) i;
			*cursor++ = (short) (i + 1);
			*cursor++ = (short) (i + 1);
		}

		pathIndices->AddIndices(temp, numIndices);
		cMemorySystem::GetMemorySys()->FreeMemory(temp);
		pathIndices->Close(1, 1);
	}

	m_pPathMesh->SetEffectFlag(4);
	m_pPathMesh->SetEffectFlag(2);
	m_pPathMesh->SetEffectFlag(0x20);
	gpRenderer->FinaliseRenderGroup(*m_pPathMesh);

	// The mesh every segment is drawn through: it shares one index buffer for the grid, the
	// vertex buffer is replaced by the segment's at draw time.
	m_pGridMesh = new cRenderGroup;
	int grid = m_Grid;
	int indexCount = (grid * 2 + 1) * (grid - 1);
	int vertexCount = grid * grid;
	int primCount = indexCount - 2;
	cPrimitiveBuffer* gridIndices = gpRenderer->CreatePrimitiveBuffer(tTriangleStripPrimitive, indexCount);
	if (gridIndices->Open(0, 0, 1) == 1) {
		gridIndices->SetRectangleStripIndices(m_Grid, m_Grid);
		gridIndices->Close(1, 1);
	}

	m_pGridMesh->SetIndices(gridIndices);
	m_pGridMesh->SetNumPrims(primCount);
	m_pGridMesh->SetNumVertices(vertexCount);
	m_pGridMesh->SetMaterial(m_Material);
	m_pGridMesh->TextureBlends.Reset(2);
	m_pGridMesh->TextureBlends.AddLayer(0, m_Texture0, 0, 3);
	if (m_Texture1 != -1) {
		m_pGridMesh->TextureBlends.AddLayer(4, m_Texture1, 1, 3);
	}

	// One grid per curve segment.
	cTextureUV uv(0.0f, 0.0f);
	float prevT = 0.0f;
	for (i = 0; i < m_Desc.m_numPoints; i++) {
		cWaterCourseGrid* seg = &m_pSegments[i];
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		seg->SetHeights((float*) mm->GetMemory(m_Grid * 4, "Water course grid heights"));
		cVertexBuffer* vb = gpRenderer->CreateVertexBuffer(0xb, vertexCount, 2, 1);
		seg->SetVertices(vb);
		seg->SetOrigin(uv);
		seg->SetExtent(sPoint(0.0f, m_Desc.m_Points[i].m_Length));

		float t = prevT;
		float nextT = (1.0f / (float) m_Desc.m_numPoints) * (float) (i + 1);
		float step = (nextT - prevT) / (float) (m_Grid - 1);
		if (vb->Open(0, 0, 1, 0) == 1) {
			vb->SetVertex(0);
			for (int row = 0; row < m_Grid; row++) {
				Vector edges[2];
				GetCurveNormal(t, edges);
				Vector delta = edges[1];
				delta -= edges[0];
				float scale = 1.0f / (float) (m_Grid - 1);
				delta *= scale;
				for (int col = 0; col < m_Grid; col++) {
					vb->SetVector(edges[0]);
					Vector normal;
					normal.Set(0.0f, 1.0f, 0.0f);
					vb->SetNormal(normal);
					vb->SetNextVertex();
					edges[0].x = edges[0].x + delta.x;
					edges[0].y = edges[0].y + delta.y;
					edges[0].z = edges[0].z + delta.z;
				}

				prevT = t;
				t = step + t;
			}

			vb->Close(1);
		}

		uv.U += seg->GetExtent().m_X;
		uv.V += seg->GetExtent().m_Y;
		seg->SetGrid(m_Grid);
		seg->CentreGeometry(m_Desc.m_Origin);
		seg->UpdateUVCoords(1, i, 0, m_Desc.m_RippleBuild * 0.05f);
	}

	m_pGridMesh->SetVertices(m_pSegments[0].m_pVertices);
	gpRenderer->FinaliseRenderGroup(*m_pGridMesh);
}

// FUNCTION: LEGORACERS2 0x500d40
void cWaterCourse::ShutDownObject()
{
	if (m_pSegments) {
		for (int i = m_Desc.m_numPoints - 1; i >= 0; i--) {
			if (m_pSegments[i].m_pVertices) {
				m_pSegments[i].m_pVertices->Delete();
			}

			if (m_pSegments[i].m_pHeights) {
				cMemorySystem* mm = cMemorySystem::GetMemorySys();
				mm->FreeMemory(m_pSegments[i].m_pHeights);
				m_pSegments[i].m_pHeights = 0;
			}
		}
	}

	if (m_pGridMesh) {
		m_pGridMesh->pVertexBuffer = 0;
		if (m_pGridMesh) {
			delete m_pGridMesh;
		}

		m_pGridMesh = 0;
	}

	if (m_pPathMesh) {
		delete m_pPathMesh;
		m_pPathMesh = 0;
	}

	gpRenderer->UnloadTexture(m_Texture1, 1);
	gpRenderer->UnloadTexture(m_Texture0, 1);
	gpRenderer->UnloadMaterial(m_Material);
	if (m_pSegments) {
		delete m_pSegments;
		m_pSegments = 0;
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x500e60
int cWaterCourse::UpdateObject(float p_time)
{
	m_Frame++;
	for (int i = 0; i < m_Desc.m_numPoints; i++) {
		cWaterCourseGrid* seg = (cWaterCourseGrid*) ((char*) m_pSegments + i * sizeof(cWaterCourseGrid)); // PORT: was * 0x3c (x86_64: larger)
		SubFrame::Track(&seg->m_Uv0.V, 1, 4.0f); // PLUS
		SubFrame::Track(&seg->m_Uv1.V, 1, 4.0f); // PLUS
		SubFrame::Touch(&seg->m_Built, 0); // PLUS
		float scroll = m_Desc.m_ScrollSpeed0 * 0.001f;
		if (m_Desc.m_Reverse == 0) {
			seg->m_Uv0.V = scroll + seg->m_Uv0.V;
			seg->m_Uv1.V = m_Desc.m_ScrollSpeed1 * 0.001f + seg->m_Uv1.V;
		}
		else {
			seg->m_Uv0.V -= m_Desc.m_ScrollSpeed0 * 0.001f;
			seg->m_Uv1.V -= m_Desc.m_ScrollSpeed1 * 0.001f;
		}

		if (seg->m_Uv0.V >= 8.0f) {
			seg->m_Uv0.V = seg->m_Uv0.V - 8.0f;
		}

		if (seg->m_Uv1.V >= 8.0f) {
			seg->m_Uv1.V = seg->m_Uv1.V - 8.0f;
		}

		seg->m_Built = 0;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x500f30
void cWaterCourseGrid::UpdateUVCoords(int p_mode, int p_index, int p_frame, float p_amplitude)
{
	// Scale of each of the four ripple octaves (16.16 fixed point multipliers).
	static int Scalars[4] = {65536, 32768, 16384, 50000};

	if (p_mode == 1) {
		// Texture coordinates of both layers, with a ripple in u.
		if (m_pVertices->Open(0, 0, 0, 0) == 1) {
			cTextureUV uv0 = m_Uv0;
			cTextureUV uv1 = m_Uv1;
			sPoint step(1.0f / (float) (m_Grid - 1), m_Extent.m_Y / (float) (m_Grid - 1));
			m_pVertices->SetVertex(0);
			for (int row = 0; row < m_Grid; row++) {
				uv0.U = m_Uv0.U;
				uv1.U = m_Uv1.U;
				for (int col = 0; col < m_Grid; col++) {
					cTextureUV uv = uv0;
					uv.U = sinf(((float) Scalars[col & 3] * 1.52587890625e-05f) *
										(float) ((m_Grid - 1) * p_index + row)) * p_amplitude + uv0.U;
					m_pVertices->SetTextureCoord(0, uv);
					uv = uv1;
					uv.U = sinf(((float) Scalars[(col + 1) & 3] * 1.52587890625e-05f) *
										(float) ((m_Grid - 1) * p_index + row)) * p_amplitude + uv1.U;
					m_pVertices->SetTextureCoord(1, uv);
					m_pVertices->SetNextVertex();
					uv0.U = step.m_X + uv0.U;
					uv1.U = step.m_X + uv1.U;
				}

				uv0.V = step.m_Y + uv0.V;
				uv1.V = step.m_Y + uv1.V;
			}

			m_pVertices->Close(1);
			return;
		}
	}
	else if (m_Built == 0) {
		// Heights, and the scrolled texture coordinates of the second vertex stream.
		if (m_pVertices->Open(0, 0, 0, 0) == 1) {
			float x = m_Uv0.V;
			float z = m_Uv1.V;
			float dv = m_Extent.m_Y / (float) (m_Grid - 1);
			char* leftVertex = m_pVertices->GetVertexOffset(0);
			char* rightVertex = m_pVertices->GetVertexOffset(0) + m_pVertices->GetTextureCoordsOffset() + 4;
			int stride = m_pVertices->GetVertexSize();
			float base = (float) ((m_Grid - 1) * p_index) + ((float) p_frame - SubFrame::Back()) * 0.05f; // PLUS: Back
			for (int row = 0; row < m_Grid; row++) {
				float height = m_pHeights[row];
				int phase = FloatToInt(256.0f / (g_pi + g_pi) * ((float) row + base));
				for (int col = 0; col < m_Grid; col++) {
					int index = ((Scalars[col & 3] * phase) >> 16) & 0xff;
					float wave = SineLookup(index) * p_amplitude;
					*(float*) (leftVertex + 4) = wave + height;
					*(float*) rightVertex = x;
					*(float*) (rightVertex + 8) = z;
					leftVertex += stride;
					rightVertex += stride;
				}

				x = dv + x;
				z = dv + z;
			}

			m_pVertices->Close(1);
		}

		m_Built = 1;
	}
}

// FUNCTION: LEGORACERS2 0x501230
void cWaterCourse::Render()
{
	if (m_Desc.m_Material.m_TransparencyType == tNotTransparent) {
		RenderDirectly(0);
		return;
	}

	cRenderCache* sub = gpRenderer->Caches[0];
	cRenderer* renderer = gpRenderer;
	renderer->Caches[0]->Add(tGenericObject, 0, this, (sub->m_TableSize - 2) << sub->m_Shift);
}

// Quaternion from a vector part and w (the original builds the identity rotation from a zero vector).

// FUNCTION: LEGORACERS2 0x501270
void cWaterCourse::RenderDirectly(void* p_unused)
{
	cOcclusionDeterminer* map = cOcclusionDeterminer::pOcclusionDeter;
	float amplitude = m_Desc.m_RippleScale * 0.1f;
	int i;
	cWaterCourseGrid* seg;
	if (map && m_pSegments[0].m_Link.Layer == -1) {
		for (i = 0, seg = m_pSegments; i < m_Desc.m_numPoints; i++, seg++) {
			map->GetOcclusionLink(seg->m_Centre, seg->m_Radius, seg->m_Link);
		}
	}

	seg = m_pSegments;
	for (i = 0; i < m_Desc.m_numPoints; i++, seg++) {
		if (!gpCurrentCamera->IsSphereVisible(&seg->m_Centre, seg->m_Radius)) {
			continue;
		}

		if (map && map->IsLinkOccluded(seg->m_Link)) {
			continue;
		}

		{
			seg->UpdateUVCoords(0, i, m_Frame, amplitude);
			m_pGridMesh->SetVertices(seg->m_pVertices);
			Vector zero;
			zero.z = 0.0f;
			zero.y = 0.0f;
			zero.x = 0.0f;
			Quaternion rot(zero, 1.0f);
			gpRenderer->SetWorldMatrix(&rot, &seg->m_Centre);
			gpRenderer->ProcessAndRenderGeometry(*m_pGridMesh);
		}
	}

	m_pGridMesh->SetVertices(0);
	if (cApplication::GetApp()->IsEditor()) {
		Vector zero;
		zero.z = 0.0f;
		zero.y = 0.0f;
		zero.x = 0.0f;
		Quaternion rot(zero, 1.0f);
		gpRenderer->SetWorldMatrix(&rot, &m_Desc.m_Origin);
		gpRenderer->ProcessAndRenderGeometry(*m_pPathMesh);
	}
}

// Point on the Bezier curve at p_t (0 - 1) and the width of the ribbon there.
// FUNCTION: LEGORACERS2 0x501460
void cWaterCourse::GetBezierPoint(sInitWaterCourse& p_desc, Vector& p_pos, float& p_width, float p_t)
{
	int n = p_desc.m_numPoints - 1;
	Vector zero;
	zero.x = 0.0f;
	zero.y = 0.0f;
	zero.z = 0.0f;
	p_pos = zero;
	p_width = 0.0f;
	// The counter starts after the two stores, and the binomial is one local divided in place (not one expression):
	// both decide the frame (the counter's float copy below the locals, the binomial in a dead parameter's slot).
	for (int i = 0; i < n + 1; i++) {
		float binomial = Factorial(n);
		binomial /= Factorial(i);
		binomial /= Factorial(n - i);
		float weight = binomial * powf(p_t, i);
		weight *= powf(1.0f - p_t, n - i);
		// Indexed, not a cursor: c2 strength-reduces m_points[i] to a cursor biased one element ahead.
		p_pos.x = weight * p_desc.m_Points[i].m_Pos.x + p_pos.x;
		p_pos.y = weight * p_desc.m_Points[i].m_Pos.y + p_pos.y;
		p_pos.z = weight * p_desc.m_Points[i].m_Pos.z + p_pos.z;
		p_width = weight * p_desc.m_Points[i].m_Width + p_width;
	}
}

// Left and right edge of the ribbon at p_t: p_edges[0] and p_edges[1].
// FUNCTION: LEGORACERS2 0x501580
void cWaterCourse::GetCurveNormal(float p_t, Vector* p_edges)
{
	Vector pts[3]; // the curve at p_t, one step back / forward (one 36-byte object at the top of the frame)
	Vector dir;
	float width;
	float unused;
	float step = 0.01f;

	// The clamped values jump straight to the forward / backward code (VC6 threads the constant compares).
	if (p_t < 0.0f) {
		p_t = 0.0f;
	}
	else if (p_t > 1.0f) {
		p_t = 1.0f;
	}

	if (p_t < step) {
		// start of the curve: forward difference
		GetBezierPoint(m_Desc, pts[0], width, p_t);
		GetBezierPoint(m_Desc, pts[1], unused, p_t + step);
		dir = pts[1] - pts[0];
	}
	else if (p_t > 1.0f - step) {
		// end of the curve: backward difference
		GetBezierPoint(m_Desc, pts[0], width, p_t);
		GetBezierPoint(m_Desc, pts[1], unused, p_t - step);
		dir = pts[0] - pts[1];
	}
	else {
		// middle: central difference
		GetBezierPoint(m_Desc, pts[0], width, p_t);
		GetBezierPoint(m_Desc, pts[1], unused, p_t - step);
		GetBezierPoint(m_Desc, pts[2], unused, p_t + step);
		dir = pts[0] - pts[1];
		dir += pts[2] - pts[0];
	}

	dir.Normalise();
	dir = Vector(dir.z, 0.0f, -dir.x);
	dir *= HALF(width);
	p_edges[1] = pts[0];
	p_edges[0] = pts[0];
	p_edges[0] -= dir;
	p_edges[1] += dir;
	p_edges[1].y = pts[0].y;
	p_edges[0].y = pts[0].y;
}

// Centres the grid's vertices on their bounding box, keeps the heights and the bounding sphere.
// FUNCTION: LEGORACERS2 0x501880
void cWaterCourseGrid::CentreGeometry(Vector& p_offset)
{
	Vector min;
	Vector max;
	min.x = 2147483648.0f;
	min.y = 2147483648.0f;
	min.z = 2147483648.0f;
	max.x = -2147483648.0f;
	max.y = -2147483648.0f;
	max.z = -2147483648.0f;

	int count = m_pVertices->GetNumVertices();
	if (m_pVertices->Open(0, 0, 0, 0) == 1) {
		m_pVertices->SetVertex(0);
		for (int n = count; n > 0; n--) {
			Vector* vertex = m_pVertices->GetVector();
			if (min.x > vertex->x) {
				min.x = vertex->x;
			}

			if (min.y > vertex->y) {
				min.y = vertex->y;
			}

			if (min.z > vertex->z) {
				min.z = vertex->z;
			}

			if (max.x < vertex->x) {
				max.x = vertex->x;
			}

			if (max.y < vertex->y) {
				max.y = vertex->y;
			}

			if (max.z < vertex->z) {
				max.z = vertex->z;
			}

			m_pVertices->SetNextVertex();
		}

		max -= min;
		max *= 0.5f;
		min += max;

		m_pVertices->SetVertex(0);
		for (int n = count; n > 0; n--) {
			Vector* vertex = m_pVertices->GetVector();
			vertex->x = vertex->x - min.x;
			vertex->y = vertex->y - min.y;
			vertex->z = vertex->z - min.z;
			m_pVertices->SetNextVertex();
		}

		for (int i = 0; i < m_Grid; i++) {
			m_pHeights[i] = m_pVertices->GetVector(m_Grid * i)->y;
		}

		Vector* centre = &m_Centre;
		*centre = min;
		centre->x = centre->x + p_offset.x;
		centre->y = p_offset.y + centre->y;
		centre->z = p_offset.z + centre->z;
		m_Radius = max.GetLength() * 1.2f;
		m_pVertices->Close(1);
	}
}

// GLOBAL: LEGORACERS2 0x6f9ba8
cRegisterWaterCourse gRegisterWaterCourse = cRegisterWaterCourse("cWaterCourse");

// GLOBAL: LEGORACERS2 0x54ba5c
cObjectFactory* pRegisterWaterCourse = &gRegisterWaterCourse;
