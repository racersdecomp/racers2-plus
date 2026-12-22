#ifndef CULLINGPLANES_H
#define CULLINGPLANES_H

#include "Engine/Core/maths.h"

// PS2 cCullingPlanes (methods in Models.cpp): six planes (normal, point) plus the end of the used normals and a
// count. The camera keeps one in camera space (0x1d8) and one in world space (0x270); cOcclusionDeterminer one in
// terrain space (Terrain Oclusion.h, five planes used).
// SIZE 0x98
struct cCullingPlanes {
	cCullingPlanes() : pEndNormal(Positions), NumPlanes(6) {}

	// PS2 header inline (multidef).
	// FUNCTION: LEGORACERS2 0x4a74b0
	int IsSphereClipped(const Vector* p_pos, float p_radius)
	{
		for (Vector* normal = Normals; normal < pEndNormal; normal++) {
			Vector* point = normal + 6;
			float dist = (p_pos->x - point->x) * normal->x;
			dist += (p_pos->y - point->y) * normal->y;
			dist += (p_pos->z - point->z) * normal->z;
			if (dist < p_radius) {
				return 1;
			}
		}

		return 0;
	}

	// PS2 header inline (multidef in several PS2 TUs). Inlined where called directly; called out of line
	// through cCamera::IsSphereVisible (nested share). The out-of-line copy
	// follows its first caller, cObject::IsVisible.
	// FUNCTION: LEGORACERS2 0x4aa730
	int IsSphereInside(const Vector* p_pos, float p_radius)
	{
		p_radius = -p_radius;
		for (Vector* normal = Normals; normal < pEndNormal; normal++) {
			Vector* point = normal + 6;
			float nx = normal->x;
			if ((p_pos->z - point->z) * normal->z +
					((p_pos->y - point->y) * normal->y + (p_pos->x - point->x) * nx) <=
				p_radius) {
				return 0;
			}
		}

		return 1;
	}

	// PS2 cCullingPlanes::IsPointInside (Object Rendering.cpp): 1 when p_pos is inside every plane (p_outcode = 0),
	// else 0 with p_outcode = the bit of the first plane it is behind.
	int IsPointInside(const Vector* p_pos, int& p_outcode)
	{
		for (int i = 0; i < NumPlanes; i++) {
			const Vector* normal = &Normals[i];
			const Vector* point = &Positions[i];
			float d = (p_pos->z - point->z) * normal->z +
					  ((p_pos->x - point->x) * normal->x + (p_pos->y - point->y) * normal->y);
			if (*(unsigned int*) &d & 0x80000000) {
				p_outcode = 1 << i;
				return 0;
			}
		}

		p_outcode = 0;
		return 1;
	}


	// Both arrays are Vector[6] (PS2 cCullingPlanes Normals/Positions). In cCamera's ctor (0x4b9e40) the nested
	// inline share covers the m_normals iterator (empty ctor, folded away) but not m_points (I2), so only
	// m_points gets the vector constructor iterator (hdm2).
	Vector Normals[6]; // 0x00
	Vector Positions[6]; // 0x48
	Vector* pEndNormal; // 0x90 end of m_normals
	int NumPlanes;        // 0x94
};

#endif // CULLINGPLANES_H
