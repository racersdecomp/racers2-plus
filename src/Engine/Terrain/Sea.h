#ifndef SEA_H
#define SEA_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Core/Vec2.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Render/Texture UV.h"

struct cRenderGroup;

class cTerrain2;
class cVertexBuffer;
class cPrimitiveBuffer;

// Unit 0x4fdd20 - 0x4ff8f0; 0x4ff8e0 / 0x4ff8f0 belong to the next (sound) unit.
// cSea is a flat water surface drawn as a batch of cells that follow the terrain's tiles. The class name
// is the factory string "cSea".

// Object description, 0x15c bytes. The default constructor builds a blank one ("NoName", no parent)
// before the real description is copied over it.
// SIZE 0x15c
// PS2 name (cSea::cSea(sInitSea*)).
struct sInitSea : public sInitCObject {
	sInitSea()
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""))
	{
	}

	String24 m_TerrainName;  // 0x34 the terrain object whose tiles the sea follows
	sFileName m_Texture;    // 0x4c
	sFileName m_Texture2;   // 0xcc optional second texture
	float m_Level;          // 0x14c height of the water
	float m_Depth;          // 0x150 amplitude of the waves, also the depth below the level
	float m_Border;         // 0x154 size of the skirt around the terrain
	cRGBA m_Colour;          // 0x158 water colour
};

// A point or a size in the xz plane, 8 bytes; cells are assigned it whole.
struct sSeaVec2 {
	sSeaVec2() {}
	sSeaVec2(float p_x, float p_z) : m_X(p_x), m_Z(p_z) {}

	sSeaVec2& operator*=(float p_scale)
	{
		m_X *= p_scale;
		m_Z *= p_scale;
		return *this;
	}

	sSeaVec2& operator-=(const sSeaVec2& p_other)
	{
		m_X -= p_other.m_X;
		m_Z -= p_other.m_Z;
		return *this;
	}

	float m_X; // 0x00
	float m_Z; // 0x04
};

// One cell of the sea, 0x20 bytes: a rectangle in the xz plane drawn as a small grid. The empty
// constructor is required: new cSeaGrid[n] keeps the dead count of the constructor loop.
// SIZE 0x20
struct cSeaGrid {
	cSeaGrid() {}

	sSeaVec2 m_pos;             // 0x00 x, z
	sSeaVec2 m_size;            // 0x08 width, depth
	cTextureUV m_uv;            // 0x10 texture coordinates
	signed char m_tileX;        // 0x18
	signed char m_tileY;        // 0x19
	signed char m_type;         // 0x1a 0 = inner, 1 = edge, 2 = skirt
	unsigned char m_flags;      // 0x1b bit 4 = blend with the terrain height, bit 5 = may be hidden by the terrain
	unsigned char m_colour[4];  // 0x1c vertex alpha at the corners (skirt cells)
};

// How finely a cell is subdivided. 0x18 bytes.
// SIZE 0x18
struct sSeaGrid {
	int m_Columns;      // 0x00
	int m_Rows;         // 0x04
	int m_Vertices;     // 0x08
	int m_Indices;      // 0x0c
	sPoint m_Step;       // 0x10 x, y step in the cell (InitialiseObject assigns it whole)
};

// SIZE 0x260
// VTABLE: LEGORACERS2 0x5372b0
class cSea : public cObject {
public:
	cSea(sInitSea* p_desc); // 0x4fdd30, out of line

	virtual void InitialiseObject();           // 0x4fde10 initialise
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int ReInitialisable() { return 0; } // VTable0x14: 0x403910 (cObject returns 1)
	virtual int UpdateObject(float p_time);  // VTable0x18: 0x4fe3b0 update the waves
	virtual void ShutDownObject();           // 0x4fe320 shut down
	virtual void Render();           // 0x4fe440 queue for drawing
	virtual void RenderDirectly(void* p_a);      // VTable0x34: 0x4fe480 draw

	void FlushVertexBatch();                   // flush the batch
	void RenderGrid(cSeaGrid* p_cell);   // add a cell to the batch (PS2 cSeaGrid; our former sSeaCell, same record UNSURE-NAME)
	void CreateRequiredGrids();                   // find the cells

	sInitSea m_Desc;                       // 0x58
	cSeaGrid* m_pCells;                     // 0x1b4 inner cells, then edge, then skirt (UNSURE-NAME)
	int m_CellCount;                        // 0x1b8 only zeroed by the constructor UNSURE-NAME
	cRenderGroup* m_pRenderGroup;           // 0x1bc draws each batch (UNSURE-NAME)
	cVertexBuffer* m_pVertexBuffer;         // 0x1c0 batch vertices (UNSURE-NAME)
	cPrimitiveBuffer* m_pIndexBuffer;       // 0x1c4 batch strip indices (UNSURE-NAME)
	int m_numCells;                        // 0x1c8 (UNSURE-NAME)
	int m_numInnerCells;                   // 0x1cc cells over the terrain (type 0) (UNSURE-NAME)
	int m_numEdgeCells;                    // 0x1d0 cells around the terrain's rim (type 1) (UNSURE-NAME)
	int m_numSkirtCells;                   // 0x1d4 fading border cells (type 2) (UNSURE-NAME)
	int m_MaterialIndex;                   // 0x1d8 (UNSURE-NAME)
	int m_TextureIndex;                    // 0x1dc (UNSURE-NAME)
	int m_Texture2Index;                   // 0x1e0 -1 if there is no second texture (UNSURE-NAME)
	// Two members, not an array: an array adds a construct loop the original does not have.
	sSeaGrid m_OuterGrid;                  // 0x1e4 subdivision of edge and skirt cells (UNSURE-NAME)
	sSeaGrid m_InnerGrid;                  // 0x1fc subdivision of inner cells (UNSURE-NAME)
	int m_numBatchVertices;                // 0x214 (UNSURE-NAME)
	int m_maxBatchVertices;                // 0x218 (UNSURE-NAME)
	int m_numBatchIndices;                 // 0x21c (UNSURE-NAME)
	int m_maxBatchIndices;                 // 0x220 (UNSURE-NAME)
	float m_TextureScale;                  // 0x224 texture coordinates per world unit (UNSURE-NAME)
	float m_TerrainHeightScale;            // 0x228 scales the terrain's point heights (UNSURE-NAME)
	float m_WavePhase;                     // 0x22c radians (UNSURE-NAME)
	float m_WaveHeight;                    // 0x230 current height offset from the level (UNSURE-NAME)
	float m_FadeDepth;                     // 0x234 water deeper than this is opaque (UNSURE-NAME)
	sPoint m_TextureScroll;                 // 0x238 added to each cell's texture coordinates (UNSURE-NAME)
	cBGRA m_VertexColour;                  // 0x240 (UNSURE-NAME)
	unsigned short* m_pIndexCursor;         // 0x244 index write pointer (UNSURE-NAME)
	cTerrain2* m_pTerrain;                  // 0x248 (UNSURE-NAME)
	int m_DepthFadeEnabled;                // 0x24c 0 at low detail; else shallow cells fade by depth (UNSURE-NAME)
	int m_ColourOffset;                    // 0x250 of the colour within a vertex (UNSURE-NAME)
	int m_UvOffset;                        // 0x254 of the texture coordinates within a vertex (UNSURE-NAME)
	int m_VertexSize;                      // 0x258 (UNSURE-NAME)
	char* m_pVertexCursor;                  // 0x25c vertex write pointer (UNSURE-NAME)
};

// VTABLE: LEGORACERS2 0x537304
class cRegisterSea : public cObjectFactory {
public:
	cRegisterSea(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4ff880
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSea((sInitSea*) p_desc); }
	// FUNCTION: LEGORACERS2 0x49a730 FOLDED
	virtual int GetVersionNum() { return 2; }                                                              // 0x49a730
	// FUNCTION: LEGORACERS2 0x4ff8b0
	virtual int ConvertInitDataToNewFormat(void* p_buffer, unsigned int& p_size, int p_c, unsigned int p_bufferSize)
	{
		if (p_c < 2) {
			sInitSea* desc = (sInitSea*) p_buffer;
			desc->ParentName = desc->m_TerrainName;
			return 1;
		}

		return 0;
	}
};

extern cObjectFactory* pRegisterSea;

#endif // SEA_H
