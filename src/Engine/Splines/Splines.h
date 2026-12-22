#ifndef SPLINE_H
#define SPLINE_H

#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"

class cModel;

// Weight matrix of a spline segment ("cubic basis"). Type 1, 2 and 4 are fixed matrices, any other
// type (3 is what cSpline uses) is a cardinal spline with the tension m_param. The second matrix
// is the derivative (used for the tangent).
// UNSURE-NAME (from the matrices CreateBasisMatrix builds)
enum eCubicSplineType {
	tSplineBSpline = 1,
	tSplineCatmullRom = 2,
	tSplineCardinal = 3,
	tSplineBezier = 4
};

// SIZE 0x88
class cCubicSpline {
public:
	cCubicSpline(int p_type, float p_param); // 0x4d15e0

	void CreateBasisMatrix(); // fill m_m / m_d from m_type and m_param
	void CreateFirstDerivative(); // fill m_d from m_m

	float m_M[16]; // 0x00 4 rows of cubic coefficients (constant, t, t^2, t^3)
	float m_D[16]; // 0x40 derivative rows (0, c1, 2 c2, 3 c3)
	int m_Type;    // 0x80
	float m_Param; // 0x84
	float CalcLenIntegral(float p_a, float p_b, float p_c, float p_d); // PS2, dead-stripped; STAND-IN body
	float GetCurve(int p_index, float p_t); // PS2, dead-stripped; STAND-IN body
};

// One control point of a spline (0x20 bytes, also the layout in the object description).
// SIZE 0x20
struct sSplinePoint {
	Vector m_Pos;            // 0x00
	Vector m_Up;             // 0x0c second curve interpolated like the position (an up vector)
	float m_Length;         // 0x18 length of the segment starting here
	unsigned int m_Flags;   // 0x1c bit 0: the segment is a straight line
};

// Object description of a cSpline (PS2 sInitSpline): the head, then from 0x34 on (not the sObjectDesc placement).
// SIZE 0x64 (0x44 header + 0x20 per point; one point declared)
struct sInitSpline : public sInitCObject {
	int m_Closed;           // 0x34
	int m_Count;            // 0x38
	int m_Type;          // 0x3c UNSURE-NAME
	float m_Tension;        // 0x40
	sSplinePoint m_Points[1]; // 0x44
};

// A spline through control points (the editor's "Control Point" objects), used as a path by
// cSplineSkeleton, cSplineLinker and cSpotLightLinker. In a development build (app slot 5) it
// builds a model of the path to draw.
// SIZE 0x17c
// VTABLE: LEGORACERS2 0x5369e8
class cSpline : public cObject {
public:
	virtual void ShutDownObject(); // out of line (PS2)
	static short BitMapNum;     // PS2 cSpline::BitMapNum (0x67b7c4): the arrow texture
	static short MaterialIndex; // PS2 cSpline::MaterialIndex (0x67b798): the material of the path model

	cSpline(sInitSpline* p_desc); // 0x4d0c80, out of line
	virtual ~cSpline();           // 0x4d0e70 (scalar deleting) / 0x4d0ee0
	virtual void InitialiseObject();  // 0x4d0e90

	void GetPoint(Vector& p_out, int p_index, float p_t) const;              // position on a segment
	void GetDirection(Vector& p_out, int p_index, float p_t) const;              // tangent
	void GetNormal(Vector& p_out, int p_index, float p_t) const;              // the up vector
	void MakeSectionVertices(int& p_cursor, int p_index) const;                        // add the model samples of a segment
	float CalculateSplineLength();                                                 // m_length from the real segment lengths
	float ReCalculateSplineLength();                                                 // m_length from the stored lengths
	float CalculateCurveLength(int p_index, float p_t, float p_t0, int p_store);  // length of a segment up to t
	float GetPointAtDistance(Vector& p_out, float p_distance, int& p_index);     // point at a distance along the spline
	void MakeInitialVertices(int* p_cursor);                                     // the start cap of the model
	void AddVerticesForCrossSection(int& p_cursor, const Vector& p_pos, const Vector& p_tangent, const Vector& p_up) const; // 8 model vertices
	void MakeModel(cModel* p_model); // PS2 name: build the model of the path

	sSplinePoint* m_pPoints; // 0x58
	int m_Closed;           // 0x5c
	int m_Count;            // 0x60
	float m_Tension;        // 0x64
	float m_Length;         // 0x68
	int m_CacheSegment;     // 0x6c segment of the cached samples, -1 = none. UNSURE-NAME
	int m_CacheLast;        // 0x70 index of the last valid cached sample, -1 = none. UNSURE-NAME
	Vector m_Cache[16];      // 0x74 points sampled along m_cacheSegment in steps of 1/16
	float m_CacheLen[16];   // 0x134 distance from the previous sample
	cCubicSpline* m_pBasis;  // 0x174
	cModel* m_pModel;        // 0x178 model drawn in the editor
	// The point after p_index: wraps on a closed spline, else stays on the last point.
	int GetNextIndex(int p_index) const
	{
		int next = p_index + 1;
		if (next >= m_Count) {
			if (m_Closed != 0) {
				return 0;
			}
			return m_Count - 1;
		}
		return next;
	}
	void GetDirection(Vector& p_out, sSplinePoint* p_p0, sSplinePoint* p_p1, sSplinePoint* p_p2, sSplinePoint* p_p3, float p_t) const; // PS2, unreferenced (no PC code)
	static void UpdateNormal(Vector& p_tangent, Vector* p_up); // 0x4d1800, PS2 name (dead there: inlined)
};

// VTABLE: LEGORACERS2 0x5369d8
class cRegisterSpline : public cObjectFactory {
public:
	cRegisterSpline(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4d0b90
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sInitSpline*) p_desc)->State.SetUpdateSleep(1);

		return new cSpline((sInitSpline*) p_desc);
	}
};

void LoadSplineMaterial(short* p_material, short* p_texture); // PS2 LoadSplineMaterial(short&,short&)

extern Quaternion DefaultOrientation;

extern cObjectFactory* pRegisterSpline;

#endif // SPLINE_H
