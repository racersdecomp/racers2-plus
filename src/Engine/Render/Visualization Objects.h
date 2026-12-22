#ifndef VISUALISE_H
#define VISUALISE_H

#include "Engine/Render/RGBA.h"

struct Vector;
class Matrix;

// Debug visualisation drawing. Its colour is the PS2 cRGBA (RGBA.h), not the cBGRA of vertices and particles.

// Stand-in view of cPrimitiveBuffer (Primitive Buffer.h): only its index pointer and write cursor.
struct sVisIndexBuffer {
	char m_BufferHead[0x10]; // UNSURE-NAME
	unsigned short* m_pVertexIndices;  // 0x10 UNSURE-NAME
	unsigned short* m_pCurrentIndices; // 0x14 UNSURE-NAME
};

// Stand-in view of cRenderGroup: the mesh the visualisation appends vertices and triangles to.
struct sVisBuffer {
	unsigned short m_TriangleCount; // 0x00
	unsigned short m_VertexCount;   // 0x02
	unsigned short m_PrimitiveType;       // 0x04 UNSURE-NAME
	unsigned short m_Flags;         // 0x06
	int m_Material;                  // 0x08 UNSURE-NAME
	void* m_pVertexBuffer;          // 0x0c UNSURE-NAME
	sVisIndexBuffer* m_pPrimitiveBuffer; // 0x10 UNSURE-NAME
};

// Stand-in view of sModelGroup (Models.h).
struct sVisInner {
	char m_GroupHead[0x10]; // UNSURE-NAME
	sVisBuffer* m_pMeshes; // 0x10 UNSURE-NAME
};

// Stand-in view of the cModel pvizModel points at; null when the visualisation is switched off.
struct sVisTarget {
	char m_ModelHead[0xc]; // UNSURE-NAME
	sVisInner* m_pGroups; // 0x0c UNSURE-NAME
};

int vizEnabled();
void vizSetVertexPack(intptr_t p_data, int p_count, int p_stride); // PS2 vizSetVertexPack(Vector*,int,int)
void vizSetTrianglePack(intptr_t p_data, int p_count, int p_stride); // PS2 vizSetTrianglePack(unsigned short*,int,int)
void vizAddMesh(const Vector& p_pos, const Matrix& p_rot, const Vector& p_scale, int p_unused);
void vizReset();
void AddMesh(const Vector* p_pos, const Matrix* p_rot, const Vector* p_scale, void* p_vertices, int p_vertexCount, void* p_indices, int p_indexCount, int p_unused); // PS2 AddMesh: the same eight parameters
void vizAddMesh(Vector* p_a, unsigned short* p_b, int p_c, int p_d);
void vizAddCylinder(const Vector& p_pos, const Vector& p_dir, float p_a, float p_b);
void vizAddSphere(const Vector& p_pos, float p_radius);
void vizSetColour(const cRGBA& p_colour); // PS2 signature
void vizSetOutline(int p_flag);
void vizSetToDefault(int p_flag);
int vizCameraInCylinder(const Vector& p_pos, const Vector& p_dir, float p_a, float p_b);
int vizCameraInSphere(const Vector& p_pos, float p_radius);

#endif // VISUALISE_H
