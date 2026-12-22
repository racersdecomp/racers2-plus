#ifndef VIZSHAPES_H
#define VIZSHAPES_H

#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Render/Texture UV.h"

// Debug visualisation shapes (boxes, spheres, cylinders ...) drawn through a vertex buffer and a
// triangle index buffer. All names in this file are guesses.


int VizCubeGeneric(Vector* p_vertices, int& p_vertexCount, unsigned short* p_indices, int& p_indexCount);


class Matrix;

// Position, rotation and scale applied to visualisation vertices.
class vzPhysics {
public:
	vzPhysics(const Vector& p_translation, const Matrix& p_rotation, const Vector& p_scale); // 0x502b30
	void Transform(Vector& p_vector, Matrix& p_matrix);
	void InverseTransform(Vector& p_vector);
	void Transform(Vector* p_vector);

	Vector m_Translation;  // 0x00
	Matrix m_Rotation; // 0x0c
	Vector m_Scale;        // 0x30
	void Transform(Vector&, Vector&); // PS2 (no PC body; return type assumed)
};

// Vertices waiting to be copied into a vertex buffer.
class vzVertexPack {
public:
	vzVertexPack();                                            // folded with vzTrianglePack's
	void SetBuffer(cVertexBuffer* p_buffer);                   // folded with vzTrianglePack's
	void Reset(int p_count, Vector* p_data, int p_stride);     // 0x5028d0
	void Build(int p_a, cRGBA p_colour, vzPhysics* p_transform, vzPhysics* p_transform2);
	int Overflow(int p_count);
	int CheckIfReset(); // PS2, dead-stripped; STAND-IN body
	int GetVertex(int); // PS2, dead-stripped; STAND-IN body

	void* m_pData;   // 0x00
	int m_Stride;   // 0x04
	cVertexBuffer* m_pBuffer; // 0x08
	int m_Count;    // 0x0c
	int m_Capacity;  // 0x10 no PC function uses it; PS2 packs are 20 bytes, and so is the room at 0x684490 and 0x6844b0 UNSURE-NAME
};

// Triangle indices waiting to be copied into a primitive buffer.
class vzTrianglePack {
public:
	vzTrianglePack();                                          // 0x5029f0
	void SetBuffer(cPrimitiveBuffer* p_buffer);                // 0x502a10
	void Reset(int p_count, unsigned short* p_data, int p_stride); // folded with vzVertexPack's
	void Build(int p_a, int p_count, int p_flip);
	int Overflow(int p_count);
	int CheckIfReset(); // PS2, dead-stripped; STAND-IN body
	int GetIndex(int, int); // PS2, dead-stripped; STAND-IN body

	void* m_pData;   // 0x00
	int m_Stride;   // 0x04
	cPrimitiveBuffer* m_pBuffer; // 0x08
	int m_Count;    // 0x0c
	int m_Capacity;  // 0x10 no PC function uses it; PS2 packs are 20 bytes, and so is the room at 0x684490 and 0x6844b0 UNSURE-NAME
};

extern void* vzCylinderV;
extern void* vzCylinderI;
extern void* vzSphereV;
extern void* vzSphereI;
extern int vzCylinderVnum;
extern int vzCylinderInum;
extern int vzSphereVnum;
extern int vzSphereInum;

#endif // VIZSHAPES_H
