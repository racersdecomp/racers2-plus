#ifndef WATERCOURSE_H
#define WATERCOURSE_H

#include "Engine/Render/Material Desc.h" // PORT
#include "Engine/Render/Models.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Core/Vec2.h" // the segment set-up accessors

// Unit 0x500280 - 0x501b20: cWaterCourse, a ribbon of water that follows a Bezier curve. The
// curve's control points are in the description; the ribbon is built as one grid per curve
// segment, scrolled and rippled every frame. All names other than "cWaterCourse" (string at
// 0x54ba7c) are guesses from the behaviour.

// One point of the curve, 0x14 bytes.
// SIZE 0x14
struct sWaterPoint {
	Vector m_Pos;   // 0x00
	float m_Length; // 0x0c extent of the segment that starts here (texture v)
	float m_Width;  // 0x10 width of the ribbon here
};

// Description of a water course, 0x438 bytes; the object keeps a copy at +0x58. Starts with the
// common sInitCObject head (flags 0, "NoName", no parent by default) but has two file names where sObjectDesc has its
// placement.
// SIZE 0x438
struct sInitWaterCourse : public sInitCObject {
	sInitWaterCourse(); // 0x500290

	sFileName m_Texture0;      // 0x034 texture of layer 0 (empty = none)
	sFileName m_Texture1;      // 0x0b4 texture of layer 4 (empty = none)
	Vector m_Origin;           // 0x134 position of the course
	cMaterialProps m_Material;  // 0x140 handed to the renderer to make the material; its blend
	                           //       flag (0x188) nonzero = draw through the renderer's queue
	float m_ScrollSpeed0;      // 0x198 texture scroll speed, layer 0 (x 0.001 per frame)
	float m_ScrollSpeed1;      // 0x19c texture scroll speed, layer 1
	float m_RippleScale;       // 0x1a0 ripple amplitude of the drawn grid (x 0.1)
	float m_RippleBuild;       // 0x1a4 ripple amplitude when the segment is built (x 0.05)
	int m_RippleType;            // 0x1a8 UNSURE-NAME
	int m_Detail;              // 0x1ac grid detail: the grid is (1 << (detail + 2)) + 1 vertices wide
	int m_Reverse;             // 0x1b0 nonzero = textures scroll the other way
	int m_numPoints;           // 0x1b4
	sWaterPoint m_Points[32];  // 0x1b8
};

// One grid of the ribbon, 0x3c bytes (the object allocates one per curve segment).
// SIZE 0x3c
struct cWaterCourseGrid {
	// FUNCTION: LEGORACERS2 0x500d20
	cWaterCourseGrid() : m_pVertices(0), m_pHeights(0)
	{
		m_Radius = 0.0f;
		m_Built = 0;
	}
	void UpdateUVCoords(int p_mode, int p_index, int p_frame, float p_amplitude); // mode 1: texture coordinates, else heights and scroll
	void CentreGeometry(Vector& p_offset);                         // centre the grid on its bounds
	// Set-up accessors (were file-local in Water Courses.cpp; no PS2 symbols, inlined everywhere). UNSURE-NAME
	void SetHeights(float* p_heights) { m_pHeights = p_heights; }
	void SetVertices(cVertexBuffer* p_vertices) { m_pVertices = p_vertices; }
	void SetOrigin(const cTextureUV& p_uv)
	{
		m_Uv1 = p_uv;
		m_Uv0 = p_uv;
	}
	void SetExtent(const sPoint& p_extent) { m_Extent = p_extent; }
	const sPoint& GetExtent() const { return m_Extent; }
	void SetGrid(int p_grid)
	{
		m_Grid = p_grid;
		m_Built = 0;
	}

	cVertexBuffer* m_pVertices; // 0x00
	float* m_pHeights;               // 0x04 one per row ("Water course grid heights")
	cOcclusionLink m_Link;          // 0x08 visibility map cell, layer -1 = not looked up yet (UNSURE-NAME)
	cTextureUV m_Uv0;               // 0x0c texture coordinates, layer 0 (v scrolls)
	cTextureUV m_Uv1;               // 0x14 texture coordinates, layer 1 (v scrolls)
	sPoint m_Extent;                 // 0x1c
	int m_Grid;                     // 0x24 vertices per side
	Vector m_Centre;                 // 0x28 bounding sphere
	float m_Radius;                 // 0x34
	int m_Built;                    // 0x38 heights written since the last scroll
};

// SIZE 0x4b0
// VTABLE: LEGORACERS2 0x537438
class cWaterCourse : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWaterCourse(sInitWaterCourse* p_desc); // 0x5004e0, out of line

	virtual void InitialiseObject();           // 0x500580: build the meshes
	virtual int UpdateObject(float p_time);  // VTable0x18: 0x500e60: scroll the textures
	virtual void ShutDownObject();           // 0x500d40: release everything
	virtual void Render();           // 0x501230: draw (slot 0x30)
	virtual void RenderDirectly(void* p_unused); // VTable0x34: 0x501270: draw the segments

	void GetBezierPoint(sInitWaterCourse& p_desc, Vector& p_pos, float& p_width, float p_t); // point on the curve
	void GetCurveNormal(float p_t, Vector* p_edges);                                         // left and right edge

	sInitWaterCourse m_Desc;    // 0x058
	cRenderGroup* m_pPathMesh;     // 0x490 the curve itself, drawn in the development build
	cRenderGroup* m_pGridMesh;     // 0x494 mesh the segments are drawn through (its vertex buffer is swapped per segment)
	cWaterCourseGrid* m_pSegments;  // 0x498
	int m_Grid;                 // 0x49c vertices per side of a segment's grid
	int m_Frame;                // 0x4a0
	int m_Material;             // 0x4a4
	int m_Texture0;             // 0x4a8
	int m_Texture1;             // 0x4ac
	int GetObjectSize(); // PS2, dead-stripped; STAND-IN body
};

// VTABLE: LEGORACERS2 0x53748c
class cRegisterWaterCourse : public cObjectFactory {
public:
	cRegisterWaterCourse(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x501af0
#if __SIZEOF_POINTER__ == 8 // PORT: Material Desc.h
	virtual cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		union { double m_Align; char m_Bytes[sizeof(sInitWaterCourse)]; } native;
		WidenMaterialDesc(native.m_Bytes, (const char*) p_desc, 0x140, offsetof(sInitWaterCourse, m_Material),
			offsetof(sInitWaterCourse, m_ScrollSpeed0), 0x438);
		return new cWaterCourse((sInitWaterCourse*) native.m_Bytes);
	}
#else
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWaterCourse((sInitWaterCourse*) p_desc); }
#endif
};

extern cObjectFactory* pRegisterWaterCourse;

#endif // WATERCOURSE_H
