#ifndef WATERSHEET_H
#define WATERSHEET_H

#include "Engine/Render/Material Desc.h" // PORT
#include "Engine/Render/Models.h"
#include "Engine/Core/Misc.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x4f6f50 - 0x4f8450. A grid of water drawn as one mesh; the heights are simulated on the
// CPU (StepCell is the wave equation step). Member names marked UNSURE-NAME are from behaviour.

// Description of a water sheet; the object keeps its own copy (m_desc).
// SIZE 0x1d4
struct sInitWaterSheet : public sInitCObject {
	sInitWaterSheet()
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""))
	{
	}

	sFileName m_TextureName;       // 0x34 first texture layer. UNSURE-NAME
	sFileName m_SecondTextureName; // 0xb4 second layer, empty = none. UNSURE-NAME
	Vector m_Pos;      // 0x134
	Quaternion m_Rot;      // 0x140
	int m_GridW;   // 0x150 loaded as log2(width) - 3; the constructor turns it into the width
	int m_GridH;   // 0x154 likewise; the constructor stores height + 1
	float m_SizeX; // 0x158
	float m_SizeZ; // 0x15c
	float m_UScale; // 0x160. UNSURE-NAME
	float m_vScale; // 0x164
	float m_DropStrength; // 0x168 strength of a drop
	int m_DropInterval;   // 0x16c interval of the drops, 0 = none
	float m_Damping; // 0x170 damping
	cMaterialProps m_Material; // 0x174 (ambient 0x184 - 0x18c, opacity 0x1b8, blend flag 0x1bc)
	float m_ReflectStrength; // 0x1cc
	float m_WaveSpeed; // 0x1d0
};

// Plain 0x194-byte block, the size of the editor record.
// SIZE 0x194
struct sWaterSheetFileRec {
	int m_W[0x65];
};

// Height and velocity of one grid point.
struct sWaterSheetSample {
	float m_Height;   // 0x00 UNSURE-NAME
	float m_Velocity; // 0x04 UNSURE-NAME
};

// SIZE 0x3a8
// VTABLE: LEGORACERS2 0x5370f4
class cWaterSheet : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWaterSheet(sInitWaterSheet* p_desc); // 0x4f6f70, out of line (PS2 cWaterSheet(sInitWaterSheet*), HIGH)
	~cWaterSheet();                   // 0x4f71e0 (0x4f71c0 is the scalar deleting destructor)

	virtual void InitialiseObject();                  // 0x4f71f0 
	virtual int UpdateObject(float p_time);         // VTable0x18: 0x4f78b0 
	virtual void ShutDownObject();                  // 0x4f75c0
	virtual void Render();                 // 0x4f8050
	virtual void RenderDirectly(void* p_a);             // VTable0x34: 0x4f81d0

	void Drop(); // pushes a 3x3 patch near one edge down
	// One wave step of cell (column, row) with its four neighbour columns / rows. UpdateObject
	// expands it at the first five sites and calls the out-of-line copy at the rest. UNSURE-NAME
	// FUNCTION: LEGORACERS2 0x4f7c90
	// PORT: p_sideFirst adds the height of p_c before p_f, as the original groups the sum at two of the inlined sites.
	void StepCell(int p_a, int p_b, int p_c, int p_d, int p_e, int p_f, bool p_sideFirst = false)
	{
		int row = p_b << m_RowShift;
		float t = m_pSamples[(p_e << m_RowShift) + p_a].m_Height + m_pSamples[(p_f << m_RowShift) + p_a].m_Height +
				  m_pSamples[row + p_c].m_Height + m_pSamples[row + p_d].m_Height;
		if (p_sideFirst) {
			t = ((m_pSamples[(p_e << m_RowShift) + p_a].m_Height + m_pSamples[row + p_c].m_Height) +
				 m_pSamples[(p_f << m_RowShift) + p_a].m_Height) + m_pSamples[row + p_d].m_Height;
		}
		sWaterSheetSample* cell = &m_pSamples[row + p_a];
		t = (t * 0.25f - cell->m_Height) * m_Desc.m_WaveSpeed + cell->m_Velocity;
		cell->m_Velocity = t;
		t *= m_Desc.m_Damping;
		cell->m_Velocity = t;
		t += cell->m_Height;
		m_AverageHeight += t;
	}
	// The same step for an interior cell, through a pointer (neighbours one row up / down).
	// UNSURE-NAME: invented helper name.
	void StepInteriorCell(sWaterSheetSample*& p_cell)
	{
		float t = p_cell[m_Desc.m_GridW].m_Height + p_cell[-m_Desc.m_GridW].m_Height + p_cell[-1].m_Height +
				  p_cell[1].m_Height;
		t = (t * 0.25f - p_cell->m_Height) * m_Desc.m_WaveSpeed + p_cell->m_Velocity;
		p_cell->m_Velocity = t;
		t *= m_Desc.m_Damping;
		p_cell->m_Velocity = t;
		t += p_cell->m_Height;
		m_AverageHeight += t;
		p_cell++;
	}
	void UpdateVertexBuffer(); // rebuilds positions, normals, alpha and UVs for m_lod
	int GetZOrder();

	float m_SheetSizeX;                // 0x58 UNSURE-NAME
	float m_SheetSizeZ;                // 0x5c UNSURE-NAME
	float m_UScale;                   // 0x60 U scale over X size, never read. UNSURE-NAME
	float m_VScale;                   // 0x64 V scale over Z size, never read. UNSURE-NAME
	float m_Radius;                    // 0x68 bounding sphere. UNSURE-NAME
	float m_GridAspect;                // 0x6c width / height, picks the edge for drops. UNSURE-NAME
	float m_AverageHeight;             // 0x70 subtracted from every sample after a step. UNSURE-NAME
	int m_numSamples;                  // 0x74 UNSURE-NAME
	int m_ColumnMask;                  // 0x78 width - 1, wraps the column index. UNSURE-NAME
	int m_RowShift;                    // 0x7c log2 of the width. UNSURE-NAME
	int m_DropCounter;                 // 0x80 steps since the last drop. UNSURE-NAME
	int m_numIndices[4];               // 0x84 per level of detail. UNSURE-NAME
	int m_numVertices[4];              // 0x94 per level of detail. UNSURE-NAME
	int m_Lod;                         // 0xa4 level the vertices are built for, -1 = rebuild. UNSURE-NAME
	int m_MaterialId;                  // 0xa8 UNSURE-NAME
	int m_TextureId;                   // 0xac UNSURE-NAME
	int m_SecondTextureId;             // 0xb0 UNSURE-NAME
	int m_NeedsUpdate;                 // 0xb4 set when drawn; only then is the next step run. UNSURE-NAME
	sWaterSheetSample* m_pSamples;      // 0xb8 UNSURE-NAME
	cPrimitiveBuffer* m_IndexBuffers[4]; // 0xbc one per level of detail. UNSURE-NAME
	cVertexBuffer* m_pVertexBuffer;     // 0xcc UNSURE-NAME
	cRenderGroup* m_pRenderGroup;       // 0xd0 UNSURE-NAME
	sInitWaterSheet m_Desc;            // 0xd4
	unsigned char m_AlphaTable[0x100]; // 0x2a8 vertex alpha, indexed by the normal's Y * 255. UNSURE-NAME
	int GetObjectSize(); // PS2, dead-stripped; STAND-IN body
};

// The description as the editor stores it: the same head and texture names, the other fields in
// another order, the material as its parameter block. Field names follow the fields they convert to
// (UNSURE-NAME).
// SIZE 0x194
struct sWaterSheetFile {
	char m_Head[0x34];        // 0x00
	sFileName m_TextureName;      // 0x34
	sFileName m_SecondTextureName;      // 0xb4
	Vector m_Pos;              // 0x134
	int m_GridW;           // 0x140
	float m_SizeX;         // 0x144
	float m_DropStrength;         // 0x148
	int m_DropInterval;           // 0x14c
	float m_Damping;         // 0x150
	cShadeProps m_Params; // 0x154
	float m_ReflectStrength;         // 0x170
	float m_WaveSpeed;         // 0x174
	Quaternion m_Rot;              // 0x178
	float m_UvScale;         // 0x188
	int m_GridH;           // 0x18c
	float m_SizeZ;         // 0x190
};

// VTABLE: LEGORACERS2 0x537148
class cRegisterWaterSheet : public cObjectFactory {
public:
	cRegisterWaterSheet(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4f8290
#if __SIZEOF_POINTER__ == 8 // PORT: Material Desc.h
	virtual cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		union { double m_Align; char m_Bytes[sizeof(sInitWaterSheet)]; } native;
		WidenMaterialDesc(native.m_Bytes, (const char*) p_desc, 0x174, offsetof(sInitWaterSheet, m_Material),
			offsetof(sInitWaterSheet, m_ReflectStrength), 0x1d4);
		return new cWaterSheet((sInitWaterSheet*) native.m_Bytes);
	}
#else
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWaterSheet((sInitWaterSheet*) p_desc); }
#endif
	// FUNCTION: LEGORACERS2 0x49a730 FOLDED
	virtual int GetVersionNum() { return 2; }                            // 0x49a730
	// FUNCTION: LEGORACERS2 0x4f82c0
	virtual int ConvertInitDataToNewFormat(void* p_descV, unsigned int& p_size, int p_mode, unsigned int p_avail) // slot 3: convert an editor record
	{
		sInitWaterSheet* p_desc = (sInitWaterSheet*) p_descV;
		if (p_mode != 1 || p_avail < 0x1d4) {
			return 0;
		}

		p_size = 0x1d4;
		sWaterSheetFile rec = *(sWaterSheetFile*) p_desc;
#if __SIZEOF_POINTER__ == 8 // PORT: convert in the native layout, then put the file layout back
		union { double m_Align; char m_Bytes[sizeof(sInitWaterSheet)]; } native;
		WidenMaterialDesc(native.m_Bytes, (const char*) p_descV, 0x174, offsetof(sInitWaterSheet, m_Material),
			offsetof(sInitWaterSheet, m_ReflectStrength), 0x1d4);
		p_desc = (sInitWaterSheet*) native.m_Bytes;
#endif
		p_desc->m_DropInterval = rec.m_DropInterval;
		p_desc->m_TextureName = rec.m_TextureName;
		p_desc->m_UScale = rec.m_UvScale;
		p_desc->m_vScale = rec.m_UvScale;
		p_desc->m_GridW = rec.m_GridW;
		p_desc->m_GridH = rec.m_GridH;
		p_desc->m_Material.Convert(rec.m_Params);
		p_desc->m_Rot = rec.m_Rot;
		p_desc->m_Pos = rec.m_Pos;
		p_desc->m_WaveSpeed = rec.m_WaveSpeed;
		p_desc->m_ReflectStrength = rec.m_ReflectStrength;
		p_desc->m_SecondTextureName = rec.m_SecondTextureName;
		p_desc->m_Damping = rec.m_Damping;
		p_desc->m_DropStrength = rec.m_DropStrength;
		p_desc->m_SizeX = rec.m_SizeX;
		p_desc->m_SizeZ = rec.m_SizeZ;
#if __SIZEOF_POINTER__ == 8
		NarrowMaterialDesc((char*) p_descV, native.m_Bytes, 0x174, offsetof(sInitWaterSheet, m_Material),
			offsetof(sInitWaterSheet, m_ReflectStrength), 0x1d4);
#endif
		return 1;
	}
};

extern cObjectFactory* pRegisterWaterSheet;

#endif // WATERSHEET_H
