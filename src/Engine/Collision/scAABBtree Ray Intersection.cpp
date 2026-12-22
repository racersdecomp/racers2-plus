// One compilation unit (0x50ad00 - 0x50b480): hull queries against a triangle cell. It opens with
// the maths.h initialiser (0x50ad00 jmp -> 0x50ad10, copy at 0x6fdfd8+, pi at its own constant).
// 0x50ad60 is a slab test of a ray against a box; 0x50b090 the search that fills TriList.
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Collision/scAABBtree Ray Intersection.h"
#include "Engine/Collision/scPartitionerStatic.h" // cCollisionInfo
#include "Engine/Collision/scAABBtree AABBox Intersection.h"

// Exchanges two floats through their bit patterns (three exclusive ors).
inline void SwapFloatBits(float& p_a, float& p_b)
{
	*(int*) &p_a ^= *(int*) &p_b;
	*(int*) &p_b ^= *(int*) &p_a;
	*(int*) &p_a ^= *(int*) &p_b;
}

// Constant of this unit: the smallest ray direction component that is not treated as parallel.
// GLOBAL: LEGORACERS2 0x53760c
const float g_hullEpsilon = 1e-5f;

// FUNCTION: LEGORACERS2 0x50ad20
int scAABBtree::RayIntersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c)
{
	Intersect(p_a, p_b, p_c);
	return m_Mesh.RayIntersect(p_a, p_b, p_c, TriList);
}

// One axis of the slab test below: narrows p_tmin .. p_tmax to the part of the ray inside
// p_lo .. p_hi; 0 when nothing is left.
inline int ClipSlab(float p_o, float p_d, float p_lo, float p_hi, float& p_tmin, float& p_tmax)
{
	if (AbsBits(p_d) < g_hullEpsilon) {
		if (p_o > p_lo && p_o < p_hi) {
			return 1;
		}

		return 0;
	}
	else {
		float t1 = (p_lo - p_o) / p_d;
		float t2 = (p_hi - p_o) / p_d;
		if (t1 > t2) {
			SwapFloatBits(t1, t2);
		}

		if (t1 > p_tmax) {
			return 0;
		}

		if (t2 < p_tmin) {
			return 0;
		}

		if (t1 > p_tmin) {
			p_tmin = t1;
		}

		if (t2 < p_tmax) {
			p_tmax = t2;
		}
	}

	return 1;
}

// Slab test of the ray p_origin + t * p_dir against the box p_centre +- p_half for t from 0 to
// *p_tmax, one axis after the other. Returns whether the ray reaches the box.
// FUNCTION: LEGORACERS2 0x50ad60
int RayCubeIntersect(const Vector& p_origin, const Vector& p_dir, float& p_tmax, const Vector& p_centre, const Vector& p_half)
{
	const float* half = &p_half.x;
	float tmax = p_tmax;
	float tmin = 0.0f;
	if (!ClipSlab(p_origin.x, p_dir.x, p_centre.x - half[0], p_centre.x + half[0], tmin, tmax)) {
		return 0;
	}

	if (!ClipSlab(p_origin.y, p_dir.y, p_centre.y - half[1], p_centre.y + half[1], tmin, tmax)) {
		return 0;
	}

	if (!ClipSlab(p_origin.z, p_dir.z, p_centre.z - half[2], p_centre.z + half[2], tmin, tmax)) {
		return 0;
	}

	if (tmax < tmin) {
		return 0;
	}

	return 1;
}

// Walks the cell tree for the ray p_a + t * p_b (t up to the first float of p_c) and collects the
// triangle ids of the leaves the ray reaches in TriList. This object's box centre (0x18), half
// extents (0x24), corner offsets (0x30) and axis mask (0x94) drive the descent.
// FUNCTION: LEGORACERS2 0x50b090
void scAABBtree::Intersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c)
{
	static sNodeQueue StackSpace;
	TriList.m_Count = 0;
	TriList.m_First = 0xffff;
	float tmax = p_c.m_Depth;
	if (*m_pNodes == 0) {
		InsertSortedLeaf(m_pNodes + 1, &TriList);
		return;
	}

	StackSpace.Reset(m_Box.m_Center.x, m_Box.m_Center.y, m_Box.m_Center.z);

	// e follows the queue's current entry (carried round the loop from the pop); the body also
	// reads the entry through the queue itself (fx47: that split is what gives the original's slots).
	Vector half;
	// PORT: FindBranchScale writes only the axes the tree splits; the original reads what its stack slot held for the
	// others. Zero gives the original's results everywhere checked but in bossarctic, where the slot holds the height of a
	// bone (1.52) of the last animated model drawn and the sun flare shows 3 frames later than ours (FIXES.md).
	half.x = half.y = half.z = 0.0f;
	sNodeEntry* e = StackSpace.GetCurrent();
	while (!StackSpace.IsEmpty()) {
		sNodeEntry* cur = StackSpace.m_pCur;
		unsigned short node = cur->m_Node;
		if (m_pNodes[StackSpace.m_pCur->m_Node] == 0) {
			InsertSortedLeaf(&m_pNodes[node + 1], &TriList);
		}
		else {
			if (StackSpace.IsFull()) {
				return;
			}

			Vector* corner = m_Corners;
			sVec3* pos = &StackSpace.m_pCur->m_Pos;
			int scale = StackSpace.m_pCur->m_Scale << 1;
			unsigned int mask = m_pNodes[node];
			float step = 1.0f / (float) scale;
			unsigned short* child = &m_pNodes[node + 1];
			FindBranchScale(step, half);
			sNodeEntry* out = StackSpace.m_pNext;
			unsigned int bit = 1;
			for (int c = m_numCorners; c > 0; c--) {
				if (bit & mask) {
					sVec3* o = &out->m_Pos;
					*o = *pos;
					o->m_X = step * corner->x + o->m_X;
					o->m_Y = step * corner->y + o->m_Y;
					o->m_Z = step * corner->z + o->m_Z;
					if (RayCubeIntersect(p_a, p_b, tmax, *(Vector*) o, half)) {
						out->m_Scale = (unsigned short) scale;
						out->m_Node = *child + e->m_Node;
						out = StackSpace.Advance();
					}

					child++;
				}

				corner++;
				bit <<= 1;
			}
		}

		e = StackSpace.Pop();
	}
}

// FUNCTION: LEGORACERS2 0x50b380
void scAABBtree::FindBranchScale(float p_scale, Vector& p_out) const
{
	const Vector* v = &m_Box.m_HalfExtents;
	switch (m_LongAxisMask) {
	case 0:
		p_out = *v;
		return;
	case eLongAxisX:
		p_out.x = p_scale * v->x;
		return;
	case eLongAxisY:
		p_out.y = p_scale * v->y;
		return;
	case eLongAxisZ:
		p_out.z = p_scale * v->z;
		return;
	case eLongAxisX | eLongAxisY:
		p_out.x = p_scale * v->x;
		p_out.y = p_scale * v->y;
		return;
	case eLongAxisX | eLongAxisZ:
		p_out.x = p_scale * v->x;
		p_out.z = p_scale * v->z;
		return;
	case eLongAxisY | eLongAxisZ:
		p_out.y = p_scale * v->y;
		p_out.z = p_scale * v->z;
		return;
	case eLongAxisX | eLongAxisY | eLongAxisZ:
		p_out.x = p_scale * v->x;
		p_out.y = p_scale * v->y;
		p_out.z = p_scale * v->z;
	}
}
