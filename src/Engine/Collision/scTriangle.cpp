#include "Engine/Core/maths.h"
#include "Engine/Collision/Hull Hits.h"
#include "Engine/Collision/scSphere.h"

#include <math.h>

// Compilation unit 0x50b480 - 0x50d840: the triangles of a collision hull (scTriangle, built in
// scMesh.cpp) against a sphere, a ray or a box, and the bookkeeping of the contact features the
// search keeps (scColl). It opens with the maths.h initialiser (0x50b480 jmp -> 0x50b490, copy at
// 0x6ff01c ...). A found feature is a contact record whose bits 2.. of m_featureFlags hold the triangle's
// index in the mesh (pTrianglesArray is the mesh's triangle array).

// The triangle array most recently walked by scMesh (scMesh.cpp). PS2 defines it in scTriangle.cpp, this unit.
// GLOBAL: LEGORACERS2 0x6ff018
scTriangle* pTrianglesArray;

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN: dead variable of PS2 scTriangle.cpp (name from the link map, type from the name); 0x6ff020, nothing
// refers to it.
scTriangle* pCurrentTriangle;

// A found feature is marked by its two bit fields (m_tri, m_index), written out at each site (no helper: it
// would cost inliner budget).

// The sphere touches a corner (p_rel = centre - corner): adds the corner contact. Shared by both corner cases.
// The caller tests the squared length and passes the length; the vertex is fetched here, from the corner index.
inline int AddCornerContact(const scTriangle* p_tri, const scSphere& p_sphere, Vector& p_rel, float p_len, int p_i, scColl& p_coll)
{
	scVertex* p_vertex = p_tri->m_Verts[p_i];
	if (p_len < 0.0001f) {
		return 0;
	}
	p_rel *= -1.0f / p_len;
	cCollisionInfo* rec = p_coll.AddPointCollision(p_vertex);
	if (rec == 0) {
		return 0;
	}
	rec->m_PointA = p_vertex->m_Position;
	rec->m_Tri = 1;
	rec->m_Index = p_tri - pTrianglesArray;
	rec->m_Normal = p_vertex->m_Normal;
	rec->m_Normal *= -1.0f;
	rec->m_DepthDir = rec->m_Normal;
	rec->m_Depth = p_sphere.FindCollisionDepth(rec->m_PointA, rec->m_DepthDir);
	return 1;
}

// The sphere against one triangle: p_dist is the distance of the centre from the plane. Adds the
// feature the sphere touches (the face, an edge or a corner) to the hits.
// FUNCTION: LEGORACERS2 0x50b4a0
int scTriangle::Intersect(const scSphere& p_sphere, float p_dist, scColl& p_coll) const
{
	int prev = 2;
	float rem = p_sphere.m_RadiusSq - p_dist * p_dist;
	Vector rel = p_sphere.m_Centre;
	rel -= m_Verts[2]->m_Position;

	for (int i = 0; i < 3; i++) {
		Vector edge = m_Verts[i]->m_Position;
		edge -= m_Verts[prev]->m_Position;
		Vector c;
		c.Cross(edge, m_Normal);
		float side = (c.DotXZY(rel)); // UNSURE-PAREN: one layer around the dot keeps the y product's stack copy (popped after the sum) // PORT: grouped as the original
		if (side > 0.0f) {
			float lenSq = edge.GetLengthSquared();
			float inv = 1.0f / lenSq;
			if (inv * side * side > rem) {
				return 0;
			}
			float dot = rel.Dot(edge);
			if (dot < 0.0f) {
				float r2 = rel.GetLengthSquared();
				if (r2 > p_sphere.m_RadiusSq) {
					return 0;
				}
				return AddCornerContact(this, p_sphere, rel, sqrtf(r2), prev, p_coll);
			}
			float dotSq = dot * dot;
			float proj = dotSq * inv;
			if (proj > lenSq) {
				rel -= edge;
				float r2 = rel.GetLengthSquared();
				if (r2 > p_sphere.m_RadiusSq) {
					return 0;
				}
				return AddCornerContact(this, p_sphere, rel, sqrtf(r2), i, p_coll);
			}
			float r2 = rel.GetLengthSquared();
			if (r2 - proj > p_sphere.m_RadiusSq) {
				return 0;
			}
			float t = dot * inv;
			edge *= t;
			return AddSphereEdgeContact(this, &p_sphere, m_Verts[prev], m_Verts[i], &edge, m_Verts[prev], t, &p_coll);
		}
		rel -= edge;
		prev = i;
	}
	return AddSphereFaceContact(this, &m_Normal, p_sphere.m_Radius, &p_sphere.m_Centre, p_dist, &p_coll);
}

inline void FreeVertex(scColl* p_h, int p_i)
{
	p_h->m_Verts[p_i] = (scVertex*) (intptr_t) p_h->m_FreeHeads[1]; // PORT: slots hold pointers or free indices
	p_h->m_FreeHeads[1] = p_i;
	p_h->m_numB--;
}

// A new vertex feature (not already a feature, an edge end or a corner of a feature triangle).
// FUNCTION: LEGORACERS2 0x50b910
inline cCollisionInfo* scColl::AddPointCollision(const scVertex* p_v)
{
	if (FindPoint(p_v) >= 0) {
		return 0;
	}
	if (FindEdgeWithPoint(p_v) >= 0) {
		return 0;
	}
	if (FindPlaneWithPoint(p_v) >= 0) {
		return 0;
	}
	int n = m_numB;
	if (n >= 0x20) {
		return 0;
	}

	int slot = n;
	if (m_FreeHeads[1] >= 0) {
		slot = m_FreeHeads[1];
		m_FreeHeads[1] = (int) (intptr_t) m_Verts[slot];
	}
	m_numB = n + 1;
	m_Verts[slot] = p_v;
	return (cCollisionInfo*) &m_RecsB[slot];
}

// The sphere is in front of the triangle's face: adds the face feature (scColl::AddPlaneCollision, which drops the
// corner and edge features it covers). p_dist is the sphere's distance from the plane.
// FUNCTION: LEGORACERS2 0x50ba00
int AddSphereFaceContact(const scTriangle* p_tri, const Vector* p_normal, float p_radius, const Vector* p_centre, float p_dist, scColl* p_hits)
{
	float depth = p_radius - p_dist;
	cCollisionInfo* rec = p_hits->AddPlaneCollision(p_tri);
	if (rec == 0) {
		return 0;
	}

	rec->m_Normal = *p_normal;
	rec->m_Normal *= -1.0f;
	rec->m_DepthDir = rec->m_Normal;
	rec->m_Depth = depth;
	rec->m_PointA = *p_centre;
	float push = -p_dist;
	rec->m_PointA.AddScaled(*p_normal, push);
	rec->m_Tri = 1;
	rec->m_Index = p_tri - pTrianglesArray;
	return 1;
}

// FUNCTION: LEGORACERS2 0x50bbd0
inline int scColl::FindEdgeWithPoint(const scVertex* p_v) const
{
	int n = m_numC;
	const scEdge* edge = m_Edges;
	for (; n > 0; n--, edge++) {
		if (edge->m_pA == p_v || edge->m_pB == p_v) {
			return m_numC - n;
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x50bc00
inline int scColl::FindPoint(const scVertex* p_v) const
{
	const scVertex* const* v = m_Verts;
	int n = m_numB;
	for (; n > 0; n--, v++) {
		if (*v == p_v) {
			return m_numB - n;
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x50bc30
inline void scColl::FreeEdge(int p_i)
{
	m_Edges[p_i].m_pA = (scVertex*) (intptr_t) m_FreeHeads[0];
	m_Edges[p_i].m_pB = (scVertex*) (intptr_t) m_FreeHeads[0];
	m_FreeHeads[0] = p_i;
	m_numC--;
}

// Drops the edge feature whose contact record is p_rec. UNSURE-NAME HELPER-FIT: PS2 has no symbol for it, but
// the original calls it, so it is a function here.
inline void scColl::FreeEdgeCollision(cCollisionInfo* p_rec)
{
	FreeEdge((int) (p_rec - (cCollisionInfo*) m_RecsC));
}

// PS2 scColl::AddEdgeCollision(const scVertex*, const scVertex*, const scTriangle*) (multidef in scTriangle.cpp =
// inline): a new edge feature a - b, 0 when the edge is known, an edge of a feature face or the list is full. The
// sphere test passes no triangle (PS2 0x22ad74: a3 = 0); the box test passes the triangle, which links a known edge.
inline cCollisionInfo* scColl::AddEdgeCollision(scVertex* p_a, scVertex* p_b, const scTriangle* p_tri)
{
	int known = FindEdge(p_a, p_b);
	if (p_tri == 0) {
		if (known >= 0) {
			return 0;
		}
		if (FindPlaneWithEdge(p_a, p_b) >= 0) {
			return 0;
		}
		int n = m_numC;
		if (n >= 0x20) {
			return 0;
		}
		int idx = n;
		if (m_FreeHeads[0] >= 0) {
			idx = m_FreeHeads[0];
			m_FreeHeads[0] = (int) (intptr_t) m_Edges[idx].m_pA;
		}
		m_numC = n + 1;
		m_Edges[idx].m_pA = p_a;
		m_Edges[idx].m_pB = p_b;
		DeleteEdgeLinks(p_a, p_b);
		return (cCollisionInfo*) &m_RecsC[idx];
	}
	if (FindPlaneWithEdge(p_a, p_b) >= 0) {
		return 0;
	}
	if (known >= 0) {
		m_Edges[known].m_pD = p_tri;
		return 0;
	}
	int n = m_numC;
	if (n >= 0x20) {
		return 0;
	}
	int idx = n;
	if (m_FreeHeads[0] >= 0) {
		idx = m_FreeHeads[0];
		m_FreeHeads[0] = (int) (intptr_t) m_Edges[idx].m_pA;
	}
	m_numC = n + 1;
	m_Edges[idx].m_pA = p_a;
	m_Edges[idx].m_pB = p_b;
	m_Edges[idx].m_pC = p_tri;
	m_Edges[idx].m_pD = 0;
	DeleteEdgeLinks(p_a, p_b);
	return (cCollisionInfo*) &m_RecsC[idx];
}

// this = a * (1 - t) + b * t
// FUNCTION: LEGORACERS2 0x50c9b0
inline int scVertex::Interpolate(scVertex* p_v0, scVertex* p_v1, float p_t)
{
	float t = p_t; // UNSURE-FORM
	float inv = 1.0f - t;
	m_Position.x = t * p_v1->m_Position.x + inv * p_v0->m_Position.x;
	m_Position.y = t * p_v1->m_Position.y + inv * p_v0->m_Position.y;
	m_Position.z = t * p_v1->m_Position.z + inv * p_v0->m_Position.z;
	float bx = t * p_v1->m_Normal.x;
	m_Normal.x = inv * p_v0->m_Normal.x + bx;
	m_Normal.y = t * p_v1->m_Normal.y + inv * p_v0->m_Normal.y;
	m_Normal.z = t * p_v1->m_Normal.z + inv * p_v0->m_Normal.z;
	return 1;
}

// The sphere touches the edge a - b at the fraction p_t along it: adds an edge feature with the
// interpolated normal. Returns 0 when the edge is already known or an edge of a feature triangle.
// FUNCTION: LEGORACERS2 0x50bc70
int AddSphereEdgeContact(const scTriangle* p_tri, const scSphere* p_sphere, scVertex* p_v0, scVertex* p_v1, const Vector* p_unused2, scVertex* p_unused3, float p_t, scColl* p_hits)
{
	cCollisionInfo* rec = p_hits->AddEdgeCollision(p_v0, p_v1, 0);
	if (rec == 0) {
		return 0;
	}

	rec->m_Tri = 1;
	rec->m_Index = p_tri - pTrianglesArray;

	scVertex hit;
	hit.Interpolate(p_v0, p_v1, p_t);
	rec->m_PointA = hit.m_Position;
	rec->m_Normal = hit.m_Normal;

	// The Dot inside GetLengthSquared() is called out of line, as in the original.
	float lenSq = rec->m_Normal.GetLengthSquared();
	if (lenSq < 0.00001f) {
		return 0;
	}

	float len = -sqrtf(lenSq);
	rec->m_Normal *= 1.0f / len;
	rec->m_DepthDir = rec->m_Normal;
	rec->m_Depth = p_sphere->FindCollisionDepth(rec->m_PointA, rec->m_Normal);
	return 1;
}

// The triangle slot that has p_a or p_b as a corner.
// FUNCTION: LEGORACERS2 0x50bea0
inline int scColl::FindPlaneWithEdge(scVertex* p_v0, scVertex* p_v1)
{
	int n = m_numA;
	const scTriangle** t = m_Tris;
	for (; n > 0; n--, t++) {
		scVertex* const* v = (*t)->m_Verts;
		int j;
		for (j = 0; j < 3; j++, v++) {
			if (*v == p_v0 || *v == p_v1) {
				return m_numA - n;
			}
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x50bef0
inline int scColl::FindEdge(scVertex* p_v0, scVertex* p_v1)
{
	int left = m_numC;
	scEdge* edge = m_Edges;
	for (; left > 0; left--, edge++) {
		if (edge->m_pA == p_v0 && edge->m_pB == p_v1) {
			return m_numC - left;
		}
	}
	return -1;
}

// STAND-IN, size fitted: PS2 scTriangle::ComputePlane is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (400 bytes, 7 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void scTriangle::ComputePlane()
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++;

	const Vector& a = m_Verts[0]->m_Position;
	const Vector& b = m_Verts[1]->m_Position;
	const Vector& c = m_Verts[2]->m_Position;
	float ux = b.x - a.x;
	float uy = b.y - a.y;
	float uz = b.z - a.z;
	float vx = c.x - a.x;
	float vy = c.y - a.y;
	float vz = c.z - a.z;

	m_Normal.x = uy * vz - uz * vy;
	m_Normal.y = uz * vx - ux * vz;
	m_Normal.z = ux * vy - uy * vx;

	float length = (float) sqrt(m_Normal.x * m_Normal.x + m_Normal.y * m_Normal.y + m_Normal.z * m_Normal.z);
	if (length > 0.0f) {
		m_Normal.x /= length;
		m_Normal.y /= length;
		m_Normal.z /= length;
	}

	m_D = -(m_Normal.x * a.x + m_Normal.y * a.y + m_Normal.z * a.z);
}

// STAND-IN, size fitted: PS2 scTriangle::Reset is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void scTriangle::Reset(scVertex* p_verts, int p_a, int p_b, int p_c)
{
	volatile int fill;

	rand();
	fill++;
}

// Frees the vertex features of a and b (an edge covers its end points).
// FUNCTION: LEGORACERS2 0x50bf30
void scColl::DeleteEdgeLinks(scVertex* p_v0, scVertex* p_v1)
{
	int i = FindPoint(p_v0);
	if (i >= 0) {
		m_Verts[i] = (scVertex*) (intptr_t) m_FreeHeads[1];
		m_FreeHeads[1] = i;
		m_numB--;
	}
	i = FindPoint(p_v1);
	if (i >= 0) {
		m_Verts[i] = (scVertex*) (intptr_t) m_FreeHeads[1];
		m_FreeHeads[1] = i;
		m_numB--;
	}
}

// STAND-IN, size fitted: PS2 scTriangle::ResetTerrain is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
void scTriangle::ResetTerrain(scVertex* p_a, scVertex* p_b, scVertex* p_c)
{
	m_Verts[0] = p_a;
	m_Verts[1] = p_b;
	m_Verts[2] = p_c;
	ComputePlane();
}

// A ray against the triangle: hits when the ray starts in front of the plane, points into it, the
// hit is nearer than the t in p_c's depth field and lies inside the three edges. Fills the record p_c.
// FUNCTION: LEGORACERS2 0x50bfd0
int scTriangle::RayIntersect(const Vector& p_origin, const Vector& p_dir, cCollisionInfo& p_out) const
{
	const float eps = 0.0000001f; // UNSURE-NAME UNSURE-FORM
	float dist = m_D - p_origin.Dot(m_Normal);
	if (dist <= eps) {
		float denom = m_Normal.Dot(p_dir);
		if (denom > -eps) {
			return 0;
		}

		float t = dist / denom;
		if (t <= p_out.m_Depth && t >= 0.0f) {
			Vector hitPos;
			hitPos = p_origin;
			hitPos.AddScaled(p_dir, t);

			Vector edge = m_Verts[1]->m_Position;
			Vector toHit = m_Verts[0]->m_Position;
			edge -= toHit;
			toHit -= hitPos;
			Vector cross;
			cross.Cross(toHit, edge);
			if (m_Normal.Dot(cross) >= -eps) {
				edge = m_Verts[2]->m_Position;
				toHit = m_Verts[1]->m_Position;
				edge -= toHit;
				toHit -= hitPos;
				cross.Cross(toHit, edge);
				if (m_Normal.Dot(cross) >= -eps) {
					edge = m_Verts[0]->m_Position;
					toHit = m_Verts[2]->m_Position;
					edge -= toHit;
					toHit -= hitPos;
					cross.Cross(toHit, edge);
					if (m_Normal.Dot(cross) >= -eps) {
						p_out.m_Depth = t;
						p_out.m_Normal = m_Normal;
						p_out.m_PointA = hitPos;
						// the ray hit sets the flags word directly (its update is not held behind the stores above)
						p_out.m_FeatureFlags |= 2;
						p_out.m_FeatureFlags = (unsigned short) ((this - pTrianglesArray) * 4) | (p_out.m_FeatureFlags & 3);
						p_out.m_DepthDir = m_Normal;
						return 1;
					}
				}
			}
		}
	}

	return 0;
}

// The corner with the smallest dot product with p_dir.
// FUNCTION: LEGORACERS2 0x50c390
scVertex* scTriangle::FindMin(const Vector& p_dir) const
{
	scVertex* v0 = m_Verts[0];
	float d0 = (v0->m_Position.y * p_dir.y + v0->m_Position.z * p_dir.z) + v0->m_Position.x * p_dir.x; // PORT: grouped as the original
	scVertex* best = v0;
	scVertex* v1 = m_Verts[1];
	float d1 = (v1->m_Position.y * p_dir.y + v1->m_Position.z * p_dir.z) + v1->m_Position.x * p_dir.x; // PORT: grouped as the original
	if (d1 < d0) {
		best = v1;
		d0 = d1;
	}
	scVertex* v2 = m_Verts[2];
	if ((v2->m_Position.y * p_dir.y + v2->m_Position.z * p_dir.z) + v2->m_Position.x * p_dir.x < d0) { // PORT: grouped as the original
		return v2;
	}
	return best;
}

// PS2 scColl::AddPlaneCollision(const scTriangle*) (multidef in scTriangle.cpp = inline): a new face feature for p_tri,
// 0 when the face list is full or a feature face is coplanar. The corner features it covers are dropped first.
inline cCollisionInfo* scColl::AddPlaneCollision(const scTriangle* p_tri)
{
	if (m_numA >= 0x10) {
		return 0;
	}
	DeletePlaneLinks(p_tri);
	if (FindCoplanarPlane(p_tri->m_Normal) >= 0) {
		return 0;
	}
	int slot = m_numA;
	if (m_FreeHeads[2] >= 0) {
		slot = m_FreeHeads[2];
		m_FreeHeads[2] = (int) (intptr_t) m_Tris[slot];
	}
	m_numA++;
	m_Tris[slot] = p_tri;
	return (cCollisionInfo*) &m_RecsA[slot];
}

// STAND-IN, size fitted: PS2 scTriangle::Overlap is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scTriangle::Overlap(const scOBox& p_box, Vector* p_axis, float* p_min, float* p_max, float* p_depth) const
{
	rand(); rand(); rand(); rand(); rand();

	return 0;
}

// STAND-IN, size fitted: PS2 scTriangle::FindMinBoxOverlap is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scTriangle::FindMinBoxOverlap(const scOBox& p_box, Vector& p_axis, float& p_depth, int& p_index) const
{
	rand();

	return 0;
}

// A box against one triangle: adds the feature the box rests on (the face, a corner or an edge).
// FUNCTION: LEGORACERS2 0x50c410
int scTriangle::Intersect(const scOBox& p_box, scColl& p_coll) const
{
	Vector axis;
	float depth;
	int kind;

	if (!FastMinAxisOverlap(p_box, axis, depth, kind)) {
		return 0;
	}

	switch (kind) {
	case 0: {
		cCollisionInfo* rec = p_coll.AddPlaneCollision(this);
		if (rec != 0) {
			p_box.FindMax(axis, &rec->m_PointA);
			rec->m_Depth = depth;
			rec->m_Normal = axis;
			rec->m_DepthDir = axis;
			float d = -depth;
			rec->m_PointA.AddScaled(axis, d);
			rec->m_Tri = 1;
			rec->m_Index = this - pTrianglesArray;
			return 1;
		}
		break;
	}
	case 1:
	case 2:
	case 3: {
		scVertex* v = FindMin(axis);
		cCollisionInfo* rec = p_coll.AddPointCollision(v);
		if (rec != 0) {
			rec->m_PointA = v->m_Position;
			rec->m_Normal = axis;
			// Flags are set between the two normal copies (source order of the copies).
			rec->m_Tri = 1;
			rec->m_Index = this - pTrianglesArray;
			rec->m_DepthDir = rec->m_Normal;
			rec->m_Depth = p_box.FindCollisionDepth(rec->m_PointA, rec->m_Normal);
			return 1;
		}
		break;
	}
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12: {
		int second[3];
		int first[3];
		second[1] = 2;
		second[2] = 2;
		second[0] = 1;
		first[0] = 0;
		first[1] = 0;
		first[2] = 1;
		int edge = kind - 4;
		int axisIdx = edge / 3;
		int k = edge - axisIdx * 3;
		scVertex* vb = m_Verts[second[k]];
		scVertex* va = m_Verts[first[k]];
		cCollisionInfo* rec = p_coll.AddEdgeCollision(vb, va, this);
		if (rec == 0) {
			return 0;
		}
		Vector corner;
		p_box.FindMax(axis, &corner);
		Vector cr;
		cr.Cross(axis, p_box.m_Axis[axisIdx]);
		float cornerDot = corner.Dot(cr);
		Vector d = va->m_Position;
		d -= vb->m_Position;
		// One variable holds the denominator and then the fraction.
		float t = d.Dot(cr);
		if (AbsBits(t) < 0.0000001f) {
			// FreeEdge is a call here but the later vertex constructors inline.
			p_coll.FreeEdgeCollision(rec);
			return 0;
		}
		t = (cornerDot - cr.Dot(vb->m_Position)) / t;
		scVertex tmp;
		tmp.Interpolate(vb, va, t);
		rec->m_PointA = tmp.m_Position;
		return 1;
	}
	}
	return 0;
}


// The triangle slot that has p_v as a corner.
// FUNCTION: LEGORACERS2 0x50ca30
inline int scColl::FindPlaneWithPoint(const scVertex* p_v) const
{
	const scTriangle* const* t = m_Tris;
	int n = m_numA;
	for (; n > 0; n--, t++) {
		const scTriangle* tri = *t;
		if (tri->m_Verts[0] == p_v || tri->m_Verts[1] == p_v || tri->m_Verts[2] == p_v) {
			return m_numA - n;
		}
	}
	return -1;
}

// The triangle slot whose normal is almost p_normal.
// FUNCTION: LEGORACERS2 0x50ca70
inline int scColl::FindCoplanarPlane(const Vector& p_normal) const
{
	const scTriangle* const* tri = m_Tris;
	int cnt = m_numA;
	for (; cnt > 0; cnt--, tri++) {
		if ((*tri)->m_Normal.Dot(p_normal) > 0.99f) {
			return m_numA - cnt;
		}
	}
	return -1;
}

// Drops the vertex and edge features that touch the triangle's corners.
// FUNCTION: LEGORACERS2 0x50cad0
inline void scColl::DeletePlaneLinks(const scTriangle* p_tri)
{
	int corner;
	for (corner = 0; corner < 3; corner++) {
		int i = FindPoint(p_tri->m_Verts[corner]);
		if (i >= 0) {
			FreeVertex(this, i);
		}
		i = FindEdgeWithPoint(p_tri->m_Verts[corner]);
		if (i >= 0) {
			FreeEdge(i);
		}
	}
}

// The least penetration axis of the box and the triangle: returns the axis (pointing from the box
// into the triangle), its depth and which of the 13 candidates it is (0 face, 1-3 box axes, 4-12 edges).
// FUNCTION: LEGORACERS2 0x50cba0
int scTriangle::FastMinAxisOverlap(const scOBox& p_box, Vector& p_axis, float& p_depth, int& p_index) const
{
	sSatAxis axes[13];
	if (!FastOverlap(p_box, axes)) {
		return 0;
	}

	sSatAxis* axis = axes;
	int i;
	p_index = 0;
	p_depth = 10000000.0f;
	for (i = 0; i < 4; i++, axis++) {
		float sum = axis->m_Max + axis->m_Radius;
		float diff = axis->m_Radius - axis->m_Min;
		if (axis->m_Axis.DotXZY(m_Normal) > 0.0f) { // PORT: grouped as the original
			if (sum < p_depth - 0.01f) {
				p_index = i;
				p_depth = sum;
				axis->m_Axis *= -1.0f;
			}
		}
		else if (p_depth - 0.001f > diff) {
			p_index = i;
			p_depth = diff;
		}
	}

	for (; i < 13; i++, axis++) {
		float sum = axis->m_Max + axis->m_Radius;
		float diff = axis->m_Radius - axis->m_Min;
		float z = axis->m_Axis.z;
		float y = axis->m_Axis.y;
		float x = axis->m_Axis.x;
		float lenSq = ((z * z) + x * x) + y * y;
		if (lenSq >= 0.0000001f) {
			float inv = 1.0f / sqrtf(lenSq);
			if (sum < diff) {
				float depth = inv * sum;
				if (depth < p_depth - 0.001f) {
					p_index = i;
					p_depth = depth;
					axis->m_Axis *= -inv;
				}
			}
			else {
				float depth = inv * diff;
				if (depth < p_depth - 0.01f) {
					p_index = i;
					p_depth = depth;
					axis->m_Axis.x = inv * axis->m_Axis.x;
					axis->m_Axis.y = inv * axis->m_Axis.y;
					axis->m_Axis.z = inv * axis->m_Axis.z;
				}
			}
		}
	}

	p_axis = axes[p_index].m_Axis;
	return 1;
}

// Clears the sign bit of a float in place (the in-place form of maths.h AbsBits). UNSURE-NAME
static inline void AbsInPlace(float& p_x)
{
	unsigned int* bits = (unsigned int*) &p_x;
	*bits &= 0x7fffffff;
}

// Sibling of maths.h AbsBits: taking the float by value lets the caller keep hi on the x87 stack
// across the sign check instead of spilling and reloading it on every inlined edge axis. UNSURE-NAME
static inline unsigned int SignBit(float p_val)
{
	return (*(unsigned int*) &p_val) & 0x80000000;
}

// One of the box's axes; p_d1 / p_d2 come in as the projections of the triangle's edges and are turned into the
// projections of its other two vertices in place. UNSURE-NAME
inline int sSatAxis::BoxAxis(const Vector* p_axis, float p_radius, const Vector* p_p, float p_d1, float p_d2)
{
	m_Axis = *p_axis;
	m_Radius = p_radius;
	float s = p_p->Dot(m_Axis);
	p_d1 += s;
	p_d2 += s;
	m_Min = s > p_d1 ? p_d1 : s;
	m_Min = m_Min > p_d2 ? p_d2 : m_Min;
	m_Max = s <= p_d1 ? p_d1 : s;
	m_Max = m_Max <= p_d2 ? p_d2 : m_Max;
	return Separated();
}

// Axis 0 (triangle face normal) of the box-triangle SAT; PS2 keeps it as an inline returning 0/1
// matching BoxAxis and EdgeAxis. Passing the half extents by value so VC6
// loads m_Half before multiplying the abs-dot (avoiding lower_x87_tuple's indirect-src0 swap). UNSURE-NAME
static inline int PlaneAxis(sSatAxis* p_out, const Vector& p_normal, float p_d, const scOBox& p_box, float hx, float hy, float hz)
{
	const Vector* A0 = &p_box.m_Axis[0];
	const Vector* A1 = &p_box.m_Axis[1];
	const Vector* A2 = &p_box.m_Axis[2];
	float d = p_d;
	float nx = p_normal.x;
	float ny = p_normal.y;
	float nz = p_normal.z;
	// PORT: grouped as the original
	p_out->m_Radius = ((hx * AbsBits(((nz * A0->z) + (nx * A0->x)) + ny * A0->y))
		+ (hz * AbsBits((ny * A2->y) + (nx * A2->x) + nz * A2->z)))
		+ (hy * AbsBits((ny * A1->y) + (nx * A1->x) + nz * A1->z));
	p_out->m_Min = d - ((nx * p_box.m_Centre.x) + (ny * p_box.m_Centre.y) + nz * p_box.m_Centre.z);
	if (AbsBits(p_out->m_Min) > p_out->m_Radius) {
		return 1;
	}
	p_out->m_Axis.x = nx;
	p_out->m_Axis.y = ny;
	p_out->m_Axis.z = nz;
	p_out->m_Max = p_out->m_Min;
	return 0;
}

// A box against the triangle: the separating axis test over the triangle normal, the box's three
// axes and the nine edge cross products. Fills the 13 axis records and returns 1 when no axis
// separates them. The box is read as floats: centre (0), axes (3, 6, 9), half extents (12).
// Axis 0 goes through PlaneAxis; the edges stay scalar for axes 1-3 and are packed into vectors after that.
// FUNCTION: LEGORACERS2 0x50cdb0
int scTriangle::FastOverlap(const scOBox& p_box, sSatAxis* p_out) const
{
	if (PlaneAxis(p_out, m_Normal, m_D, p_box, p_box.m_Half.x, p_box.m_Half.y, p_box.m_Half.z)) {
		return 0;
	}
	p_out++;

	// PS2 0x22c9e4-0x22c9ec holds &p_box.m_Half.x/y/z in registers alongside the box axes. UNSURE-REF
	const float& hx = p_box.m_Half.x;
	const float& hy = p_box.m_Half.y;
	const float& hz = p_box.m_Half.z;
	const Vector* A0 = &p_box.m_Axis[0];
	const Vector* A1 = &p_box.m_Axis[1];
	const Vector* A2 = &p_box.m_Axis[2];

	float bx = m_Verts[0]->m_Position.x;
	float by = m_Verts[0]->m_Position.y;
	float bz = m_Verts[0]->m_Position.z;
	float e01x = m_Verts[1]->m_Position.x - bx;
	float e01y = m_Verts[1]->m_Position.y - by;
	float e01z = m_Verts[1]->m_Position.z - bz;
	float e02x = m_Verts[2]->m_Position.x - bx;
	float e02y = m_Verts[2]->m_Position.y - by;
	float e02z = m_Verts[2]->m_Position.z - bz;
	Vector rel(bx - p_box.m_Centre.x, by - p_box.m_Centre.y, bz - p_box.m_Centre.z);

	// UNSURE-PAREN: which products are bracketed is fitted to the original's instruction order.
	float e01a0 = ((e01y * A0->y) + (e01x * A0->x)) + (e01z * A0->z);
	float e02a0 = (e02y * A0->y) + (e02x * A0->x) + e02z * A0->z;
	if (p_out->BoxAxis(A0, p_box.m_Half.x, &rel, e01a0, e02a0)) {
		return 0;
	}
	p_out++;
	float e01a1 = (e01z * A1->z) + (e01y * A1->y) + e01x * A1->x;
	float e02a1 = (e02z * A1->z) + (e02y * A1->y) + e02x * A1->x;
	if (p_out->BoxAxis(A1, p_box.m_Half.y, &rel, e01a1, e02a1)) {
		return 0;
	}
	p_out++;
	float e01a2 = (e01y * A2->y) + (e01x * A2->x) + e01z * A2->z;
	float e02a2 = (e02y * A2->y) + (e02x * A2->x) + e02z * A2->z;
	if (p_out->BoxAxis(A2, p_box.m_Half.z, &rel, e01a2, e02a2)) {
		return 0;
	}
	p_out++;

	AbsInPlace(e01a1);
	AbsInPlace(e01a2);
	Vector f01(e01x, e01y, e01z);
	Vector f02(e02x, e02y, e02z);
	if (p_out->EdgeAxis(A0, &f01, (e01a1 * hz) + (e01a2 * hy), &rel, &f02)) {
		return 0;
	}
	p_out++;
	AbsInPlace(e02a1);
	AbsInPlace(e02a2);
	if (p_out->EdgeAxis(A0, &f02, e02a1 * hz + e02a2 * hy, &rel, &f01)) {
		return 0;
	}
	p_out++;
	Vector e12 = f02;
	e12 -= f01;
	float e12a2 = AbsBits(e12.Dot(*A2));
	float e12a1 = AbsBits(e12.Dot(*A1));
	if (p_out->EdgeAxis(A0, &e12, (e12a1 * hz) + e12a2 * hy, &rel, &f01)) {
		return 0;
	}
	p_out++;
	AbsInPlace(e01a0);
	AbsInPlace(e02a0);
	if (p_out->EdgeAxis(A1, &f01, e01a0 * hz + e01a2 * hx, &rel, &f02)) {
		return 0;
	}
	p_out++;
	if (p_out->EdgeAxis(A1, &f02, e02a0 * hz + e02a2 * hx, &rel, &f01)) {
		return 0;
	}
	p_out++;
	float e12a0 = AbsBits(e12.DotXYZ(*A0)); // PORT: grouped as the original
	if (p_out->EdgeAxis(A1, &e12, e12a0 * hz + e12a2 * hx, &rel, &f01)) {
		return 0;
	}
	p_out++;
	if (p_out->EdgeAxis(A2, &f01, e01a0 * hy + e01a1 * hx, &rel, &f02)) {
		return 0;
	}
	p_out++;
	if (p_out->EdgeAxis(A2, &f02, e02a0 * hy + e02a1 * hx, &rel, &f01)) {
		return 0;
	}
	p_out++;
	if (p_out->EdgeAxis(A2, &e12, e12a0 * hy + e12a1 * hx, &rel, &f01)) {
		return 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x50d740
inline int sSatAxis::Separated()
{
	if (m_Radius < m_Min || -m_Radius > m_Max) {
		return 1;
	} else {
		return 0;
	}
}

// this = the axis a x b; its extents are the projections of p_p and p_q (ordered).
// FUNCTION: LEGORACERS2 0x50d770
inline int sSatAxis::EdgeAxis(const Vector* p_u, const Vector* p_v, float p_radius, const Vector* p_p, const Vector* p_q)
{
	m_Axis.Cross(*p_u, *p_v);
	m_Radius = p_radius;
	float lo = p_p->Dot(m_Axis);
	float hi = p_q->Dot(m_Axis);
	unsigned int neg = SignBit(hi);
	if (neg) {
		m_Min = hi + lo;
		m_Max = lo;
	} else {
		m_Max = hi + lo;
		m_Min = lo;
	}
	return Separated();
}
