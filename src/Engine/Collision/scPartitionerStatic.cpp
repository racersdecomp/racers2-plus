// One compilation unit (0x508490 - 0x508d70): the collision grid and the contact buffer. It opens
// with the compiler-generated dynamic initialiser of maths.h's TWOPI (0x508490 jmp -> 0x5084a0,
// this unit's copy at 0x6fdfc8, pi at 0x5375dc), so the unit includes maths.h first.
#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/scPartitioner.h"

#include "Engine/Core/Memory.h"

// NECESSARY names (original names unknown; suffixes chosen for the hash walk): the .bss variables below sit in the original's address order only when their
// identifier hash buckets ascend (rule D10); the GLOBAL annotations carry the real addresses.
// Bodies already handed to the callback by RayIntersect's grid walk.
// GLOBAL: LEGORACERS2 0x6fd5bc
cCollisionObject* Statics[0x80];

// GLOBAL: LEGORACERS2 0x6fd7bc
const Vector* pRayDir;

// GLOBAL: LEGORACERS2 0x6fd7c0
static int Occluded;

// GLOBAL: LEGORACERS2 0x6fdfc4
static const Vector* pRayPos;

// GLOBAL: LEGORACERS2 0x6fdfcc
cCollisionInfo* pCollInfo;

// GLOBAL: LEGORACERS2 0x6fdfd0
scPartitionerStatic* pPartitionerTested;

// GLOBAL: LEGORACERS2 0x54c100
cCollisionObject** pLastStatic = Statics;

// GLOBAL: LEGORACERS2 0x54c104
cCollisionObject** pMaxStatics = Statics + 0x80;

// FUNCTION: LEGORACERS2 0x5084b0
sGridCell::sGridCell()
{
	m_pHead = 0;
}

// FUNCTION: LEGORACERS2 0x5084c0
void sGridCell::Add(scPartitionerInfo* p_entry, scNodeBuffer* p_pool)
{
	m_pHead = p_pool->New(p_entry, m_pHead);
}

// FUNCTION: LEGORACERS2 0x5084e0
void sGridCell::Remove(scPartitionerInfo* p_entry, scNodeBuffer* p_pool)
{
	p_pool->Delete(p_entry, m_pHead);
}

// FUNCTION: LEGORACERS2 0x508500
sGridCell* scPartitionerStatic::GetVoxel(int p_x, int p_z)
{
	return &m_pCellArr[(p_z << m_Shift) + p_x];
}

// FUNCTION: LEGORACERS2 0x508520
void scPartitionerStatic::Intersect(scPartitionerInfo* p_entry)
{
	cCollisionObject* body = p_entry->m_pBody;
	float inv = m_invCellSize;
	int cells = m_Cells;
	int seen = 0;

	p_entry->m_CellX0 = FloatToInt((p_entry->m_minX - m_Origin.x) * inv - 0.5f);
	p_entry->m_CellZ0 = FloatToInt((p_entry->m_minZ - m_Origin.z) * inv - 0.5f);
	p_entry->m_CellX1 = FloatToInt((p_entry->m_maxX - m_Origin.x) * inv + 0.5f);
	p_entry->m_CellZ1 = FloatToInt((p_entry->m_maxZ - m_Origin.z) * inv + 0.5f);

	if (p_entry->m_CellX0 < 0) {
		p_entry->m_CellX0 = 0;
	}

	if (p_entry->m_CellZ0 < 0) {
		p_entry->m_CellZ0 = 0;
	}

	if (p_entry->m_CellX1 >= cells) {
		p_entry->m_CellX1 = cells - 1;
	}

	if (p_entry->m_CellZ1 >= cells) {
		p_entry->m_CellZ1 = cells - 1;
	}

	int xEnd = p_entry->m_CellX1;
	int zStart = p_entry->m_CellZ0;
	int zEnd = p_entry->m_CellZ1;

	for (int x = p_entry->m_CellX0; x < xEnd; x++) {
		for (int z = zStart; z < zEnd; z++) {
			// UNSURE-FORM: block chosen by the original .bss order (between Occluded and pRayPos)
			static int ObjectsTested[0x200]; // entry indices already seen by this test

			for (scNodePtr* node = GetVoxel(x, z)->m_pHead; node; node = node->m_pNext) {
				scPartitionerInfo* other = (scPartitionerInfo*) node->m_Data;
				int index = other->m_Index;
				int* slot = ObjectsTested;
				int i = seen;

				while (i > 0 && *slot != index) {
					i--;
					slot++;
				}

				if (i == 0) {
					seen++;
					*slot = index;
					if (seen >= 0x200) {
						return;
					}

					pCollisionManager->Intersect(body, other->m_pBody);
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x508690
scPartitionerStatic::scPartitionerStatic(int p_cells, const Vector& p_center, float p_halfSize, int p_unused, scNodeBuffer* p_pool)
{
	m_Cells = p_cells;
	m_Size = p_halfSize + p_halfSize;
	m_invCellSize = p_cells / m_Size;
	m_Origin = p_center;
	m_Origin.x -= p_halfSize;
	m_Origin.z -= p_halfSize;
	m_Shift = FindPowerOfTwo(p_cells);
	m_pPool = p_pool;
	m_pCellArr = new sGridCell[m_Cells * m_Cells];
}

// FUNCTION: LEGORACERS2 0x508740
void scPartitionerStatic::Add(scPartitionerInfo* p_entry)
{
	int cells = m_Cells;
	float inv = m_invCellSize;

	p_entry->m_CellX0 = FloatToInt((p_entry->m_minX - m_Origin.x) * inv - 0.5f);
	p_entry->m_CellZ0 = FloatToInt((p_entry->m_minZ - m_Origin.z) * inv - 0.5f);
	p_entry->m_CellX1 = FloatToInt((p_entry->m_maxX - m_Origin.x) * inv + 0.5f);
	p_entry->m_CellZ1 = FloatToInt((p_entry->m_maxZ - m_Origin.z) * inv + 0.5f);

	if (p_entry->m_CellX0 < 0) {
		p_entry->m_CellX0 = 0;
	}

	if (p_entry->m_CellZ0 < 0) {
		p_entry->m_CellZ0 = 0;
	}

	if (p_entry->m_CellX1 >= cells) {
		p_entry->m_CellX1 = cells - 1;
	}

	if (p_entry->m_CellZ1 >= cells) {
		p_entry->m_CellZ1 = cells - 1;
	}

	for (int x = p_entry->m_CellX0; x < p_entry->m_CellX1; x++) {
		for (int z = p_entry->m_CellZ0; z < p_entry->m_CellZ1; z++) {
			sGridCell* cell = GetVoxel(x, z);
			cell->Add(p_entry, m_pPool);
		}
	}
}

// FUNCTION: LEGORACERS2 0x508840
void scPartitionerStatic::Remove(scPartitionerInfo* p_entry)
{
	for (int x = p_entry->m_CellX0; x < p_entry->m_CellX1; x++) {
		for (int z = p_entry->m_CellZ0; z < p_entry->m_CellZ1; z++) {
			sGridCell* cell = GetVoxel(x, z);
			cell->Remove(p_entry, m_pPool);
		}
	}
}

// FUNCTION: LEGORACERS2 0x508890
void scPartitionerStatic::Move(scPartitionerInfo* p_entry)
{
	Remove(p_entry);
	Add(p_entry);
}

// FUNCTION: LEGORACERS2 0x5088b0
void scPartitionerStatic::Intersect(scPartitionerMobile* p_broadPhase)
{
	for (scNodePtr* node = p_broadPhase->m_X.m_pHead; node; node = node->m_pNext) {
		scPartitionerInfo* entry = (scPartitionerInfo*) node->m_Data;
		int type = entry->m_Type;

		if (type != tPhysicsGroupFrozen && type != tPhysicsGroupPathed && type != tPhysicsGroupAlwaysHit) {
			Intersect(entry);
		}
	}
}

// FUNCTION: LEGORACERS2 0x5088f0
int scPartitionerStatic::RayIntersect(scPartitionerInfo* p_unused, const Vector* p_from, const Vector* p_to, cCollisionInfo& p_c)
{
	pPartitionerTested = this;
	pRayPos = p_from;
	pRayDir = p_to;
	pCollInfo = &p_c;
	Occluded = 0;
	pLastStatic = Statics;
	pMaxStatics = Statics + 0x80;

	RasteriseWorldSegment(
		p_from->x,
		p_from->z,
		p_to->x,
		p_to->z,
		m_Origin.x,
		m_Origin.z,
		m_Size,
		m_Size,
		m_Cells,
		m_Cells,
		ProcessRayVoxel
	);

	return Occluded;
}

inline cCollisionObject** FindBody(cCollisionObject** p_begin, cCollisionObject** p_end, cCollisionObject* p_body)
{
	for (; p_begin != p_end; p_begin++) {
		if (*p_begin == p_body) {
			return p_begin;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x508970
int ProcessRayVoxel(int p_x, int p_z)
{
	for (scNodePtr* node = pPartitionerTested->GetVoxel(p_x, p_z)->m_pHead; node; node = node->m_pNext) {
		cCollisionObject* body = ((scPartitionerInfo*) node->m_Data)->m_pBody;

		if (FindBody(Statics, pLastStatic, body)) {
			continue;
		}

		if (pLastStatic == pMaxStatics) {
			return 0;
		}

		*pLastStatic = body;
		pLastStatic++;

		if (body->RayIntersect(*pRayPos, *pRayDir, *pCollInfo)) {
			Occluded = 1;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x508a10
int scCollisionManager::Intersect(cCollisionObject* p_objA, cCollisionObject* p_objB)
{
	m_pA = p_objA;
	m_pB = p_objB;
	m_PairContactCount = 0;

	if (p_objA->m_PartitionerInfo.m_Type == tPhysicsGroupAlwaysHit || p_objB->m_PartitionerInfo.m_Type == tPhysicsGroupAlwaysHit) {
		cCollisionInfo* contact = &m_Contacts[m_Count];
		Vector up;

		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		contact->m_Normal = up;
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		contact->m_DepthDir = up;
		up.x = 0.0f;
		up.y = 0.0f;
		up.z = 0.0f;
		contact->m_PointA = up;
		contact->m_Depth = 0.0f;
		contact->m_Objects[0] = p_objA->m_pOwner;
		contact->m_Objects[1] = p_objB->m_pOwner;

		if (m_Count < 0xff) {
			m_Count++;
		}

		return 1;
	}

	if (p_objA->m_Priority < p_objB->m_Priority) {
		m_pA = p_objB;
		m_pB = p_objA;
	}

	scPhysics* placementA = &m_pA->m_Placement;
	scPhysics* placementB = &m_pB->m_Placement;
	scPhysics* rel = &m_Rel;
	rel->m_Pos.x = placementB->m_Pos.x - placementA->m_Pos.x;
	rel->m_Pos.y = placementB->m_Pos.y - placementA->m_Pos.y;
	rel->m_Pos.z = placementB->m_Pos.z - placementA->m_Pos.z;
	rel->m_Pos.TransposedMatMul(placementA->m_Rot);
	rel->m_Rot.GetMatMulTransposedFirst(placementA->m_Rot, placementB->m_Rot);

	int first = m_Count;
	scShape* shapeA = &m_pA->m_pModel->m_Shape;
	scShape* shapeB = &m_pB->m_pModel->m_Shape;

	if (m_pB->m_IndexAndFlags & 0x80000000) {
		if (!ShapeBoxRayIntersect(shapeA, shapeB->m_pBoxes)) {
			return 0;
		}
	}
	else {
		pDebugStaticObject = m_pA;
		pDebugMobileObject = m_pB;
		pDebugStaticPhysics = &m_pA->m_Placement;
		pDebugMobilePhysics = &m_pB->m_Placement;
		int result = shapeA->Intersect(shapeB);
		pDebugStaticObject = 0;
		pDebugMobileObject = 0;

		if (!result) {
			return 0;
		}
	}

	scPhysics unused;

	for (int i = first; i < m_Count; i++) {
		cCollisionInfo* contact = &m_Contacts[i];
		contact->m_Objects[0] = m_pA->m_pOwner;
		contact->m_Objects[1] = m_pB->m_pOwner;
		contact->m_Normal *= m_pA->m_Placement.m_Rot;
		contact->m_DepthDir *= m_pA->m_Placement.m_Rot;
		contact->m_PointA *= m_pA->m_Placement.m_Rot;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x508ca0
int scCollisionManager::ShapeBoxRayIntersect(scShape* p_shape, scOBox* p_template)
{
	if (m_Count >= 0xff) {
		return 0;
	}

	cCollisionInfo* out = &m_Contacts[m_Count];
	scCollisionManager* buffer = pCollisionManager;
	scOBox box = *p_template;
	scPhysics* xf = &buffer->m_Rel;

	box.m_Centre *= xf->m_Rot;
	box.m_Centre.x += xf->m_Pos.x;
	box.m_Centre.y += xf->m_Pos.y;
	box.m_Centre.z += xf->m_Pos.z;
	box.m_Axis[0] *= xf->m_Rot;
	box.m_Axis[1] *= xf->m_Rot;
	box.m_Axis[2] *= xf->m_Rot;

	if (!p_shape->ShapeBoxRayIntersect(box, *out)) {
		return 0;
	}

	m_Count++;
	return 1;
}
