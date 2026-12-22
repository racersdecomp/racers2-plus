#include "Engine/Render/Visualization Objects Internal.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Texture UV.h"
#include "Engine/Render/Models.h"      // cRenderGroup / cDetailLevel: PS2 Visualization Objects Internal.cpp also held cVizGameObject
#include "Engine/Objects/Object Control.h" // cObject / cObjectControl: the same
#include "Engine/Core/Debug Handling.h"

#include <math.h>
#include <string.h>

// match-only GUARD-PAD (rules D35, D37): 1 unused class-static declaration moves the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00;
};


// The vertex and index tables of the shapes (zeroed data at the addresses below), their sizes and
// the pointers the visualisation code reads them through (initialised data).
// GLOBAL: LEGORACERS2 0x6fb5f0
Vector vzCylinderVdata[34];

// GLOBAL: LEGORACERS2 0x6f9be8
Vector vzArrowVdata[18];

// GLOBAL: LEGORACERS2 0x6fc100
Vector vzCubeVdata[8];

// GLOBAL: LEGORACERS2 0x6fb8a0
Vector vzSphereVdata[144];

// GLOBAL: LEGORACERS2 0x6f9cc0
Vector vzConeVdata[10];

// STAND-IN: dead variable of PS2 Visualization Objects Internal.cpp (name from the link map); 0x6fbf68, nothing refers
// to it. UNSURE-TYPE: 16 bytes, aligned like a structure.
struct sVdsd {
	int m_unk0x00[4];
} vdsd;

// GLOBAL: LEGORACERS2 0x6fbf78
unsigned short vzCylinderIdata[0xc0];

// GLOBAL: LEGORACERS2 0x6fb78c
unsigned short vzArrowIdata[86];

// GLOBAL: LEGORACERS2 0x6fb5a4
unsigned short vzCubeIdata[38];

// GLOBAL: LEGORACERS2 0x6f9da0
unsigned short vzSphereIdata[0xc00];

// GLOBAL: LEGORACERS2 0x6f9d38
unsigned short vzConeIdata[48];

// GLOBAL: LEGORACERS2 0x54baa4
void* vzCylinderV = vzCylinderVdata;

// GLOBAL: LEGORACERS2 0x54baa8
void* vzCylinderI = vzCylinderIdata;

// GLOBAL: LEGORACERS2 0x54baac
void* vzArrowV = vzArrowVdata;

// GLOBAL: LEGORACERS2 0x54bab0
void* vzArrowI = vzArrowIdata;

// GLOBAL: LEGORACERS2 0x54bab4
void* vzCubeV = vzCubeVdata;

// GLOBAL: LEGORACERS2 0x54bab8
void* vzCubeI = vzCubeIdata;

// GLOBAL: LEGORACERS2 0x54babc
void* vzSphereV = vzSphereVdata;

// GLOBAL: LEGORACERS2 0x54bac0
void* vzSphereI = vzSphereIdata;

// GLOBAL: LEGORACERS2 0x54bac4
void* vzConeV = vzConeVdata;

// GLOBAL: LEGORACERS2 0x54bac8
void* vzConeI = vzConeIdata;

// GLOBAL: LEGORACERS2 0x6fc160
int vzCylinderVnum = 0;

// GLOBAL: LEGORACERS2 0x6fc164
int vzCylinderInum = 0;

// GLOBAL: LEGORACERS2 0x6fc168
int vzArrowVnum = 0;

// GLOBAL: LEGORACERS2 0x6fc16c
int vzArrowInum = 0;

// GLOBAL: LEGORACERS2 0x6fc170
int vzCubeVnum = 0;

// GLOBAL: LEGORACERS2 0x6fc174
int vzCubeInum = 0;

// GLOBAL: LEGORACERS2 0x6fc178
int vzSphereVnum = 0;

// GLOBAL: LEGORACERS2 0x6fc17c
int vzSphereInum = 0;

// GLOBAL: LEGORACERS2 0x6fc180
int vzConeVnum = 0;

// GLOBAL: LEGORACERS2 0x6fc184
int vzConeInum = 0;



// FUNCTION: LEGORACERS2 0x501e70
int VizCubeGeneric(Vector* p_vertices, int& p_vertexCount, unsigned short* p_indices, int& p_indexCount)
{
	static Vector V[8] = {
		Vector(-1.0f, -1.0f, -1.0f),
		Vector(1.0f, -1.0f, -1.0f),
		Vector(1.0f, -1.0f, 1.0f),
		Vector(-1.0f, -1.0f, 1.0f),
		Vector(-1.0f, 1.0f, -1.0f),
		Vector(1.0f, 1.0f, -1.0f),
		Vector(1.0f, 1.0f, 1.0f),
		Vector(-1.0f, 1.0f, 1.0f),
	};
	static unsigned short I[36] = { // PS2 name; .data (not const)
		0, 1, 2, 2, 3, 0, 6, 5, 4, 7, 6, 4, 2, 6, 7, 2, 7, 3,
		4, 5, 1, 0, 4, 1, 5, 6, 2, 5, 2, 1, 4, 3, 7, 0, 3, 4,
	};

	int i;
	p_indexCount = 0x24;
	p_vertexCount = 8;
	for (i = 0; i < p_vertexCount; i++) {
		p_vertices[i] = V[i];
	}

	// hand-written dword copy (the count goes through a local in a dead parameter slot)
	int n = p_indexCount / 2;
	__asm mov ecx, n
	__asm mov edi, p_indices
	__asm mov esi, offset I
	__asm rep movsd

	return 1;
}

// A cone: a ring of 8 vertices, the apex above and the centre of the base, 8 side and 8 base
// triangles.
// FUNCTION: LEGORACERS2 0x502000
int VizConeGeneric(Vector* p_vertices, int& p_vertexCount, unsigned short* p_indices, int& p_indexCount)
{
	float angle = 0.0f;
	p_indexCount = 0;
	p_vertexCount = 0;
	do {
		p_vertices[*&p_vertexCount] = Vector((float) cos(angle), 0.0f, (float) sin(angle));
		angle = g_pi * 0.25f + angle;
		(p_vertexCount)++;
	} while (p_vertexCount < 8);

	if (p_vertexCount + 2 > 10) {
		Fatal("Wrong Number Of Vertices.");
	}

	Vector apex(0.0f, 1.0f, 0.0f);
	p_vertices[*&p_vertexCount] = apex;
	(p_vertexCount)++;
	Vector centre(0.0f, 0.0f, 0.0f);
	p_vertices[*&p_vertexCount] = centre;
	(p_vertexCount)++;

	int i = 0;
	do {
		if (p_indexCount + 6 > 0x30) {
			Fatal("Wrong Number Of Indices.");
		}

		p_indices[(p_indexCount)++] = (unsigned short) i;
		int next = (i + 1) % 8;
		p_indices[(p_indexCount)++] = (unsigned short) next;
		p_indices[(p_indexCount)++] = 8;
		p_indices[(p_indexCount)++] = (unsigned short) next;
		p_indices[(p_indexCount)++] = (unsigned short) i;
		p_indices[(p_indexCount)++] = 9;
		i++;
	} while (i < 8);

	return 1;
}

// A sphere: 9 rings of 16 vertices, as 128 quads.
// FUNCTION: LEGORACERS2 0x502180
int VizSphereGeneric(Vector* p_vertices, int& p_vertexCount, unsigned short* p_indices, int& p_indexCount)
{
	int ring;
	int segment;
	float segmentStep = (g_pi + g_pi) * 0.0625f;
	float ringStep = g_pi * 0.125f;
	p_vertexCount = 0;
	p_indexCount = 0;
	for (ring = 0; ring <= 8; ring++) {
		float ringAngle = (float) ring * ringStep;
		float ringSin = (float) sin(ringAngle);
		float ringCos = (float) cos(ringAngle);
		for (segment = 0; segment < 16; segment++) {
			float angle = (float) segment * segmentStep;
			p_vertices[*&p_vertexCount] = Vector(sin(angle) * ringSin, -ringCos, (-cos(angle)) * ringSin);
			(p_vertexCount)++;
			if (p_vertexCount > 0x90) {
				Fatal("Wrong Number Of Vertices.");
			}
		}
	}

	for (ring = 0; ring < 8; ring++) {
		segment = 0;
		short base = (short) (ring << 4);
		short nextRing = (short) ((ring + 1) * 16);
		for (; segment < 16; segment++) {
			int next = (segment + 1) % 16;
			if (p_indexCount + 6 > 0xc00) {
				Fatal("Too Many Indices in VizSphere.");
			}

			short a = base + (short) segment;
			p_indices[(p_indexCount)++] = a;
			short b = nextRing + (short) next;
			p_indices[(p_indexCount)++] = b;
			p_indices[(p_indexCount)++] = (short) next + base;
			p_indices[(p_indexCount)++] = a;
			p_indices[(p_indexCount)++] = (short) segment + nextRing;
			p_indices[(p_indexCount)++] = b;
		}
	}

	return 1;
}

// A cone on top of a box (the arrow shape): the cone scaled and moved up, the box scaled.
// FUNCTION: LEGORACERS2 0x502340
int VizArrowGeneric(Vector* p_vertices, int& p_vertexCount, unsigned short* p_indices, int& p_indexCount)
{
	Vector coneVertices[10];
	unsigned short coneIndices[48];
	Vector boxVertices[8];
	unsigned short boxIndices[36];
	int coneVertexCount = 0;
	int coneIndexCount = 0;
	int boxVertexCount = 0;
	int boxIndexCount = 0;
	int i;

	VizConeGeneric(coneVertices, coneVertexCount, coneIndices, coneIndexCount);
	VizCubeGeneric(boxVertices, boxVertexCount, boxIndices, boxIndexCount);
	p_vertexCount = 0;
	for (i = 0; i < coneVertexCount; i++) {
		coneVertices[i].x = coneVertices[i].x * 0.05f;
		coneVertices[i].y = coneVertices[i].y * 0.2f;
		coneVertices[i].z = coneVertices[i].z * 0.05f;
		coneVertices[i] += Vector(0.0f, 0.8f, 0.0f);
		p_vertices[*&p_vertexCount] = coneVertices[i];
		(p_vertexCount)++;
	}

	int boxBase = p_vertexCount;
	for (i = 0; i < boxVertexCount; i++) {
		boxVertices[i].x = boxVertices[i].x * 0.01f;
		boxVertices[i].y = boxVertices[i].y * 0.4f;
		boxVertices[i].z = boxVertices[i].z * 0.01f;
		boxVertices[i] += Vector(0.0f, 0.4f, 0.0f);
		p_vertices[*&p_vertexCount] = boxVertices[i];
		(p_vertexCount)++;
	}

	p_indexCount = 0;
	for (i = 0; i < coneIndexCount; i++) {
		p_indices[*&p_indexCount] = coneIndices[i];
		(p_indexCount)++;
	}

	for (i = 0; i < boxIndexCount; i++) {
		p_indices[*&p_indexCount] = boxIndices[i] + (unsigned short) boxBase;
		if ((int) (unsigned int) p_indices[i] > p_vertexCount) {
			Fatal("Wrong Index.");
		}

		(p_indexCount)++;
	}

	return 1;
}

// STAND-IN, size fitted: PS2 vzVertexPack::CheckIfReset is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int vzVertexPack::CheckIfReset()
{
	volatile int fill;

	rand(); rand();
	fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 vzVertexPack::GetVertex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int vzVertexPack::GetVertex(int p_index)
{
	rand();

	return 0;
}

// STAND-IN, size fitted: PS2 vzTrianglePack::CheckIfReset is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
int vzTrianglePack::CheckIfReset()
{
	volatile int fill;

	fill++;

	if (m_pData == 0) {
		Fatal("Pack has not been reset.");
	}

	return 1;
}

// A cylinder: two rings of 16 vertices (the top one 1 above the bottom) and the two centres, the
// side as 16 quads and the two ends as 16 triangles each.
// FUNCTION: LEGORACERS2 0x502550
int VizCylinderGeneric(Vector* p_vertices, int& p_vertexCountRef, unsigned short* p_indices, int& p_indexCount)
{
	int* p_vertexCount = &p_vertexCountRef;
	float angle = 0.0f;
	p_indexCount = 0;
	*p_vertexCount = 0;
	do {
		p_vertices[*p_vertexCount] = Vector((float) cos(angle), 0.0f, (float) sin(angle));
		p_vertices[*p_vertexCount + 0x10] = p_vertices[*p_vertexCount];
		p_vertices[*p_vertexCount + 0x10] += Vector(0.0f, 1.0f, 0.0f);
		angle = g_pi * 0.125f + angle;
		(*p_vertexCount)++;
	} while (*p_vertexCount < 0x10);

	*p_vertexCount += 0x10;
	Vector bottom(0.0f, 0.0f, 0.0f);
	p_vertices[*p_vertexCount] = bottom;
	(*p_vertexCount)++;
	Vector top(0.0f, 1.0f, 0.0f);
	p_vertices[*p_vertexCount] = top;
	(*p_vertexCount)++;

	int i = 0;
	do {
		if (p_indexCount + 6 > 0xc0) {
			Fatal("Too Many Indices in VizCylinder.");
		}

		int next = (i + 1) % 16;
		p_indices[*&p_indexCount] = (unsigned short) next;
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) i;
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) (i + 0x10);
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) (i + 0x10);
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) (next + 0x10);
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) next;
		(p_indexCount)++;
		i++;
	} while (i < 16);

	i = 0;
	do {
		if (p_indexCount + 6 > 0xc0) {
			Fatal("Too Many Indices in VizCylinder.");
		}

		p_indices[*&p_indexCount] = (unsigned short) i;
		(p_indexCount)++;
		int next = (i + 1) % 16;
		p_indices[*&p_indexCount] = (unsigned short) next;
		(p_indexCount)++;
		p_indices[*&p_indexCount] = 0x20;
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) (next + 0x10);
		(p_indexCount)++;
		p_indices[*&p_indexCount] = (unsigned short) (i + 0x10);
		(p_indexCount)++;
		p_indices[*&p_indexCount] = 0x21;
		(p_indexCount)++;
		i++;
	} while (i < 16);

	return 1;
}

// Each shape builds its tables when the program starts.
// GLOBAL: LEGORACERS2 0x6fb5a0
int CubeInitialised = VizCubeGeneric((Vector*) vzCubeV, vzCubeVnum, (unsigned short*) vzCubeI, vzCubeInum);

// GLOBAL: LEGORACERS2 0x6fbf60
int CylinderInitialised = VizCylinderGeneric((Vector*) vzCylinderV, vzCylinderVnum, (unsigned short*) vzCylinderI, vzCylinderInum);

// GLOBAL: LEGORACERS2 0x6fc0f8
int SphereInitialised = VizSphereGeneric((Vector*) vzSphereV, vzSphereVnum, (unsigned short*) vzSphereI, vzSphereInum);

// GLOBAL: LEGORACERS2 0x6f9d98
int ConeInitialised = VizConeGeneric((Vector*) vzConeV, vzConeVnum, (unsigned short*) vzConeI, vzConeInum);

// GLOBAL: LEGORACERS2 0x6fb788
int ArrowInitialised = VizArrowGeneric((Vector*) vzArrowV, vzArrowVnum, (unsigned short*) vzArrowI, vzArrowInum);

// FUNCTION: LEGORACERS2 0x5029f0 FOLDED
vzVertexPack::vzVertexPack()
{
	Reset(0, 0, 0);
}

// FUNCTION: LEGORACERS2 0x502a10 FOLDED
void vzVertexPack::SetBuffer(cVertexBuffer* p_buffer)
{
	m_pBuffer = p_buffer;
}

// FUNCTION: LEGORACERS2 0x5028d0 FOLDED
void vzVertexPack::Reset(int p_count, Vector* p_data, int p_stride)
{
	m_Count = p_count;
	m_pData = p_data;
	m_Stride = p_stride;
}

// FUNCTION: LEGORACERS2 0x5028f0
void vzVertexPack::Build(int p_a, cRGBA p_colour, vzPhysics* p_transform, vzPhysics* p_transform2)
{
	if (m_pBuffer->Open(p_a, m_Count, 1, 0) == 1) {
		cBGRA colour;
		colour.Red = p_colour.Red;
		colour.Green = p_colour.Green;
		colour.Blue = p_colour.Blue;
		colour.Alpha = p_colour.Alpha;
		char* data = (char*) m_pData;
		m_pBuffer->SetVertex(p_a);
		for (int i = 0; i < m_Count; i++) {
			Vector position = *(Vector*) data;
			if (p_transform2) {
				p_transform2->Transform(&position);
			}
			p_transform->Transform(&position);
			m_pBuffer->SetVector(position);
			m_pBuffer->SetColour(colour);
			cTextureUV uv(0.0f, 0.0f);
			m_pBuffer->SetTextureCoord(0, uv);
			m_pBuffer->SetNextVertex();
			data += m_Stride;
		}
		m_pBuffer->Close(1);
	}
}

// FUNCTION: LEGORACERS2 0x5029f0 FOLDED
vzTrianglePack::vzTrianglePack()
{
	Reset(0, 0, 0);
}

// FUNCTION: LEGORACERS2 0x502a10 FOLDED
void vzTrianglePack::SetBuffer(cPrimitiveBuffer* p_buffer)
{
	m_pBuffer = p_buffer;
}

// FUNCTION: LEGORACERS2 0x5028d0 FOLDED
void vzTrianglePack::Reset(int p_count, unsigned short* p_data, int p_stride)
{
	m_Count = p_count;
	m_pData = p_data;
	m_Stride = p_stride;
}

// FUNCTION: LEGORACERS2 0x502a20
void vzTrianglePack::Build(int p_a, int p_count, int p_flip)
{
	int maxTriangles = m_pBuffer->m_maxIndices / 3;
	if (m_Count + p_count <= maxTriangles) {
		if (m_pBuffer->Open(0, (m_Count + p_count) * 3, 1) == 1) {
			m_pBuffer->StackTriangles((unsigned short*) m_pData, m_Count, p_a, m_Stride, p_flip);
			m_pBuffer->Close(1, 1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x502a90
void cPrimitiveBuffer::StackTriangles(unsigned short* p_indices, int p_count, int p_base, int p_stride, int p_flip)
{
	if (p_count > 0) {
		unsigned short* indices = p_indices + 1;
		for (int i = p_count; i > 0; i--) {
			if (p_flip == 0) {
				*m_pCurrentIndices++ = indices[-1] + p_base;
				*m_pCurrentIndices++ = indices[0] + p_base;
				*m_pCurrentIndices++ = indices[1] + p_base;
			}
			else {
				*m_pCurrentIndices++ = indices[-1] + p_base;
				*m_pCurrentIndices++ = indices[1] + p_base;
				*m_pCurrentIndices++ = indices[0] + p_base;
			}
			indices = (unsigned short*) ((char*) indices + p_stride);
		}
	}
}

// STAND-IN, size fitted: PS2 vzTrianglePack::GetIndex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int vzTrianglePack::GetIndex(int, int)
{
	rand(); rand();

	return 0;
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cVizGameObject {
public:
	void InitialiseObject();
	void ShutDownObject();
	void Render();
	int GetObjectSize();
};

// STAND-IN, size fitted: PS2 cVizGameObject::InitialiseObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cVizGameObject::InitialiseObject()
{
	rand(); rand();
}

// STAND-IN, size fitted: PS2 cVizGameObject::ShutDownObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cVizGameObject::ShutDownObject()
{
	rand();
}

// STAND-IN, size fitted: PS2 cVizGameObject::Render is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cVizGameObject::Render()
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x502b30
vzPhysics::vzPhysics(const Vector& p_translation, const Matrix& p_rotation, const Vector& p_scale)
	: m_Translation(p_translation), m_Rotation(p_rotation), m_Scale(p_scale)
{
}

// FUNCTION: LEGORACERS2 0x502b80
void vzPhysics::Transform(Vector& p_vector, Matrix& p_matrix)
{
	p_vector.x = m_Scale.x * p_vector.x;
	p_vector.y = m_Scale.y * p_vector.y;
	p_vector.z = m_Scale.z * p_vector.z;
	p_vector *= m_Rotation;
	p_vector.x = p_vector.x + m_Translation.x;
	p_vector.y = m_Translation.y + p_vector.y;
	p_vector.z = m_Translation.z + p_vector.z;
	Matrix copy = p_matrix;
	p_matrix.GetMatMul(m_Rotation, copy);
}

// FUNCTION: LEGORACERS2 0x502bf0
void vzPhysics::InverseTransform(Vector& p_vector)
{
	p_vector.x = p_vector.x - m_Translation.x;
	p_vector.y = p_vector.y - m_Translation.y;
	p_vector.z = p_vector.z - m_Translation.z;
	p_vector.TransposedMatMul(m_Rotation);
	p_vector.x = p_vector.x / m_Scale.x;
	p_vector.y = p_vector.y / m_Scale.y;
	p_vector.z = p_vector.z / m_Scale.z;
}

// STAND-IN, size fitted: PS2 cVizGameObject::GetObjectSize is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cVizGameObject::GetObjectSize()
{

	return 0;
}

// FUNCTION: LEGORACERS2 0x502c40
void vzPhysics::Transform(Vector* p_vector)
{
	p_vector->x = m_Scale.x * p_vector->x;
	p_vector->y = m_Scale.y * p_vector->y;
	p_vector->z = m_Scale.z * p_vector->z;
	*p_vector *= m_Rotation;
	p_vector->x = p_vector->x + m_Translation.x;
	p_vector->y = m_Translation.y + p_vector->y;
	p_vector->z = m_Translation.z + p_vector->z;
}

// FUNCTION: LEGORACERS2 0x502c90
int vzVertexPack::Overflow(int p_count)
{
	return m_Count + p_count > m_pBuffer->GetNumVertices();
}

// FUNCTION: LEGORACERS2 0x502cc0
int vzTrianglePack::Overflow(int p_count)
{
	return m_Count + p_count > m_pBuffer->m_maxIndices / 3;
}
