#ifndef HULLCELLS_H
#define HULLCELLS_H

#include "Engine/Collision/Hull Model.h"

// Inline helpers of the hull cell searches (units 0x509a70 scAABBtree AABBox Intersection.cpp and 0x50ad00 scAABBtree Ray Intersection.cpp): the
// triangle list inserts of scList16 and the node queue (PS2 scStack). They are kept out of Hull Model.h, which many
// other units include.

inline int scAABBtree::OverlapsBounds(const Vector& p_min, const Vector& p_max) const
{
	if (p_min.x > m_Max.x || m_Min.x > p_max.x) {
		return 0;
	}
	if (p_min.y > m_Max.y || m_Min.y > p_max.y) {
		return 0;
	}
	if (p_min.z > m_Max.z || m_Min.z > p_max.z) {
		return 0;
	}
	return 1;
}

// One long axis: walks the tree from the root (at p_c), adding the triangles of every leaf that reaches
// p_min .. p_max to TriList. Returns early when the queue is nearly full.
inline int scAABBtree::Intersect1D(float p_min, float p_max, float p_c) const
{
	static sNodeQueue StackSpace;
	if (*m_pNodes == 0) {
		InsertSortedLeaf(m_pNodes + 1, &TriList);
		return 1;
	}

	StackSpace.Reset(p_c, 0.0f, 0.0f);

	sNodeEntry* e = StackSpace.GetCurrent();
	while (!StackSpace.IsEmpty()) {
		if (m_pNodes[e->m_Node] == 0) {
			InsertSortedLeaf(&m_pNodes[e->m_Node + 1], &TriList);
		}
		else {
			if (StackSpace.IsFull()) {
				return 1;
			}

			Subdivide1D(p_min, p_max, e, &StackSpace);
		}

		e = StackSpace.Pop();
	}

	return 1;
}

// Sorted insert of p_count ids into the list; ids that are already in it are skipped when the list is a set
// (m_unique).
// FUNCTION: LEGORACERS2 0x50a110
inline void scList16::InsertSortedArray(const unsigned short* p_items, int p_count)
{
	if (m_Count + p_count > m_Capacity) {
		p_count = m_Capacity - m_Count;
		if (p_count <= 0) {
			return;
		}
	}

	if (p_count == 0) {
		return;
	}

	sTriNode* cursor;
	if (m_Count == 0) {
		sTriNode* first = (sTriNode*) this;
		AppendToEmpty(p_items, p_count, &first);
	}
	else {
		cursor = (sTriNode*) this;
		const unsigned short* items = p_items;
		for (int i = 0; i < p_count; i++) {
			InsertSortedId(*items, &cursor);
			items++;
		}
	}
}

// Writes the next entry and advances.
inline void sNodeQueue::Push(unsigned short p_node, int p_scale, float p_x, float p_y, float p_z)
{
	sNodeEntry* entry = m_pNext;
	entry->m_Node = p_node;
	entry->m_Pos.m_X = p_x;
	entry->m_Pos.m_Y = p_y;
	entry->m_Pos.m_Z = p_z;
	entry->m_Scale = (unsigned short) p_scale;
	Advance();
}

// Resets the queue and pushes the root node (node 0, scale 1) at p_x, p_y, p_z.
// FUNCTION: LEGORACERS2 0x50a280
inline void sNodeQueue::Reset(float p_x, float p_y, float p_z)
{
	m_Tail = 0;
	m_Head = 0;
	m_Overflowed = 0;
	m_pNext = m_Ring;
	m_pCur = m_Ring;
	Push(0, 1, p_x, p_y, p_z);
}

// Pop: the next entry becomes the current one (returned).
// FUNCTION: LEGORACERS2 0x50a2e0
inline sNodeEntry* sNodeQueue::Pop()
{
	m_Head++;
	return m_pCur = &m_Ring[m_Head & 0xff];
}

// Adds a leaf's triangle ids (count first, then the ids) to the list.
// FUNCTION: LEGORACERS2 0x50a300
inline void InsertSortedLeaf(unsigned short* p_items, scList16* p_cell)
{
	const unsigned short* items = p_items + 1;
	int count = *p_items;
	p_cell->InsertSortedArray(items, count);
}

// Which halves of a node at p_x can reach p_lo .. p_hi (bit 0 = the low side).
// UNSURE-NAME: GetHalfMask, GetQuadrantMask, GetOctantMask, OverlapsBounds.
inline unsigned int GetHalfMask(float p_x, float p_lo, float p_hi)
{
	unsigned int mask = 7;
	if (p_x < p_lo) {
		mask = 6;
	} else if (p_x > p_hi) {
		mask = 5;
	}
	return mask;
}

// Which quarters of a node at p_pos can reach the box.
inline unsigned int scAABBtree::GetQuadrantMask(const sVec3& p_pos, float p_x0, float p_x1, float p_y0, float p_y1) const
{
	unsigned int mask = 0x1f;
	if (p_pos.m_X < p_x0) {
		mask = 0x1a;
	} else if (p_pos.m_X > p_x1) {
		mask = 0x15;
	}
	if (p_pos.m_Y < p_y0) {
		mask &= 0x1c;
	} else if (p_pos.m_Y > p_y1) {
		mask &= 0x13;
	}
	return mask;
}

// Two long axes: queues the children of p_entry whose quarter of the node can reach the box p_min .. p_max.
// PS2 scAABBtree::Subdivide2D(float, float, float, float, const scBranch*, scStack*) const (multidef = inline).
inline void scAABBtree::Subdivide2D(float p_min1, float p_min2, float p_max1, float p_max2, const sNodeEntry* p_entry, sNodeQueue* p_queue) const
{
	const sVec3& pos = p_entry->m_Pos;
	unsigned int mask = GetQuadrantMask(pos, p_min1, p_max1, p_min2, p_max2);
	unsigned int hit = m_pNodes[p_entry->m_Node];
	unsigned int both = hit & mask;
	if (both != 0) {
		const sPoint* off = m_FlatCorners;
		unsigned short* child = &m_pNodes[p_entry->m_Node + 1];
		int scale = p_entry->m_Scale << 1;
		sNodeEntry* out = p_queue->m_pNext;
		float factor = 1.0f / (float) scale;
		int bit = 1;
		for (int k = 4; k > 0; k--) {
			if (hit & bit) {
				if (both & bit) {
					sVec3* o = &out->m_Pos;
					o->m_X = factor * off->m_X + pos.m_X;
					o->m_Y = factor * off->m_Y + pos.m_Y;
					out->m_Scale = (unsigned short) scale;
					out->m_Node = p_entry->m_Node + *child;
					out = p_queue->Advance();
				}

				child++;
			}

			off++;
			bit <<= 1;
		}
	}
}

// Two long axes: the same walk with entries that carry two coordinates. p_c1 and p_c2 are the root node's
// position.
// FUNCTION: LEGORACERS2 0x50a470
inline int scAABBtree::Intersect2D(float p_min1, float p_min2, float p_max1, float p_max2, float p_c1, float p_c2) const
{
	static sNodeQueue StackSpace;
	if (*m_pNodes == 0) {
		InsertSortedLeaf(m_pNodes + 1, &TriList);
		return 1;
	}

	StackSpace.Reset(p_c1, p_c2, 0.0f);

	sNodeEntry* e = StackSpace.GetCurrent();
	while (!StackSpace.IsEmpty()) {
		if (m_pNodes[e->m_Node] == 0) {
			InsertSortedLeaf(&m_pNodes[e->m_Node + 1], &TriList);
		}
		else {
			if (StackSpace.IsFull()) {
				return 1;
			}

			Subdivide2D(p_min1, p_min2, p_max1, p_max2, e, &StackSpace);
		}

		e = StackSpace.Pop();
	}

	return 1;
}

// Sorted insert of one id, starting from the cursor (which is moved along). Returns 1 when the id was added.
// FUNCTION: LEGORACERS2 0x50a710
inline int scList16::InsertSortedId(int p_id, sTriNode** p_cursor)
{
	if (m_Count == 0) {
		if (m_Capacity <= 0) {
			return 0;
		}
		unsigned int oldFirst = m_First;
		m_First = (unsigned short) m_Count;
		((sTriNode*) m_pPool)->m_Next = (unsigned short) oldFirst;
		((sTriNode*) m_pPool)[m_Count].m_Id = (unsigned short) p_id;
		m_Count++;
		return 1;
	}

	// m_pool is read at every step: the out-of-line copy reloads it after the cursor store (which may alias it),
	// the copies expanded with a local cursor do not (0x50a110)
	sTriNode* node = &((sTriNode*) m_pPool)[(*p_cursor)->m_Next];
	int last = p_id;
	if (node != (sTriNode*) m_pEnd) {
		while (1) {
			last = node->m_Id;
			if (last >= p_id) {
				break;
			}

			*p_cursor = &((sTriNode*) m_pPool)[(*p_cursor)->m_Next];
			node = &((sTriNode*) m_pPool)[node->m_Next];
			if (node == (sTriNode*) m_pEnd) {
				break;
			}
		}
	}

	// PORT: when the list walk does not start, the original compares p_id with itself: `last` shares the
	// argument's slot (0x50a7a6 loads it from there).
	if (last == p_id && m_Unique) {
		return 0;
	}

	if (m_Count >= m_Capacity) {
		return 0;
	}

	sTriNode* cur = *p_cursor;
	unsigned int oldNext = cur->m_Next;
	cur->m_Next = (unsigned short) m_Count;
	((sTriNode*) m_pPool)[m_Count].m_Next = (unsigned short) oldNext;
	((sTriNode*) m_pPool)[m_Count].m_Id = (unsigned short) p_id;
	m_Count++;
	return 1;
}

// Appends p_count ids to the empty list (the last of them takes over the old head link).
// FUNCTION: LEGORACERS2 0x50a810
inline void scList16::AppendToEmpty(const unsigned short* p_src, int p_count, sTriNode** p_cursor)
{
	unsigned int oldNext = (*p_cursor)->m_Next;
	(*p_cursor)->m_Next = (unsigned short) m_Count;
	*p_cursor = &((sTriNode*) m_pPool)[m_Count];
	const unsigned short* src = p_src;
	if (p_count > 1) {
		int remaining = p_count - 1;
		do {
			m_Count++;
			(*p_cursor)->m_Id = *src;
			(*p_cursor)->m_Next = (unsigned short) m_Count;
			(*p_cursor)++;
			src++;
			remaining--;
		} while (remaining != 0);
	}
	(*p_cursor)->m_Id = *src;
	(*p_cursor)->m_Next = (unsigned short) oldNext;
	m_Count++;
}

// The entry just written is complete: advance (returns the next entry to write).
// FUNCTION: LEGORACERS2 0x50a890
inline sNodeEntry* sNodeQueue::Advance()
{
	m_Tail++;
	return m_pNext = &m_Ring[m_Tail & 0xff];
}

inline void scAABBtree::Subdivide3D(float p_min1, float p_min2, float p_min3, float p_max1, float p_max2, float p_max3, const sNodeEntry* p_entry, sNodeQueue* p_queue) const
{
	const sVec3& pos = p_entry->m_Pos;
	unsigned int mask = GetOctantMask(pos, p_min1, p_max1, p_min2, p_max2, p_min3, p_max3);
	unsigned int hit = m_pNodes[p_entry->m_Node];
	unsigned int both = hit & mask;
	if (both != 0) {
		const Vector* off = m_Corners;
		unsigned short* child = &m_pNodes[p_entry->m_Node + 1];
		int scale = p_entry->m_Scale << 1;
		sNodeEntry* out = p_queue->m_pNext;
		float factor = 1.0f / (float) scale;
		int bit = 1;
		for (int k = 8; k > 0; k--) {
			if (hit & bit) {
				if (both & bit) {
					sVec3* o = &out->m_Pos;
					o->m_X = factor * off->x + pos.m_X;
					o->m_Y = factor * off->y + pos.m_Y;
					o->m_Z = factor * off->z + pos.m_Z;
					out->m_Scale = (unsigned short) scale;
					out->m_Node = p_entry->m_Node + *child;
					out = p_queue->Advance();
				}

				child++;
			}

			off++;
			bit <<= 1;
		}
	}
}

// Three long axes: the same walk with entries that carry all three coordinates (the child offsets
// are m_corners, the box corners).
// FUNCTION: LEGORACERS2 0x50a8b0
inline int scAABBtree::Intersect3D(float p_minx, float p_miny, float p_minz, float p_maxx, float p_maxy, float p_maxz) const
{
	static sNodeQueue StackSpace;
	if (*m_pNodes == 0) {
		InsertSortedLeaf(m_pNodes + 1, &TriList);
		return 1;
	}

	StackSpace.Reset(m_Box.m_Center.x, m_Box.m_Center.y, m_Box.m_Center.z);

	sNodeEntry* e = StackSpace.GetCurrent();
	while (!StackSpace.IsEmpty()) {
		if (m_pNodes[e->m_Node] == 0) {
			InsertSortedLeaf(&m_pNodes[e->m_Node + 1], &TriList);
		}
		else {
			if (StackSpace.IsFull()) {
				return 1;
			}

			Subdivide3D(p_minx, p_miny, p_minz, p_maxx, p_maxy, p_maxz, e, &StackSpace);
		}

		e = StackSpace.Pop();
	}

	return 1;
}

// Which children of a node at p_pos can reach the box p_x0 .. p_x1 etc.: a mask of the eight
// octants (bit 0 = the low side on every axis).
// FUNCTION: LEGORACERS2 0x50ab60
inline unsigned int scAABBtree::GetOctantMask(const sVec3& p_pos, float p_x0, float p_x1, float p_y0, float p_y1, float p_z0, float p_z1) const
{
	unsigned int mask = 0x1ff;
	if (p_pos.m_X < p_x0) {
		mask = 0x1aa;
	} else if (p_pos.m_X > p_x1) {
		mask = 0x155;
	}
	if (p_pos.m_Y < p_y0) {
		mask &= 0x1cc;
	} else if (p_pos.m_Y > p_y1) {
		mask &= 0x133;
	}
	if (p_pos.m_Z < p_z0) {
		mask &= 0x1f0;
	} else if (p_pos.m_Z > p_z1) {
		mask &= 0x10f;
	}
	return mask;
}

// One long axis: queues the children of the entry that reach p_lo .. p_hi.
// FUNCTION: LEGORACERS2 0x50abf0
inline void scAABBtree::Subdivide1D(float p_lo, float p_hi, sNodeEntry* p_entry, sNodeQueue* p_queue) const
{
	unsigned int mask = GetHalfMask(p_entry->m_Pos.m_X, p_lo, p_hi);
	unsigned int hit = m_pNodes[p_entry->m_Node];
	unsigned int both = hit & mask;
	if (both != 0) {
		const float* off = m_LongAxisChildOffsets;
		unsigned short* child = &m_pNodes[p_entry->m_Node + 1];
		int scale = p_entry->m_Scale << 1;
		sNodeEntry* out = p_queue->m_pNext;
		float factor = 1.0f / (float) scale;
		int bit = 1;
		for (int k = 2; k > 0; k--) {
			if (hit & bit) {
				if (both & bit) {
					sVec3* o = &out->m_Pos;
					o->m_X = factor * *off + p_entry->m_Pos.m_X;
					out->m_Scale = (unsigned short) scale;
					out->m_Node = p_entry->m_Node + *child;
					out = p_queue->Advance();
				}

				child++;
			}

			off++;
			bit <<= 1;
		}
	}
}

#endif // HULLCELLS_H
