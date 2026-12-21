#include "Engine/Render/Visualization Objects.h"

#include "Engine/Render/Visualization Objects Internal.h"

// PS2 fmemset(void*,int,int) (Visualization Objects.cpp, 144 B): this debug module has its own fill, the
// same hand-written loop as the engine's MemSet (Memory Operations.h).
// original: the PC fill value is unsigned - with an int parameter c2 substitutes a constant fill straight
// into the asm (`mov ecx, 0`); the original spills it to a frame slot first, as an unsigned parameter does.
static inline void fmemset(void* p_dst, unsigned int p_val, int p_size)
{
	__asm {
		mov edx, p_size
		mov ecx, p_val
		and ecx, 0xff
		mov eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		mov ecx, edx
		mov edi, p_dst
		shr ecx, 2
		jecxz fill_tail
		rep stosd
fill_tail:
		mov ecx, edx
		and ecx, 3
		je fill_done
		rep stosb
fill_done:
	}
}

#include "Engine/Core/maths.h"
#include "Game Code/Load World.h"

// The thunks at 0x4e83b0, 0x4e83d0, 0x4e8490, ... and the global initialisers behind them are
// compiler-generated.

// The original builds these two (0x4e83e0 and 0x4e85a0) with an identity transform: a zero
// position, the identity rotation (zero-filled, then the diagonal) and a unit scale, all
// temporaries of the initialiser.
struct sVizVec3 : public Vector {
	sVizVec3(float p_v)
	{
		x = p_v;
		y = p_v;
		z = p_v;
	}
};

struct sVizIdentity : public Matrix {
	sVizIdentity()
	{
		fmemset(this, 0, sizeof(Matrix));
		m[2][2] = 1.0f;
		m[1][1] = 1.0f;
		m[0][0] = 1.0f;
	}
};

struct sIdentityTransform : public vzPhysics {
	sIdentityTransform() : vzPhysics(sVizVec3(0.0f), sVizIdentity(), sVizVec3(1.0f)) {}
};

// GLOBAL: LEGORACERS2 0x684400
sIdentityTransform vizPhysics;

// Definition order is the original's initialiser order, not address order.
// GLOBAL: LEGORACERS2 0x6844c4
cRGBA vizColour(0x80, 0x80, 0x80, 0xff);

// GLOBAL: LEGORACERS2 0x684480
Vector vizCameraPos(0.0f, 0.0f, 0.0f);

// GLOBAL: LEGORACERS2 0x6843e8
int vizMaxIndices = cApplication::GetApp()->GetvizMaxIndices();

// GLOBAL: LEGORACERS2 0x6844a8
int vizMaxVertices = cApplication::GetApp()->GetvizMaxVertices();

// GLOBAL: LEGORACERS2 0x684490
vzVertexPack vizVertexPack;

// GLOBAL: LEGORACERS2 0x6844b0
vzTrianglePack vizTrianglePack;

// GLOBAL: LEGORACERS2 0x684440
sIdentityTransform vizDefaultPhysics;

// GLOBAL: LEGORACERS2 0x6844a4
cRGBA vizDefaultColour(0x80, 0x80, 0x80, 0xff);

// GLOBAL: LEGORACERS2 0x6843f0
Vector vizDefaultCameraPos(0.0f, 0.0f, 0.0f);

// The outline / culling switches and their defaults are four separate ints (PS2 symbol names).
// GLOBAL: LEGORACERS2 0x6844c8
int vizOutline = 0;

// GLOBAL: LEGORACERS2 0x6844cc
int vizCulling = 0;

// STAND-IN: PS2 pvizObject (Visualization Objects.cpp, dead-stripped there too). Nothing reads it; the original has 4
// unreferenced bytes at 0x6844d0 between vizCulling and pvizModel. UNSURE-TYPE
sVisTarget* pvizObject = 0;

// GLOBAL: LEGORACERS2 0x6844d4
sVisTarget* pvizModel = 0;

// GLOBAL: LEGORACERS2 0x6844d8
int vizDefaultOutline = 0;

// GLOBAL: LEGORACERS2 0x6844dc
int vizDefaultCulling = 0;

// Vertex and index tables for the shapes drawn below (defined elsewhere).

// FUNCTION: LEGORACERS2 0x4e86b0
int vizEnabled()
{
	return pvizModel != 0;
}

// FUNCTION: LEGORACERS2 0x4e86c0
void vizSetVertexPack(int p_a, int p_b, int p_c)
{
	if (vizEnabled()) {
		vizVertexPack.Reset(p_b, (Vector*) p_a, p_c);
	}
}

// FUNCTION: LEGORACERS2 0x4e86f0
void vizSetTrianglePack(int p_a, int p_b, int p_c)
{
	if (vizEnabled()) {
		vizTrianglePack.Reset(p_b, (unsigned short*) p_a, p_c);
	}
}

// FUNCTION: LEGORACERS2 0x4e8720
void vizAddMesh(const Vector& p_pos, const Matrix& p_rot, const Vector& p_scale, int p_unused)
{
	if (vizEnabled()) {
		vzPhysics transform(p_pos, p_rot, p_scale);
		sVisBuffer* buffer = pvizModel->m_pGroups->m_pMeshes;
		void* vertices = buffer->m_pVertexBuffer;
		sVisIndexBuffer* indices = buffer->m_pPrimitiveBuffer;

		if (vizOutline) {
			buffer->m_Flags |= 6;
		}
		else {
			buffer->m_Flags &= 0xfff9;
		}

		vizVertexPack.SetBuffer((cVertexBuffer*) vertices);
		vizTrianglePack.SetBuffer((cPrimitiveBuffer*) indices);

		int vertexCount = buffer->m_VertexCount;
		int triangleCount = buffer->m_TriangleCount;

		if (vizVertexPack.Overflow(vertexCount)) {
			cApplication::GetApp()->DisplayStringToWindow("visualisation vertex buffer full");
			return;
		}

		if (vizTrianglePack.Overflow(triangleCount)) {
			cApplication::GetApp()->DisplayStringToWindow("visualisation triangle buffer full");
			return;
		}

		vizVertexPack.Build(vertexCount, vizColour, &vizPhysics, &transform);
		vizTrianglePack.Build(vertexCount, triangleCount, 0);
		int addedVertices = vizVertexPack.m_Count;
		int addedTriangles = vizTrianglePack.m_Count;
		buffer->m_VertexCount = addedVertices + vertexCount;
		buffer->m_TriangleCount = addedTriangles + triangleCount;
	}
}

// FUNCTION: LEGORACERS2 0x4e8830
void vizReset()
{
	if (vizEnabled()) {
		vizSetToDefault(1);
		vizVertexPack.Reset(0, 0, 0);
		vizTrianglePack.Reset(0, 0, 0);

		if (pvizModel) {
			sVisBuffer* buffer = pvizModel->m_pGroups->m_pMeshes;
			sVisIndexBuffer* indices = buffer->m_pPrimitiveBuffer;
			buffer->m_TriangleCount = 0;
			buffer->m_VertexCount = 0;
			indices->m_pCurrentIndices = indices->m_pVertexIndices;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e8890
void AddMesh(const Vector* p_pos, const Matrix* p_rot, const Vector* p_scale, void* p_vertices, int p_vertexCount, void* p_indices, int p_indexCount, int p_unused)
{
	if (vizEnabled()) {
		vizSetVertexPack((int) p_vertices, p_vertexCount, 0xc);
		vizSetTrianglePack((int) p_indices, p_indexCount / 3, 6);
		vizAddMesh(*p_pos, *p_rot, *p_scale, p_unused);
		vizSetVertexPack(0, 0, 0);
		vizSetTrianglePack(0, 0, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4e8900
void vizAddMesh(Vector* p_dataA, unsigned short* p_dataB, int p_sizeA, int p_sizeB)
{
	vizSetVertexPack((int) p_dataA, p_sizeA, 0xc);
	vizSetTrianglePack((int) p_dataB, p_sizeB, 6);

	Vector scale;
	scale.x = 1.0f;
	scale.y = 1.0f;
	scale.z = 1.0f;
	Vector pos;
	Matrix identity;
	fmemset(&identity, 0, sizeof(identity));
	identity.m[0][0] = identity.m[1][1] = identity.m[2][2] = 1.0f;
	pos.x = 0.0f;
	pos.y = 0.0f;
	pos.z = 0.0f;
	vizAddMesh(pos, identity, scale, 0);
	vizSetVertexPack(0, 0, 0);
	vizSetTrianglePack(0, 0, 0);
}

// FUNCTION: LEGORACERS2 0x4e89e0
void vizAddCylinder(const Vector& p_pos, const Vector& p_dir, float p_radius, float p_height)
{
	if (vizEnabled()) {
		Vector scale;
		scale.x = p_radius;
		scale.y = p_height;
		scale.z = p_radius;
		Vector up;
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		Matrix rot;
		rot.CreateReorientationMatrix(up, p_dir);
		int visible = vizCameraInCylinder(p_pos, p_dir, p_radius, p_height);
		AddMesh(&p_pos, &rot, &scale, vzCylinderV, vzCylinderVnum, vzCylinderI, vzCylinderInum, visible);
	}
}

// FUNCTION: LEGORACERS2 0x4e8a80
void vizAddSphere(const Vector& p_pos, float p_radius)
{
	if (vizEnabled()) {
		Matrix identity;
		fmemset(&identity, 0, sizeof(identity));
		identity.m[0][0] = identity.m[1][1] = identity.m[2][2] = 1.0f;
		Vector scale;
		scale.x = p_radius;
		scale.y = p_radius;
		scale.z = p_radius;
		int visible = vizCameraInSphere(p_pos, p_radius);
		AddMesh(&p_pos, &identity, &scale, vzSphereV, vzSphereVnum, vzSphereI, vzSphereInum, visible);
	}
}

// FUNCTION: LEGORACERS2 0x4e8b40
void vizSetColour(const cRGBA& p_colour)
{
	if (vizEnabled()) {
		vizColour = p_colour;
	}
}

// FUNCTION: LEGORACERS2 0x4e8b60
void vizSetOutline(int p_flag)
{
	if (vizEnabled()) {
		vizOutline = p_flag;
	}
}

// FUNCTION: LEGORACERS2 0x4e8b80
void vizSetToDefault(int p_flag)
{
	if (vizEnabled()) {
		vizPhysics = vizDefaultPhysics;
		vizOutline = vizDefaultOutline;
		vizColour = vizDefaultColour;
		vizCulling = vizDefaultCulling;

		if (p_flag) {
			vizCameraPos = vizDefaultCameraPos;
			vizCulling = 1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e8c00
int vizCameraInCylinder(const Vector& p_pos, const Vector& p_dir, float p_radius, float p_height)
{
	if (p_radius >= 0.0001f && p_height >= 0.0001f) {
		Vector pos = p_pos;
		Quaternion rot(p_dir, 1.0f);
		rot.Normalise();

		Matrix rotMatrix;
		rotMatrix = rot;
		vizPhysics.Transform(pos, rotMatrix);

		Vector local = vizCameraPos;
		Vector scale;
		scale.x = p_radius;
		scale.y = p_height;
		scale.z = p_radius;
		vzPhysics transform(pos, rotMatrix, scale);
		transform.InverseTransform(local);

		if (local.y >= 0.0f && local.y <= 1.0f && local.x * local.x + local.z * local.z <= 1.0f) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4e8d60
int vizCameraInSphere(const Vector& p_pos, float p_radius)
{
	if (p_radius >= 0.0001f) {
		Vector pos = p_pos;
		vizPhysics.Transform(&pos);

		Vector local = vizCameraPos;
		Vector scale;
		scale.x = p_radius;
		scale.y = p_radius;
		scale.z = p_radius;
		Matrix identity;
		fmemset(&identity, 0, sizeof(identity));
		identity.m[0][0] = identity.m[1][1] = identity.m[2][2] = 1.0f;
		vzPhysics transform(pos, identity, scale);
		transform.InverseTransform(local);

		if ((local.y * local.y + local.z * local.z) + local.x * local.x <= 1.0f) { // PORT: grouped as the original
			return 1;
		}
	}

	return 0;
}
