#include "Engine/Core/maths.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/Hull Hits.h"
#include "Engine/Collision/Hull Model.h"
#include "Engine/Collision/scSphere.h"

#include <new>

// LIBRARY: LEGORACERS2 0x51a060
// __chkstk

// Compilation unit 0x4f90c0 - 0x4fa5c0: the collision geometry of a model (scShape): a list
// of spheres, a list of boxes, an optional convex hull (scAABBtree) and an optional "owner" hull
// instance (scTerrain). It opens with the maths.h initialiser of this unit's TWOPI (0x6f9964,
// 0x4f90c0 jmp -> 0x4f90d0). 0x4f97f0 / 0x4f9d50 collect the contacts of a sphere / a box with the
// geometry into the shared contact buffer; the lists they gather from the hull queries are kept in
// a big stack object, scColl below (names are guesses).

// FUNCTION: LEGORACERS2 0x4f90e0
int FindPowerOfTwo(int p_mask)
{
	int bit = -1;
	int i = 0;
	do {
		if (p_mask == 1) {
			bit = i;
		}
		i++;
		p_mask >>= 1;
	} while (i < 0x20);
	return bit;
}

// FUNCTION: LEGORACERS2 0x4f9100
scShape::scShape()
{
	Reset();
}

// FUNCTION: LEGORACERS2 0x4f9110
scShape::scShape(cTerrain2* p_source)
{
	Reset();
	Allocate(0, 0, 0, 1);
	scTerrain* owner = m_pTerrain;
	owner->m_Mesh.Reset();
	owner->m_pTerrain = 0;
	m_pTerrain->Build((cTerrain2*) p_source);
}

// FUNCTION: LEGORACERS2 0x4f9150
void scShape::Reset()
{
	m_pTree = 0;
	m_pTerrain = 0;
	m_pSpheres = 0;
	m_pBoxes = 0;
	m_numBoxes = 0;
	m_numSpheres = 0;
}

// PS2 GetMinVector / GetMaxVector: componentwise minimum / maximum into p_a. This file's own functions, not
// header inlines. Operand order (p_b first) is the PC's.
// FUNCTION: LEGORACERS2 0x4f9170
void GetMinVector(Vector& p_a, const Vector& p_b)
{
	if (p_b.x < p_a.x) {
		p_a.x = p_b.x;
	}
	if (p_b.y < p_a.y) {
		p_a.y = p_b.y;
	}
	if (p_b.z < p_a.z) {
		p_a.z = p_b.z;
	}
}

// FUNCTION: LEGORACERS2 0x4f91b0
void GetMaxVector(Vector& p_a, const Vector& p_b)
{
	if (p_b.x > p_a.x) {
		p_a.x = p_b.x;
	}
	if (p_b.y > p_a.y) {
		p_a.y = p_b.y;
	}
	if (p_b.z > p_a.z) {
		p_a.z = p_b.z;
	}
}

// FUNCTION: LEGORACERS2 0x4f91f0
Vector scShape::GetPmin() const
{
	Vector min;
	min.x = 1e8f;
	min.y = 1e8f;
	min.z = 1e8f;
	int i;

	// UNSURE-SCOPE: `corner` has its own block round the hull test so the later call temporaries share its slot.
	for (i = 0; i < m_numSpheres; i++) {
		scSphere* sphere = &m_pSpheres[i];
		Vector extent;
		extent.Set(sphere->m_Centre.x - sphere->m_Radius, sphere->m_Centre.y - sphere->m_Radius, sphere->m_Centre.z - sphere->m_Radius);
		GetMinVector(min, extent);
	}
	for (i = 0; i < m_numBoxes; i++) {
		GetMinVector(min, m_pBoxes[i].GetPmin());
	}
	{
		Vector corner;
		scAABBtree* hull = m_pTree;
		if (hull) {
			Vector extent = hull->m_Box.m_Center;
			extent -= hull->m_Box.m_HalfExtents;
			corner = extent;
			GetMinVector(min, corner);
		}
	}
	if (m_pTerrain) {
		GetMinVector(min, m_pTerrain->GetPmin());
	}
	return min;
}

// FUNCTION: LEGORACERS2 0x4f9340
Vector scShape::GetPmax() const
{
	Vector max;
	max.x = -1e8f;
	max.y = -1e8f;
	max.z = -1e8f;
	int i;

	// UNSURE-SCOPE: as GetPmin.
	for (i = 0; i < m_numSpheres; i++) {
		scSphere* sphere = &m_pSpheres[i];
		Vector extent;
		extent.Set(sphere->m_Centre.x + sphere->m_Radius, sphere->m_Centre.y + sphere->m_Radius, sphere->m_Centre.z + sphere->m_Radius);
		GetMaxVector(max, extent);
	}
	for (i = 0; i < m_numBoxes; i++) {
		GetMaxVector(max, m_pBoxes[i].GetPmax());
	}
	{
		Vector corner;
		scAABBtree* hull = m_pTree;
		if (hull) {
			Vector extent = hull->m_Box.m_Center;
			extent += hull->m_Box.m_HalfExtents;
			corner = extent;
			GetMaxVector(max, corner);
		}
	}
	if (m_pTerrain) {
		GetMaxVector(max, m_pTerrain->GetPmax());
	}
	return max;
}

// Allocates the parts: p_numSpheres spheres, p_numBoxes boxes, the hull if p_tree, the terrain hull if p_terrain.
// FUNCTION: LEGORACERS2 0x4f9490
void scShape::Allocate(int p_numSpheres, int p_numBoxes, int p_tree, int p_terrain)
{
	Delete();

	if (p_numSpheres > 0) {
		m_pSpheres = new scSphere[p_numSpheres];
	}
	else {
		m_pSpheres = 0;
	}

	if (p_numBoxes > 0) {
		m_pBoxes = new scOBox[p_numBoxes];
	}
	else {
		m_pBoxes = 0;
	}

	if (p_tree) {
		m_pTree = new scAABBtree;
	}
	else {
		m_pTree = 0;
	}

	if (p_terrain) {
		m_pTerrain = new scTerrain;
	}
	else {
		m_pTerrain = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f9640
void scShape::Delete()
{
	scTerrain* owner = m_pTerrain;
	if (owner) {
		delete owner;
	}
	scAABBtree* hull = m_pTree;
	if (hull) {
		delete hull;
	}
	if (m_pSpheres) {
		operator delete(m_pSpheres);
	}
	if (m_pBoxes) {
		operator delete(m_pBoxes);
	}
	Reset();
}

// FUNCTION: LEGORACERS2 0x4f96a0
int scShape::Intersect(scShape* p_other)
{
	int result = 0;

	if (p_other->m_numSpheres) {
		scSphere* sphere = p_other->m_pSpheres;
		scSphere* end = sphere + p_other->m_numSpheres;
		if (sphere != end) {
			scSphere local;
			scSphere* dst = &local;
			do {
				// original hand-written asm: copies the 20-byte sphere
				__asm {
					mov ecx, 5
					mov edi, dst
					mov esi, sphere
					rep movsd
				}
				local.Transform(&pCollisionManager->m_Rel);
				if (Intersect(local)) {
					result = 1;
				}
				sphere++;
			} while (sphere != end);
		}
	}

	if (p_other->m_numBoxes) {
		scOBox local;
		scOBox* box = p_other->m_pBoxes;
		scOBox* end = box + p_other->m_numBoxes;
		if (box != end) {
			do {
				scPhysics* rel = &pCollisionManager->m_Rel;
				local = *box;
				local.m_Centre *= rel->m_Rot;
				local.m_Centre.x += rel->m_Pos.x;
				local.m_Centre.y += rel->m_Pos.y;
				local.m_Centre.z += rel->m_Pos.z;
				local.m_Axis[0] *= rel->m_Rot;
				local.m_Axis[1] *= rel->m_Rot;
				local.m_Axis[2] *= rel->m_Rot;
				if (Intersect(local)) {
					result = 1;
				}
				box++;
			} while (box != end);
		}
	}

	return result;
}

// Transfers the contacts collected in p_hits into pCollisionManager, sets each contact's Side bit against
// p_pos, and runs scColl::RemoveSpuriousCollisions (PS2 multidef = inline). Shared identically by
// scShape::Intersect(scSphere&) and scShape::Intersect(scOBox&); its ~693 IL body drops both callers below
// VC6's 500-IL floor (budget 1000), leaving ~307 IL inside this helper so the first five Vector::Dot calls
// expand, the sixth (edge contact plane dot) calls 0x431ef0, and RemoveSpuriousCollisions (an ordinary function,
// 0x4f9cb0, defined between the two Intersect methods) is called. UNSURE-NAME
static inline void ProcessContacts(scColl& p_hits, const Vector& p_pos)
{
	// UNSURE-FORM: a member of scColl (this in place of hits) gives the same bytes
	scColl* hits = &p_hits;
	int* count = &pCollisionManager->m_Count;
	scCollisionManager* buf = pCollisionManager;
	int i = hits->m_numC + hits->m_numB + hits->m_numA;
	if (i != 0) {
		int base = *count;
		if (i + base <= 0x100) {
			int added;

			if (hits->m_numA != 0) {
				for (i = 0, added = 0; added < hits->m_numA && i < 0x10; i++) {
					if ((int) hits->m_Tris[i] > 0x10) {
						buf->m_Contacts[*count] = *(cCollisionInfo*) &hits->m_RecsA[i];
						buf->m_Contacts[*count].Side =
							p_pos.Dot(buf->m_Contacts[*count].m_Normal) >
							buf->m_Contacts[*count].m_PointA.Dot(buf->m_Contacts[*count].m_Normal);
						(*count)++;
						added++;
					}
				}
			}
			if (hits->m_numB != 0) {
				for (i = 0, added = 0; added < hits->m_numB && i < 0x20; i++) {
					if ((int) hits->m_Verts[i] > 0x20) {
						buf->m_Contacts[*count] = *(cCollisionInfo*) &hits->m_RecsB[i];
						buf->m_Contacts[*count].Side =
							p_pos.Dot(buf->m_Contacts[*count].m_Normal) >
							buf->m_Contacts[*count].m_PointA.Dot(buf->m_Contacts[*count].m_Normal);
						(*count)++;
						added++;
					}
				}
			}
			if (hits->m_numC != 0) {
				for (i = 0, added = 0; added < hits->m_numC && i < 0x20; i++) {
					if ((int) hits->m_Edges[i].m_pA > 0x20) {
						if (hits->m_Edges[i].ComputeDepthAndNormal(hits->m_pBox, (cCollisionInfo*) &hits->m_RecsC[i])) {
							buf->m_Contacts[*count] = *(cCollisionInfo*) &hits->m_RecsC[i];
							buf->m_Contacts[*count].Side =
								p_pos.Dot(buf->m_Contacts[*count].m_Normal) >
								buf->m_Contacts[*count].m_PointA.Dot(buf->m_Contacts[*count].m_Normal);
							(*count)++;
						}
						added++;
					}
				}
			}

			int num = *count - base;
			hits->RemoveSpuriousCollisions(&buf->m_Contacts[base], num);
			*count = num + base;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4f97f0
int scShape::Intersect(scSphere& p_sphere)
{
	scColl hits;
	int result = 0;

	if (m_numSpheres != 0) {
		scSphere* s = m_pSpheres;
		scSphere* end = s + m_numSpheres;
		for (; s != end; s++) {
			if (s->Intersect(p_sphere)) {
				result = 1;
			}
		}
	}

	if (m_numBoxes != 0) {
		scOBox* b = m_pBoxes;
		scOBox* end = b + m_numBoxes;
		for (; b != end; b++) {
			if (b->Intersect(p_sphere, 0)) {
				result = 1;
			}
		}
	}

	if (m_pTree != 0 || m_pTerrain != 0) {
		hits.m_pBox = 0;
		hits.m_numA = 0;
		hits.m_numB = 0;
		hits.m_numC = 0;
		hits.m_FreeHeads[0] = -1;
		hits.m_FreeHeads[1] = -1;
		hits.m_FreeHeads[2] = -1;
		if (m_pTree ? m_pTree->Intersect(p_sphere, hits) : m_pTerrain->Intersect(p_sphere, hits)) {
			result = 1;
			ProcessContacts(hits, p_sphere.m_Centre);
		}
	}

	return result;
}

// PS2 multidef scColl::RemoveSpuriousCollisions(cCollisionInfo*, int&) (scShape.cpp 0x2629b0, inline there). On PC an
// ordinary function: scShape.cpp is built without /Gy and the original has it between 0x4f97f0 and 0x4f9d50.
// FUNCTION: LEGORACERS2 0x4f9cb0
void scColl::RemoveSpuriousCollisions(cCollisionInfo* p_contacts, int& p_count)
{
	int i = 0;
	while (i < p_count) {
		if (p_contacts[i].m_FeatureFlags & 1) {
			const Vector& normal = p_contacts[i].m_Normal; // UNSURE-REF: reference local reproduces original order; author intent unverified
			int n = p_count;
			for (int j = 0; j < n; j++) {
				if (!(p_contacts[j].m_FeatureFlags & 1)) {
					if (normal.Dot(p_contacts[j].m_Normal) < 0.0f) {
						for (int k = i; k < p_count - 1; k++) {
							p_contacts[k] = p_contacts[k + 1];
						}
						p_count--;
						goto next;
					}
				}
			}
		}
		i++;
	next:;
	}
}

// FUNCTION: LEGORACERS2 0x4f9d50
int scShape::Intersect(scOBox& p_box)
{
	scColl hits;
	int result = 0;

	if (m_numSpheres != 0) {
		scSphere* s = m_pSpheres;
		scSphere* end = s + m_numSpheres;
		for (; s != end; s++) {
			if (p_box.Intersect(*s, 1)) {
				result = 1;
			}
		}
	}

	if (m_numBoxes != 0) {
		scOBox* b = m_pBoxes;
		scOBox* end = b + m_numBoxes;
		for (; b != end; b++) {
			if (b->Intersect(p_box)) {
				result = 1;
			}
		}
	}

	if (m_pTree != 0 || m_pTerrain != 0) {
		hits.m_pBox = &p_box;
		hits.m_numA = 0;
		hits.m_numB = 0;
		hits.m_numC = 0;
		hits.m_FreeHeads[0] = -1;
		hits.m_FreeHeads[1] = -1;
		hits.m_FreeHeads[2] = -1;
		if (m_pTree ? m_pTree->Intersect(p_box, hits) : m_pTerrain->Intersect(p_box, hits)) {
			result = 1;
			ProcessContacts(hits, p_box.m_Centre);
		}
	}

	return result;
}

// Ray test against the spheres and the hull.
// FUNCTION: LEGORACERS2 0x4fa210
int scShape::RayIntersect(const Vector& p_start, const Vector& p_dir, cCollisionInfo& p_out)
{
	int hit = 0;
	int i = 0;
	if (m_numSpheres > 0) {
		do {
			if (m_pSpheres[i].RayIntersect(p_start, p_dir, p_out)) {
				hit = 1;
			}
			i++;
		} while (i < m_numSpheres);
	}

	if (m_pTree != 0 || m_pTerrain != 0) {
		int childHit;
		if (m_pTree) {
			childHit = m_pTree->RayIntersect(p_start, p_dir, p_out);
		}
		else {
			childHit = m_pTerrain->RayIntersect(p_start, p_dir, p_out);
		}
		if (childHit) {
			return 1;
		}
	}
	return hit;
}

// The sphere around a segment that starts at p_start and runs p_length along p_dir.
static inline void SweepSphere(scSphere* p_sphere, const Vector* p_start, const Vector* p_dir, const scOBox* p_box)
{
	p_sphere->m_Centre = *p_start;
	p_sphere->m_Radius = p_box->m_Half.x * 0.5f;
	p_sphere->m_Centre.x = p_sphere->m_Radius * p_dir->x + p_sphere->m_Centre.x;
	p_sphere->m_Centre.y = p_sphere->m_Radius * p_dir->y + p_sphere->m_Centre.y;
	p_sphere->m_Centre.z = p_sphere->m_Radius * p_dir->z + p_sphere->m_Centre.z;
	float len = p_box->m_Half.x;
	p_sphere->m_RadiusSq = len * len;
}

// Sweeps a box along its first axis against the spheres and the hull; p_out is a contact.
// FUNCTION: LEGORACERS2 0x4fa2b0
int scShape::ShapeBoxRayIntersect(scOBox& p_box, cCollisionInfo& p_out)
{
	int hit = 0;
	// UNSURE-REF: reference local reproduces original order; author intent unverified (it puts the x term first in
	// the three extent sums below).
	const scOBox& box = p_box;
	float len = box.m_Half.x;
	Vector* dir = &p_box.m_Axis[0];
	Vector sweep = *dir;
	p_out.m_Depth = 1.0f;
	sweep *= len;

	if (m_numSpheres != 0) {
		scSphere* s = m_pSpheres;
		scSphere* end = s + m_numSpheres;
		for (; s != end; s++) {
			if (s->RayIntersect(p_box.m_Centre, sweep, p_out)) {
				hit = 1;
			}
		}
	}

	// The boxes of the model are walked without doing anything.
	if (m_numBoxes != 0) {
		scOBox* b = m_pBoxes;
		scOBox* end = b + m_numBoxes;
		for (; b != end; b++) {
		}
	}

	if (m_pTree == 0 && m_pTerrain == 0) {
		return hit;
	}

	if (m_pTree != 0) {
		float ex = (AbsBits(dir->x) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].x) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].x) * p_box.m_Half.y; // PORT: grouped as the original
		float ey = (AbsBits(dir->y) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].y) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].y) * p_box.m_Half.y; // PORT: grouped as the original
		float ez = (AbsBits(dir->z) * p_box.m_Half.x + AbsBits(p_box.m_Axis[2].z) * p_box.m_Half.z) + AbsBits(p_box.m_Axis[1].z) * p_box.m_Half.y; // PORT: grouped as the original
		Vector hi = p_box.m_Centre;
		Vector lo = p_box.m_Centre;
		lo.x -= ex;
		lo.y -= ey;
		lo.z -= ez;
		hi.x += ex;
		hi.y += ey;
		hi.z += ez;
		if (m_pTree->Intersect(lo, hi) && m_pTree->m_Mesh.RayIntersect(box.m_Centre, sweep, p_out, scAABBtree::TriList)) {
			hit = 1;
		}
	}

	if (m_pTerrain != 0) {
		scSphere probe;
		SweepSphere(&probe, &p_box.m_Centre, dir, &p_box);
		if (m_pTerrain->Intersect(probe) && m_pTerrain->m_Mesh.RayIntersect(box.m_Centre, sweep, p_out)) {
			return 1;
		}
	}

	return hit;
}
