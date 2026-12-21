#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/Hull Hits.h"
#include "Engine/Collision/Hull Model.h"
#include "Engine/Collision/scSphere.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"

#include <math.h>

// Compilation unit 0x5052f0 - 0x507300: the oriented box (scOBox: centre, three axes, three
// half extents; 15 floats) and its tests. Starts with the maths.h initialiser pair (0x5052e0 /
// 0x5052f0). Contacts are appended to the contact buffer *pCollisionManager (at most 256).
//
// The members are used directly; the few places that walk floats (half extents by axis number, the nine
// axis floats in BuildBoundingBox) start from a member's address.

void FUN_00507120(Vector* p_dst, Vector p_v);
void FUN_00507170(Vector* p_dst, Vector p_v);

// FUNCTION: LEGORACERS2 0x505300
scOBox::scOBox()
{
	Vector zeroA;
	zeroA.Set(0, 0, 0);
	m_Centre = zeroA;
	Vector zeroB;
	zeroB.Set(0, 0, 0);
	m_Half = zeroB;
}

// UNSURE-NAME file-local helper (R2, restored from history: writing it out at the site does not reproduce it).
static inline float BoxDot(const Vector& p_a, const Vector& p_b) // HELPER-FIT
{
	return (p_a.y * p_b.y + p_a.z * p_b.z) + p_a.x * p_b.x; // PORT: grouped as the original
}

// FUNCTION: LEGORACERS2 0x505370
void scOBox::FindMin(const Vector& p_dir, Vector* p_out) const
{
	const Vector* dir = &p_dir;
	float proj0 = BoxDot(*dir, m_Axis[0]);
	float proj1 = BoxDot(*dir, m_Axis[1]);
	float proj2 = BoxDot(*dir, m_Axis[2]);

	if (proj0 < -0.05f) {
		proj0 = m_Half.x;
	}
	else if (proj0 > 0.05f) {
		proj0 = -m_Half.x;
	}
	else {
		proj0 = 0.0f;
	}
	if (proj1 < -0.05f) {
		proj1 = m_Half.y;
	}
	else if (proj1 > 0.05f) {
		proj1 = -m_Half.y;
	}
	else {
		proj1 = 0.0f;
	}
	if (proj2 < -0.05f) {
		proj2 = m_Half.z;
	}
	else if (proj2 > 0.05f) {
		proj2 = -m_Half.z;
	}
	else {
		proj2 = 0.0f;
	}

	Vector* out = p_out;
	*out = m_Centre;
	out->x = proj0 * m_Axis[0].x + out->x;
	out->y = proj0 * m_Axis[0].y + out->y;
	out->z = proj0 * m_Axis[0].z + out->z;
	out->x = proj1 * m_Axis[1].x + out->x;
	out->y = proj1 * m_Axis[1].y + out->y;
	out->z = proj1 * m_Axis[1].z + out->z;
	out->x = proj2 * m_Axis[2].x + out->x;
	out->y = proj2 * m_Axis[2].y + out->y;
	out->z = proj2 * m_Axis[2].z + out->z;
}

// FUNCTION: LEGORACERS2 0x5054d0
void scOBox::FindMax(const Vector& p_dir, Vector* p_out) const
{
	const Vector* dir = &p_dir;
	float proj0 = BoxDot(*dir, m_Axis[0]);
	float proj1 = BoxDot(*dir, m_Axis[1]);
	float proj2 = BoxDot(*dir, m_Axis[2]);

	if (proj0 < -0.05f) {
		proj0 = -m_Half.x;
	}
	else if (proj0 > 0.05f) {
		proj0 = m_Half.x;
	}
	else {
		proj0 = 0.0f;
	}
	if (proj1 < -0.05f) {
		proj1 = -m_Half.y;
	}
	else if (proj1 > 0.05f) {
		proj1 = m_Half.y;
	}
	else {
		proj1 = 0.0f;
	}
	if (proj2 < -0.05f) {
		proj2 = -m_Half.z;
	}
	else if (proj2 > 0.05f) {
		proj2 = m_Half.z;
	}
	else {
		proj2 = 0.0f;
	}

	Vector* out = p_out;
	*out = m_Centre;
	out->x = proj0 * m_Axis[0].x + out->x;
	out->y = proj0 * m_Axis[0].y + out->y;
	out->z = proj0 * m_Axis[0].z + out->z;
	out->x = proj1 * m_Axis[1].x + out->x;
	out->y = proj1 * m_Axis[1].y + out->y;
	out->z = proj1 * m_Axis[1].z + out->z;
	out->x = proj2 * m_Axis[2].x + out->x;
	out->y = proj2 * m_Axis[2].y + out->y;
	out->z = proj2 * m_Axis[2].z + out->z;
}

// The sign bit of a float (the original passes the float through a stack slot).
inline unsigned int SignBit(float p_value)
{
	return *(unsigned int*) &p_value & 0x80000000;
}

// FUNCTION: LEGORACERS2 0x505630
int scOBox::Intersect(scSphere& p_sphere, int p_flag)
{
	float radius = p_sphere.m_Radius;
	Vector rel = p_sphere.m_Centre;
	float* half = &m_Half.x;
	float pen[3];
	float dist[3];
	unsigned int mask = 0;
	int i;

	rel.x = rel.x - m_Centre.x;
	rel.y = rel.y - m_Centre.y;
	rel.z = rel.z - m_Centre.z;

	for (i = 0; i < 3; i++) {
		Vector* ax = &m_Axis[i];
		float d = (rel.z * ax->z + rel.x * ax->x) + rel.y * ax->y;
		dist[i] = d;
		float a = AbsBits(d);
		pen[i] = radius + half[i] - a;
		if (pen[i] < 0.0f) {
			return 0;
		}
		mask |= a < half[i] ? 0 : 1 << i;
	}

	cCollisionInfo* c = &pCollisionManager->m_Contacts[pCollisionManager->m_Count];
	switch (mask) {
	case 0: {
		// inside the box: push out along the axis of least penetration
		float least = pen[0];
		mask = 1;
		if (pen[1] < pen[0]) {
			least = pen[1];
			mask = 2;
		}
		if (pen[2] < least) {
			mask = 4;
		}
	}
	case 1:
	case 2:
	case 4: {
		int axis = mask == 1 ? 0 : (mask != 2) + 1;
		const Vector* axes = m_Axis;
		float sgn;
		if (axes[axis].Dot(rel) > 0.0f) {
			sgn = -1.0f;
		}
		else {
			sgn = 1.0f;
		}
		c->m_Depth = pen[axis];
		c->m_Normal = axes[axis];
		c->m_Normal *= sgn;
		c->m_DepthDir = c->m_Normal;
		c->m_PointA = p_sphere.m_Centre;
		c->m_FeatureFlags &= 0xfffd;
		c->m_PointA.AddScaled(c->m_Normal, radius - pen[axis]);
		if (p_flag != 0) {
			c->m_PointA.AddScaled(c->m_DepthDir, c->m_Depth);
			c->m_Normal *= -1.0f;
			c->m_DepthDir = c->m_Normal;
		}
		pCollisionManager->CountContact(); // PS2: each case counts its own contact
		return 1;
	}
	case 3:
	case 5:
	case 6:
	case 7: {
		// outside an edge or a corner: push out along the offset from the nearest point
		Vector v(0.0f, 0.0f, 0.0f);
		if (mask & 1) {
			float s = SignBit(dist[0]) ? (radius - pen[0]) : -(radius - pen[0]);
			v.Set(s * m_Axis[0].x, s * m_Axis[0].y, s * m_Axis[0].z);
		}
		if (mask & 2) {
			float s = SignBit(dist[1]) ? (radius - pen[1]) : -(radius - pen[1]);
			v.AddScaled(m_Axis[1], s);
		}
		if (mask & 4) {
			float s = SignBit(dist[2]) ? (radius - pen[2]) : -(radius - pen[2]);
			v.AddScaled(m_Axis[2], s);
		}
		float lenSq = v.GetLengthSquared();
		if (lenSq > p_sphere.m_RadiusSq) {
			return 0;
		}
		float len = sqrtf(lenSq);
		v.SetScaled(v, 1.0f / len);
		float depth = radius - len;
		c->m_Depth = depth;
		c->m_Normal = v;
		c->m_DepthDir = v;
		c->m_PointA = p_sphere.m_Centre;
		c->m_PointA.AddScaled(c->m_DepthDir, radius - c->m_Depth);
		c->m_FeatureFlags &= 0xfffd;
		if (p_flag != 0) {
			c->m_PointA.AddScaled(c->m_DepthDir, c->m_Depth);
			c->m_Normal *= -1.0f;
			c->m_DepthDir = c->m_Normal;
		}
		pCollisionManager->CountContact();
		return 1;
	}
	default:
		return 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x505ae0
int scOBox::Overlap(const scOBox& p_other, Vector& p_rel, Vector* p_axes, float* p_depths) const
{
	p_rel = p_other.m_Centre;
	p_rel -= m_Centre;

	const Vector* A = m_Axis;
	const Vector* B = p_other.m_Axis;
	// Half extents of the two boxes. UNSURE-REF: reference locals reproduce the original order of every
	// radius sum (declared p_other first, then this box); author intent unverified.
	const float& bx = p_other.m_Half.x;
	const float& by = p_other.m_Half.y;
	const float& bz = p_other.m_Half.z;
	const float& ax = m_Half.x;
	const float& ay = m_Half.y;
	const float& az = m_Half.z;
	// The A-axis tests name the centre dot and both radii; the others write them in the expression.
	float ra, rb; // projected radius of this box / of p_other on the axis
	float t;      // |p_rel . axis|

	// absolute dot products of A's axes with B's axes: cNM = |A_n . B_m|
	float c00 = AbsBits(B[0].Dot(A[0]));
	float c01 = AbsBits(B[1].Dot(A[0]));
	float c02 = AbsBits(B[2].Dot(A[0]));
	*p_axes = A[0];
	t = p_rel.Dot(*p_axes);
	t = AbsBits(t);
	ra = ax;
	rb = (c01 * by + c02 * bz) + c00 * bx; // PORT: grouped as the original
	*p_depths = ra + rb - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	float c10 = AbsBits(B[0].Dot(A[1]));
	float c11 = AbsBits(B[1].Dot(A[1]));
	float c12 = AbsBits(B[2].Dot(A[1]));
	*p_axes = A[1];
	t = p_rel.Dot(*p_axes);
	t = AbsBits(t);
	ra = ay;
	rb = (c11 * by + c12 * bz) + c10 * bx; // PORT: grouped as the original
	*p_depths = ra + rb - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	float c20 = AbsBits(B[0].Dot(A[2]));
	float c21 = AbsBits(B[1].Dot(A[2]));
	float c22 = AbsBits(B[2].Dot(A[2]));
	*p_axes = A[2];
	t = p_rel.Dot(*p_axes);
	t = AbsBits(t);
	ra = az;
	rb = (c21 * by + c22 * bz) + c20 * bx; // PORT: grouped as the original
	*p_depths = ra + rb - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	*p_axes = B[0];
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = ((c00 * ax + c20 * az) + c10 * ay) + bx - t; // PORT: grouped as the original
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	*p_axes = B[1];
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = ((c01 * ax + c21 * az) + c11 * ay) + by - t; // PORT: grouped as the original
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	*p_axes = B[2];
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = ((c02 * ax + c22 * az) + c12 * ay) + bz - t; // PORT: grouped as the original
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	// cross products A_i x B_j
	p_axes->Cross(B[0], A[0]);
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = (c20 * ay + c10 * az) + (c02 * by + c01 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[0], A[1]);
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = (c20 * ax + c00 * az) + (c12 * by + c11 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[0], A[2]);
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = (c10 * ax + c00 * ay) + (c22 * by + c21 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[1], A[0]);
	t = AbsBits(p_rel.Dot(*p_axes));
	*p_depths = (c21 * ay + c11 * az) + (c02 * bx + c00 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[1], A[1]);
	// PORT: the last five cross tests sum (x + y) + z, as the original
	t = AbsBits(p_rel.DotXYZ(*p_axes));
	*p_depths = (c21 * ax + c01 * az) + (c12 * bx + c10 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[1], A[2]);
	t = AbsBits(p_rel.DotXYZ(*p_axes));
	*p_depths = (c11 * ax + c01 * ay) + (c22 * bx + c20 * bz) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[2], A[0]);
	t = AbsBits(p_rel.DotXYZ(*p_axes));
	*p_depths = (c22 * ay + c12 * az) + (c01 * bx + c00 * by) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[2], A[1]);
	t = AbsBits(p_rel.DotXYZ(*p_axes));
	*p_depths = (c22 * ax + c02 * az) + (c11 * bx + c10 * by) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	p_axes++;
	p_depths++;

	p_axes->Cross(B[2], A[2]);
	t = AbsBits(p_rel.DotXYZ(*p_axes));
	*p_depths = (c12 * ax + c02 * ay) + (c21 * bx + c20 * by) - t;
	if (*p_depths < 0.0f) {
		return 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x506580
int scOBox::FindMinBoxOverlap(const scOBox& p_other, Vector& p_rel, Vector& p_axis, float& p_depth, int& p_index) const
{
	Vector axes[15];
	float depths[15];
	float scale;
	int i;

	if (Overlap(p_other, p_rel, axes, depths) == 0) {
		return 0;
	}

	scale = 1.0f;
	p_depth = 1e6f;
	for (i = 0; i < 15; i++) {
		float z = axes[i].z;
		float y = axes[i].y;
		float x = axes[i].x;
		float lenSq = ((x * x) + (z * z)) + (y * y);
		if (lenSq >= 1e-7f) {
			float len = sqrtf(lenSq);
			depths[i] /= len;
			if (depths[i] < p_depth) {
				p_depth = depths[i];
				p_index = i;
				scale = len;
			}
		}
	}
	scale = RECIP(scale);
	i = p_index;
	p_axis = axes[i];
	p_axis.x = scale * p_axis.x;
	p_axis.y = scale * p_axis.y;
	p_axis.z = scale * p_axis.z;
	if (((p_axis.z * p_rel.z) + (p_axis.y * p_rel.y)) + (p_axis.x * p_rel.x) > 0.0f) {
		p_axis.x = p_axis.x * -1.0f;
		p_axis.y = p_axis.y * -1.0f;
		p_axis.z = p_axis.z * -1.0f;
	}
	return 1;
}


// FUNCTION: LEGORACERS2 0x5066f0
int scOBox::Intersect(scOBox& p_other)
{
	Vector rel;
	Vector axis;
	float depth;
	int index;

	if (FindMinBoxOverlap(p_other, rel, axis, depth, index) == 0) {
		return 0;
	}
	// Both axis tables are named once here; the edge case below indexes them.
	Vector* oaxes = p_other.m_Axis;
	Vector* axes = m_Axis;

	cCollisionInfo* c = &pCollisionManager->m_Contacts[pCollisionManager->m_Count];
	switch (index) {
	case 0:
	case 1:
	case 2: {
		Vector* point = &c->m_PointA;
		p_other.FindMax(axis, point);
		c->m_FeatureFlags &= 0xfffd;
		c->m_Normal = axis;
		c->m_DepthDir = axis;
		c->m_Depth = depth;
		point->AddScaled(c->m_Normal, -depth);
		pCollisionManager->CountContact(); // each case counts its own contact
		break;
	}
	case 3:
	case 4:
	case 5:
		FindMin(axis, &c->m_PointA);
		c->m_FeatureFlags &= 0xfffd;
		c->m_Normal = axis;
		c->m_DepthDir = axis;
		c->m_Depth = depth;
		pCollisionManager->CountContact();
		break;
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14: {
		int k = index - 6;
		int ia = k / 3;
		int ib = k - ia * 3;
		c->m_FeatureFlags &= 0xfffd;
		Vector* n = &c->m_Normal;
		*n = axis;
		c->m_DepthDir = axis;
		c->m_Depth = depth;
		Vector pA;
		Vector pB;

		FindMin(*n, &pA);
		p_other.FindMax(*n, &pB);
		// Edge against edge: move the support point of this box along its edge axes[ib] until it lies in the plane
		// through the other box's support point that contains the normal and the other edge oaxes[ia].
		Vector cross;
		cross.Cross(*n, oaxes[ia]);
		// UNSURE-PAREN: one bracket on each of the three dots (besides the one inside Vector::Dot)
		float denom = (axes[ib].Dot(cross));
		if (AbsBits(denom) < 1e-7f) {
			return 0;
		}
		c->m_PointA = pA;
		float t = ((pB.Dot(cross)) - (pA.Dot(cross))) / denom;
		c->m_PointA.AddScaled(axes[ib], t);
		pCollisionManager->CountContact();
		return 1;
	}
	default:
		return 1;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x5069e0
void scOBox::GetBoundingSphere(scSphere& p_sphere) const
{
	p_sphere.m_Centre = m_Centre;
	p_sphere.m_Radius = sqrtf(m_Half.DotXYZ(m_Half)); // PORT: grouped as the original
}

// 0x506a30 / 0x506b90 (GetPmin / GetPmax): the extent sums were UNPARENTHESISED on purpose before the port. VC6 regroups them to the original's
// (a0 + a2) + a1 only in this spelling (member access, no `float* f` view; explicit parentheses put the three
// Abs expansions in the wrong order). The grouping is behaviour.
// FUNCTION: LEGORACERS2 0x506a30
Vector scOBox::GetPmin() const
{
	Vector extent;
	extent.x = (AbsBits(m_Axis[0].x) * m_Half.x + AbsBits(m_Axis[2].x) * m_Half.z) + AbsBits(m_Axis[1].x) * m_Half.y; // PORT: grouped as the original
	extent.y = (AbsBits(m_Axis[0].y) * m_Half.x + AbsBits(m_Axis[2].y) * m_Half.z) + AbsBits(m_Axis[1].y) * m_Half.y; // PORT: grouped as the original
	extent.z = (AbsBits(m_Axis[0].z) * m_Half.x + AbsBits(m_Axis[2].z) * m_Half.z) + AbsBits(m_Axis[1].z) * m_Half.y; // PORT: grouped as the original
	Vector corner = m_Centre;
	corner -= extent;
	return corner;
}

// FUNCTION: LEGORACERS2 0x506b90
Vector scOBox::GetPmax() const
{
	Vector extent;
	extent.x = (AbsBits(m_Axis[0].x) * m_Half.x + AbsBits(m_Axis[2].x) * m_Half.z) + AbsBits(m_Axis[1].x) * m_Half.y; // PORT: grouped as the original
	extent.y = (AbsBits(m_Axis[0].y) * m_Half.x + AbsBits(m_Axis[2].y) * m_Half.z) + AbsBits(m_Axis[1].y) * m_Half.y; // PORT: grouped as the original
	extent.z = (AbsBits(m_Axis[0].z) * m_Half.x + AbsBits(m_Axis[2].z) * m_Half.z) + AbsBits(m_Axis[1].z) * m_Half.y; // PORT: grouped as the original
	Vector corner = m_Centre;
	corner += extent;
	return corner;
}

// FUNCTION: LEGORACERS2 0x506cf0
float scOBox::FindCollisionDepth(const Vector& p_origin, const Vector& p_dir) const
{
	const Vector* origin = &p_origin;
	const Vector* dir = &p_dir;
	const float* half = &m_Half.x;
	const Vector* axis = m_Axis;
	float best = 1e7f;
	int found = 0;
	int i;

	for (i = 3; i != 0; i--) {
		Vector n = *axis;
		float nx = n.x * dir->x;
		float ny = n.y * dir->y;
		if (((n.z * dir->z) + nx) + ny > 0.0f) {
			n *= -1.0f;
		}
		Vector rel = *origin;
		rel -= m_Centre;
		float dn = ((n.z * dir->z) + (n.x * dir->x)) + (n.y * dir->y);
		if (dn <= -1e-6f) {
			float hit = (-*half - rel.Dot(n)) / dn;
			if (hit < best) {
				best = hit;
				found = 1;
			}
		}
		half++;
		axis++;
	}
	if (!found) {
		return 0.0f;
	}
	if (best < 0.0f) {
		return 0.0f;
	}
	return best;
}

// FUNCTION: LEGORACERS2 0x506e60
void scOBox::BuildBoundingBox(cCollisionObject** p_list, int p_count, const Vector* p_min, const Vector* p_max)
{
	const Vector* pmin = p_min;
	const Vector* pmax = p_max;
	Vector lo;
	Vector hi;
	lo.x = 1e6f;
	lo.y = 1e6f;
	lo.z = 1e6f;
	hi.x = -1e6f;
	hi.y = -1e6f;
	hi.z = -1e6f;

	if (0 < p_count) {
		cCollisionObject** list = p_list;
		int count = p_count;
		do {
			if (*list != 0 && (*list)->m_pModel != 0) {
				scOBox box;
				(*list)->GetOBox(box);
				Vector bmax = box.GetPmax();
				Vector bmin = box.GetPmin();
				FUN_00507120(&lo, bmin);
				FUN_00507170(&hi, bmax);
			}
			list++;
			count--;
		} while (count != 0);
		if (lo.x <= hi.x && lo.y <= hi.y && lo.z <= hi.z) {
			goto haveBounds;
		}
	}
	{
		Vector dflt;
		dflt.Set(-0.1f, -0.1f, -0.1f);
		lo = dflt;
	}
	{
		Vector dflt;
		dflt.Set(0.1f, 0.1f, 0.1f);
		hi = dflt;
	}
haveBounds:
	if (pmin != 0) {
		if (lo.x < pmin->x) {
			lo.x = pmin->x;
		}
		if (lo.y < pmin->y) {
			lo.y = pmin->y;
		}
		if (lo.z < pmin->z) {
			lo.z = pmin->z;
		}
	}
	if (pmax != 0) {
		// the original compares hi first: a NaN keeps hi
		if (hi.x > pmax->x) {
			hi.x = pmax->x;
		}
		if (hi.y > pmax->y) {
			hi.y = pmax->y;
		}
		if (hi.z > pmax->z) {
			hi.z = pmax->z;
		}
	}
	m_Centre = hi;
	m_Half = hi;
	m_Centre.x = (lo.x + m_Centre.x) * 0.5f;
	m_Centre.y = (lo.y + m_Centre.y) * 0.5f;
	m_Centre.z = (lo.z + m_Centre.z) * 0.5f;
	m_Half -= lo;
	m_Half *= 0.5f;

	unsigned int col = 0;
	unsigned int row = 0;
	unsigned int base = 0;
	do {
		col = 0;
		do {
			if (row == col) {
				(&m_Axis[0].x)[base + col] = 1.0f; // base = row * 3 over the three axes
			}
			else {
				(&m_Axis[0].x)[base + col] = 0.0f;
			}
			col++;
		} while (col < 3);
		base += 3;
		row++;
	} while (base < 9);
}

// FUNCTION: LEGORACERS2 0x507120
void FUN_00507120(Vector* p_dst, Vector p_v)
{
	if (p_v.x < p_dst->x) {
		p_dst->x = p_v.x;
	}
	if (p_v.y < p_dst->y) {
		p_dst->y = p_v.y;
	}
	if (p_v.z < p_dst->z) {
		p_dst->z = p_v.z;
	}
}

// FUNCTION: LEGORACERS2 0x507170
void FUN_00507170(Vector* p_dst, Vector p_v)
{
	if (p_v.x > p_dst->x) {
		p_dst->x = p_v.x;
	}
	if (p_v.y > p_dst->y) {
		p_dst->y = p_v.y;
	}
	if (p_v.z > p_dst->z) {
		p_dst->z = p_v.z;
	}
}

// FUNCTION: LEGORACERS2 0x5071c0
int scEdge::ComputeDepthAndNormal(scOBox* p_box, cCollisionInfo* p_out)
{
	if (p_box == 0) {
		return 0;
	}

	if (m_pD != 0 && m_pC != 0) {
		p_out->m_Normal = m_pC->m_Normal;
		p_out->m_Normal += m_pD->m_Normal;
	}
	else {
		p_out->m_Normal = m_pA->m_Normal;
		p_out->m_Normal += m_pB->m_Normal;
	}
	float len = sqrtf(p_out->m_Normal.DotXYZ(p_out->m_Normal)); // PORT: grouped as the original
	if (len < 1e-4f) {
		return 0;
	}
	p_out->m_Normal *= 1.0f / len;
	p_out->m_Normal *= -1.0f;
	p_out->m_DepthDir = p_out->m_Normal;
	p_out->m_Depth = p_box->FindCollisionDepth(p_out->m_PointA, p_out->m_Normal);
	return 1;
}
