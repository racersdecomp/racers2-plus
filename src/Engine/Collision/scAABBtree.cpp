#include "Engine/Core/Speed Conversion.h"
#include "Engine/Collision/Hull Model.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Overlay.h"

// Compilation unit 0x508d70 - 0x5095e0: the hull collision queries (0x508ee0 and on; only the
// start is decompiled here). It opens with 0x508d70 (jmp thunk) / 0x508d80: the maths.h
// initialiser of this unit's TWOPI (0x6fdff0); 0x508d90 is the compiler-generated dynamic
// initialiser of TriList (calls the constructor, then registers the destructor with atexit
// via 0x508e00). Not annotated.

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN: an external constant read by nothing; the code that did was discarded. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5375ec
extern const float g_unusedEpsilon = 0.001f;

// The triangle cell list (a pool of u16 pairs); scAABBtree Ray Intersection.cpp fills and walks it. A class static (PS2
// scAABBtree::TriList): VC6 guards a class static's atexit destructor with a once-flag ($S, 0x6fdff4).
// GLOBAL: LEGORACERS2 0x6fdfd8
scList16 scAABBtree::TriList;

// Inline: these are the bodies of the dynamic initialiser (0x508da0) and the atexit function
// (0x508e10), so neither is annotated.
inline scList16::scList16()
{
	m_Capacity = 500;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pPool = (unsigned int*) mm->GetMemory(m_Capacity * 4, "New list of UINT16s.");
	m_pEnd = (unsigned short*) (m_pPool + 0xffff); // 0x3fffc bytes past m_pool
	m_Unique = 1;
	m_Count = 0;
	m_First = 0xffff;
}

inline scList16::~scList16()
{
	if (m_pPool) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pPool);
	}
}

// FUNCTION: LEGORACERS2 0x508e50
void scAABBtree::Delete()
{
	if (m_pNodes) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pNodes);
	}

	m_Mesh.Delete();
	Reset();
}

// FUNCTION: LEGORACERS2 0x508ec0
scAABBtree::~scAABBtree()
{
	Delete();
}

// A flat or solid box from a centre (0x18) and half extents (0x24): bounds, long axes (ratio < 6), corners.
// FUNCTION: LEGORACERS2 0x508ee0
void scAABBtree::GetSubdivisionInfo()
{
	m_Min.x = m_Box.m_Center.x - m_Box.m_HalfExtents.x;
	m_Min.y = m_Box.m_Center.y - m_Box.m_HalfExtents.y;
	m_Min.z = m_Box.m_Center.z - m_Box.m_HalfExtents.z;
	m_Max.x = m_Box.m_HalfExtents.x + m_Box.m_Center.x;
	m_Max.y = m_Box.m_HalfExtents.y + m_Box.m_Center.y;
	m_Max.z = m_Box.m_HalfExtents.z + m_Box.m_Center.z;

	float largest;

	if (m_Box.m_HalfExtents.x > m_Box.m_HalfExtents.y) {
		largest = m_Box.m_HalfExtents.x;
	} else {
		largest = m_Box.m_HalfExtents.y;
	}

	if (largest < m_Box.m_HalfExtents.z) {
		largest = m_Box.m_HalfExtents.z;
	}

	int longX = largest / m_Box.m_HalfExtents.x < 6.0f;
	int longY = largest / m_Box.m_HalfExtents.y < 6.0f;
	int longZ = largest / m_Box.m_HalfExtents.z < 6.0f;

	m_LongAxisMask = 0;
	m_numLongAxes = 0;

	if (longX) {
		m_LongAxisMask = eLongAxisX;
		m_numLongAxes = 1;
	}

	if (longY) {
		m_LongAxisMask |= eLongAxisY;
		m_numLongAxes++;
	}

	if (longZ) {
		m_LongAxisMask |= eLongAxisZ;
		m_numLongAxes++;
	}

	// Each corner is assigned from a vector temporary (stack stores, then int moves). The half extents
	// are read through a reference: the original reloads them for every component (no CSE).
	const Vector& h = m_Box.m_HalfExtents; // UNSURE-REF: reference local reproduces original order; author intent unverified

	switch (m_LongAxisMask) {
	case 0:
		return; // orig: case 0 is in the jump table (no `dec eax`)
	case eLongAxisX | eLongAxisY:
		m_numCorners = 4;
		m_Corners[0] = Vector(-h.x, -h.y, 0.0f);
		m_Corners[1] = Vector(h.x, -h.y, 0.0f);
		m_Corners[2] = Vector(-h.x, h.y, 0.0f);
		m_Corners[3] = Vector(h.x, h.y, 0.0f);
		m_FlatCorners[0] = scFlatCorner(-h.x, -h.y);
		m_FlatCorners[1] = scFlatCorner(h.x, -h.y);
		m_FlatCorners[2] = scFlatCorner(-h.x, h.y);
		m_FlatCorners[3] = scFlatCorner(h.x, h.y);
		break;
	case eLongAxisX | eLongAxisZ:
		m_numCorners = 4;
		m_Corners[0] = Vector(-h.x, 0.0f, -h.z);
		m_Corners[1] = Vector(h.x, 0.0f, -h.z);
		m_Corners[2] = Vector(-h.x, 0.0f, h.z);
		m_Corners[3] = Vector(h.x, 0.0f, h.z);
		m_FlatCorners[0] = scFlatCorner(-h.x, -h.z);
		m_FlatCorners[1] = scFlatCorner(h.x, -h.z);
		m_FlatCorners[2] = scFlatCorner(-h.x, h.z);
		m_FlatCorners[3] = scFlatCorner(h.x, h.z);
		break;
	case eLongAxisY | eLongAxisZ:
		m_numCorners = 4;
		m_Corners[0] = Vector(0.0f, -h.y, -h.z);
		m_Corners[1] = Vector(0.0f, h.y, -h.z);
		m_Corners[2] = Vector(0.0f, -h.y, h.z);
		m_Corners[3] = Vector(0.0f, h.y, h.z);
		m_FlatCorners[0] = scFlatCorner(-h.y, -h.z);
		m_FlatCorners[1] = scFlatCorner(h.y, -h.z);
		m_FlatCorners[2] = scFlatCorner(-h.y, h.z);
		m_FlatCorners[3] = scFlatCorner(h.y, h.z);
		break;
	case eLongAxisZ:
	case eLongAxisY:
	case eLongAxisX:
	case eLongAxisX | eLongAxisY | eLongAxisZ:
		m_LongAxisMask = eLongAxisX | eLongAxisY | eLongAxisZ;
		m_numCorners = 8;
		m_Corners[0] = Vector(-h.x, -h.y, -h.z);
		m_Corners[1] = Vector(h.x, -h.y, -h.z);
		m_Corners[2] = Vector(-h.x, h.y, -h.z);
		m_Corners[3] = Vector(h.x, h.y, -h.z);
		m_Corners[4] = Vector(-h.x, -h.y, h.z);
		m_Corners[5] = Vector(h.x, -h.y, h.z);
		m_Corners[6] = Vector(-h.x, h.y, h.z);
		m_Corners[7] = Vector(h.x, h.y, h.z);
		break;
	}
}

// STAND-IN, size fitted: PS2 scAABBtree::SubdivideBox is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void scAABBtree::SubdivideBox(const scAABBox& p_box, scAABBox* p_out) const
{
	rand(); rand();
}
