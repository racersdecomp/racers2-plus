#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Collision/scAABBtree AABBox Intersection.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scSphere.h"

// Compilation unit 0x509a70 - 0x50ad00: queries of a hull's cell tree (the packed tree scAABBtree
// ::m_nodes holds) with a box or a sphere's bounds. It opens with the maths.h initialiser
// (0x509a70 jmp -> 0x509a80, copy at 0x6fdffc, pi at 0x5375f4). The tree is a list of u16 nodes: a
// node whose first word is 0 is a leaf (count, then triangle ids); any other node's first word is a
// bit mask of the children it has (2 per axis for one long axis, 4 for two, 8 for three), followed
// by the u16 offset of each child from this node. The search keeps a queue of the nodes whose bounds
// reach the query box and collects the triangle ids of the leaves it reaches in TriList.

// FUNCTION: LEGORACERS2 0x509a90
int scAABBtree::Intersect(scOBox& p_box, scColl& p_coll)
{
	float ex = (AbsBits(p_box.m_Axis[0].x) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].x) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].x) * p_box.m_Half.y; // PORT: grouped as the original
	float ey = (AbsBits(p_box.m_Axis[0].y) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].y) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].y) * p_box.m_Half.y; // PORT: grouped as the original
	float ez = (AbsBits(p_box.m_Axis[0].z) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].z) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].z) * p_box.m_Half.y; // PORT: grouped as the original

	Vector hi = p_box.m_Centre;
	Vector lo = p_box.m_Centre;
	lo.x -= ex;
	lo.y -= ey;
	lo.z -= ez;
	hi.x += ex;
	hi.y += ey;
	hi.z += ez;

	if (!Intersect(lo, hi)) {
		return 0;
	}

	return m_Mesh.Intersect(p_box, TriList, p_coll);
}

// FUNCTION: LEGORACERS2 0x509c40
int scAABBtree::Intersect(scSphere& p_sphere, scColl& p_coll)
{
	Vector hi = p_sphere.m_Centre;
	Vector lo = p_sphere.m_Centre;
	lo.x -= p_sphere.m_Radius;
	lo.y -= p_sphere.m_Radius;
	lo.z -= p_sphere.m_Radius;
	hi.x += p_sphere.m_Radius;
	hi.y += p_sphere.m_Radius;
	hi.z += p_sphere.m_Radius;

	if (!Intersect(lo, hi)) {
		return 0;
	}

	return m_Mesh.Intersect(p_sphere, TriList, p_coll);
}

// The bounds p_min .. p_max against the cells: fills TriList with the triangle ids of the
// cells they reach and returns 1, or returns 0 when they miss the box.
// FUNCTION: LEGORACERS2 0x509d00
int scAABBtree::Intersect(const Vector& p_min, const Vector& p_max) const
{
	TriList.m_Count = 0;
	TriList.m_First = 0xffff;

	if (!OverlapsBounds(p_min, p_max)) {
		return 0;
	}

	switch (m_LongAxisMask) {
	case eLongAxisX:
		if (!Intersect1D(p_min.x, p_max.x, m_Box.m_Center.x)) {
			return 0;
		}
		break;
	case eLongAxisY:
		if (!Intersect1D(p_min.y, p_max.y, m_Box.m_Center.y)) {
			return 0;
		}
		break;
	case eLongAxisZ: {
		float c = m_Box.m_Center.y;
		float lo = 0.0f, hi = p_max.z; // UNSURE-INIT (KILLED-DEF-KEY)
		lo = p_min.z;
		if (!Intersect1D(lo, hi, c)) {
			return 0;
		}
		break;
	}
	case eLongAxisX | eLongAxisY:
		if (!Intersect2D(p_min.x, p_min.y, p_max.x, p_max.y, m_Box.m_Center.x, m_Box.m_Center.y)) {
			return 0;
		}
		break;
	case eLongAxisX | eLongAxisZ:
		if (!Intersect2D(p_min.x, p_min.z, p_max.x, p_max.z, m_Box.m_Center.x, m_Box.m_Center.z)) {
			return 0;
		}
		break;
	case eLongAxisY | eLongAxisZ:
		if (!Intersect2D(p_min.y, p_min.z, p_max.y, p_max.z, m_Box.m_Center.y, m_Box.m_Center.z)) {
			return 0;
		}
		break;
	case eLongAxisX | eLongAxisY | eLongAxisZ:
		if (!Intersect3D(p_min.x, p_min.y, p_min.z, p_max.x, p_max.y, p_max.z)) {
			return 0;
		}
		break;
	default:
		return 0;
	}

	return 1;
}
