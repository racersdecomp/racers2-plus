#ifndef TERRAIN2_H
#define TERRAIN2_H

#include "Engine/Render/Renderer.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Core/Vec3.h"

// cTGABitmap (the .tga loader, unit 0x4f5480 - 0x4f5d40): TGA Reader.h.

struct cTGABitmap;
struct sPhysicalSurfaceProps;
class cCollisionShell;
class cOcclusionDeterminer;
class cSourceVertexBuffer;
struct scTerrain;

// The type of cTerrain2::m_occlusion (Terrain Oclusion.h), destroyed with delete.
typedef cOcclusionDeterminer sTerrainFreed;

// One cell of the height map, 8 bytes.
struct sHMapPoint {
	unsigned short m_Height;  // 0x00
	char m_NormalX;           // 0x02 surface normal scaled by 127. UNSURE-NAME
	char m_NormalY;           // 0x03 UNSURE-NAME
	char m_NormalZ;           // 0x04 UNSURE-NAME
	unsigned char m_Flags;    // 0x05
	union {
		unsigned short m_Nibbles; // 0x06 four 4-bit values
		struct {
			unsigned short m_N0 : 4;
			unsigned short m_N1 : 4;
			unsigned short m_N2 : 4;
			unsigned short m_N3 : 4;
		} m_bits;
	};
};

// Which sides of a mip level are stitched to a coarser neighbour (compared and stored as one int).
struct sTerrainEdgeFlags {
	union {
		int m_All;               // the four flags as one word
		struct {
			char m_minX; // -x side. UNSURE-NAME
			char m_minZ; // -z side. UNSURE-NAME
			char m_maxX; // +x side. UNSURE-NAME
			char m_maxZ; // +z side. UNSURE-NAME
		};
	};
};

// One mip level of one terrain tile, 0x20 bytes (tile + 0x90 + 0x20 * level).
struct sMapGrid {
	// UNSURE-NAME
	sHMapPoint* GetPoint(int p_x, int p_z) { return &m_pData[p_z * m_Width + p_x]; }
	int GetNumPoints() { return m_Height * m_Width; }
	void CreateMipEdgeData(sMapGrid* p_next);               // 0x4cb100
	void SetMipEdges(signed char* p_flags); // 0x4cb340

	sHMapPoint* m_pData;    // 0x00
	short m_Width;            // 0x04
	short m_Height;           // 0x06
	unsigned short* m_pEdges;  // 0x08
	short m_minXEdge;        // 0x0c the -x neighbour's max-x edge. UNSURE-NAME
	short m_minZEdge;        // 0x0e the -z neighbour's max-z edge. UNSURE-NAME
	short m_maxXEdge;        // 0x10 own max-x column. UNSURE-NAME
	short m_maxZEdge;        // 0x12 own max-z row. UNSURE-NAME
	short m_minXCoarseEdge;  // 0x14 the -x neighbour's coarse max-x edge. UNSURE-NAME
	short m_minZCoarseEdge;  // 0x16 the -z neighbour's coarse max-z edge. UNSURE-NAME
	short m_maxXCoarseEdge;  // 0x18 own max-x column, next mip. UNSURE-NAME
	short m_maxZCoarseEdge;  // 0x1a own max-z row, next mip. UNSURE-NAME
	sTerrainEdgeFlags m_Flags; // 0x1c
};

void CreateMipVertex(sMapGrid* p_dst, sMapGrid* p_src, int p_x, int p_y);
void InterpolateHMapPoints(sHMapPoint* p_out, sHMapPoint** p_points, int* p_weights, int p_count, int p_centre);
// Weighted average of p_count edge heights; p_centre is passed but never read. PS2 name
void InterpolateHMapHeights(unsigned short* p_out, const unsigned short* p_in, const int* p_weights, int p_count, int p_centre);

// A tile of the terrain, 0x120 bytes.
// A corner position has no constructor (new sTerrainTile[n] must not construct the corners), so it is the plain
// sVec3 (Vec3.h) and code that needs a Vector casts it. UNSURE-NAME UNSURE-TYPE
struct sTerrainCorner {
	sVec3 m_Pos;      // 0x00 (UNSURE-TYPE)
	float m_Padding; // UNSURE-NAME
};

struct sTerrainTile {
	Vector m_Centre;       // 0x00
	short m_OriginX;      // 0x0c
	short m_OriginY;      // 0x0e
	sTerrainCorner m_Corner[8]; // 0x10 the eight corners (low and high of the four cell corners); [0] = min, [7] = max
	sMapGrid m_Mip[4]; // 0x90
	char m_MipPadding[8]; // UNSURE-NAME
	union {
		int m_LayerWord;          // 0x118 the four layer ids as one word (-1 = empty)
		signed char m_Layers[4];   // 0x118 texture layer ids, -1 ends the list
	};
	signed char m_Lod;    // 0x11c mip level picked by the last RenderTerrain, -1 = not drawn. UNSURE-NAME
	char m_LodPadding; // UNSURE-NAME
	union {
		unsigned char m_Flags; // 0x11e
		struct {
			signed char m_Same : 1;  // bit 0: same layers as the previous tile in the order
			signed char m_Level : 7; // bits 1-7
		};
	};
	unsigned char m_LayerCount; // 0x11f
};

// A cell rectangle, a model mesh and 4 more bytes, 0x48.
struct sTerrainMeshSlot {
	short m_Rect[4];  // 0x00 the cells of the terrain this mesh covers: x0, z0, x1, z1
	cRenderGroup m_Mesh; // 0x08
	int m_Visible;     // 0x44 UNSURE-NAME
};

// The render object the terrain draws with: Render() draws its terrain under a profiler bar named after it.
// VTABLE: LEGORACERS2 0x5367f0
class cRenderTerrain : public cRenderObject {
public:
	// FUNCTION: LEGORACERS2 0x4c8f90
	virtual void Render()
	{
		String24 name(m_pTerrain->Name.Name);
		sTimeBarHandle* handle = TimeBar_Start(name);
		gpRenderer->RenderTerrain((cTerrain2*) m_pTerrain);
		TimeBar_Stop(handle);
	}

	// Defined in Terrain Generic.cpp. The identity position / rotation temporaries must be built in the base initialiser,
	// not at the `new` site.
	cRenderTerrain(cObject* p_owner, const char* p_name);

	cObject* m_pTerrain; // 0xe4 the cTerrain2 that owns this. UNSURE-NAME
};

// The terrain's description (PS2 sInitTerrain2): the sInitCObject head, the placement, then the terrain's own fields.
// m_dir overlaps the last 4 bytes of sObjectDesc, so the struct cannot derive from it.
struct sInitTerrain2 : public sInitCObject {
	sInitTerrain2(); // PS2 (Terrain Generic.cpp, dropped inline copy), unreferenced (no PC code); no PC site constructs it by default
	sPlacementDesc m_Placement;   // 0x34
	sDirectoryName m_Dir;         // 0x5c
	char m_DirPadding[4];            // 0xdc UNSURE-NAME
	Vector m_Scale;               // 0xe0
	int m_TilesX;                 // 0xec
	int m_TilesY;                 // 0xf0
	float m_TextureRect[4];           // 0xf4. UNSURE-NAME
	cShadeProps m_Material;   // 0x104
	unsigned int m_Flags;         // 0x120
	int m_SurfacePropsCoverage[16];           // 0x124. UNSURE-NAME
};

// The terrain object: a height map cut into tiles with mip levels; cObject plus cAtomPhysics at +0x58.
// VTABLE: LEGORACERS2 0x536734
class cRegisterTerrain2 : public cObjectFactory {
public:
	cRegisterTerrain2(const char* p_name) : cObjectFactory(p_name) {}

	cObject* MakeGameObj(int p_unused, void* p_desc);
};

// VTABLE: LEGORACERS2 0x536794 cObject
// VTABLE: LEGORACERS2 0x536744 cAtomPhysics
class cTerrain2 : public cObject, public cAtomPhysics {
public:
	cTerrain2(sInitTerrain2* p_desc);                          // 0x4c81e0
	virtual ~cTerrain2();                                      // 0x4c9210 (body)
	virtual void InitialiseObject();                               // 0x4c84c0
	virtual void ShutDownObject();                               // 0x4c8fe0
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetObjectSize() { return 0; }
	virtual int ReInitialisable() { return 1; } // PS2 overrides it here with cObject's own answer; slot 5: 0x403920

	int GetCornerPoints(int p_x, int p_z, Vector* p_out);             // the four corners of a cell
	Vector GetPmin() const;            // 0x4c4140 bounds minimum (Terrain Collision.cpp)
	Vector GetPmax() const;            // 0x4c41a0 bounds maximum
	int GetSupportPoint(const Vector& p_pos, Vector& p_a, Vector& p_b); // 0x4c4200 the terrain surface under a point
	void BuildCollisionTerrain(scTerrain& p_hull, const Vector& p_centre, float p_radius);  // 0x4c4cb0
	int RayOccluded(const Vector& p_a, const Vector& p_end, float& p_t, Vector& p_out1, Vector& p_out2); // 0x4d6160 (Terrain Oclusion.cpp)
	int BuildCollisionVertices(scTerrain& p_hull, int p_x0, int p_z0, int p_x1, int p_z1, float p_minY);
	void BuildCollisionTriangles(scTerrain& p_hull, int p_nx, int p_nz, float p_unused);
	void BuildCollisionMesh(scTerrain& p_hull, int p_x0, int p_z0, int p_x1, int p_z1, float p_minY);
	int GetTerrainCoverage(const Vector& p_pos, float p_radius, int& p_xMin, int& p_zMin, int& p_xMax, int& p_zMax);
	void CalcSurfaceNormal(Vector& p_out, int p_x, int p_y);   // normal at a cell
	void CreateLayerAlphaTempInf(unsigned char** p_out);                      // 0x4c9370
	void GetVertexPos(int p_x, int p_y, unsigned short p_h, Vector& p_out);
	void CreateMipLevels();
	sTerrainTile* GetGridInfo(int p_x, int p_y);
	void CreateMipEdges();
	void SetupMipDists();
	void SetupDynamicMipDists();
	sHMapPoint* GetHeightmapPoint(int p_x, int p_y) const;
	sTerrainTile* GetHeightMapGrid(int p_x, int p_y) const;
	void GetSurfacePropsCoverage(int p_xMin, int p_zMin, int p_xMax, int p_zMax, sPhysicalSurfaceProps& p_out);
	void GetSurfaceProps(cTGABitmap* p_image, int p_index, int p_value);
	void ApplyOffsetHeights();
	void GetTerrainHoles();
	void ReadTerrainData();
	void CreateGridInfo(unsigned char** p_levels);
	void CreateMip4Accels(class cFile* p_file);
	void GetGridVertices(cSourceVertexBuffer* p_out, int p_level, int p_x, int p_y, int& p_width, int& p_height); // grid vertices of a tile
	virtual void GetSurfacePropsAtPos(sPhysicalSurfaceProps& p_out, const Vector& p_pos, float p_radius); // 0x4cb6d0: the surface under a sphere (cAtomPhysics slot 3)
	void WriteTerrainData();
	void eWriteDataToDisk(int p_a);
	void eInitEditorData();
	int DataFileExists();

	sDirectoryName m_Dir;             // 0xb4
	int m_numTexLayers;               // 0x134 number of texture layers (name from the "NumTexLayers < 1" check)
	Vector m_Scale;                   // 0x138 grid cell size (x, height unit, z)
	Vector m_invScale;                // 0x144 1 / m_scale per axis. UNSURE-NAME
	Vector m_BaseScale;               // 0x150 m_scale before the height scale. UNSURE-NAME
	int m_Width;                      // 0x15c
	int m_Height;                     // 0x160
	float m_HalfWidth;                // 0x164 half of m_width: cell index of the map centre. UNSURE-NAME
	float m_HalfHeight;               // 0x168 half of m_height. UNSURE-NAME
	int m_minHeight;                  // 0x16c lowest height sample (GetPmin). UNSURE-NAME
	int m_maxHeight;                  // 0x170 highest height sample (GetPmax). UNSURE-NAME
	int m_Rotated;                    // 0x174 the terrain is rotated in the world
	Vector m_Origin;                   // 0x178 corner of the map in the world
	Vector m_Offset;                   // 0x184 half the map size
	Matrix m_Matrix;               // 0x190 inverse rotation
	float m_invTileSizeX;             // 0x1b4 1 / tile size along x. UNSURE-NAME
	float m_invTileSizeZ;             // 0x1b8 1 / tile size along z. UNSURE-NAME
	int m_TilesX;                     // 0x1bc
	int m_TilesY;                     // 0x1c0
	int m_TileCount;                  // 0x1c4
	int m_TileW;                      // 0x1c8 cells per tile along x
	int m_TileH;                      // 0x1cc
	sTerrainTile* m_pTiles;            // 0x1d0
	int m_numLodLevels;               // 0x1d4 mip levels the renderer may pick from. UNSURE-NAME
	int m_HoleMaxLevel;               // 0x1d8 coarsest mip level of a tile with holes, -1 = no hole map. UNSURE-NAME
	float m_MipDistsSq[4];            // 0x1dc squared camera distances at which each mip level ends. UNSURE-NAME
	float m_NegTileRadius;            // 0x1ec minus half the largest tile diagonal (depth bias). UNSURE-NAME
	float m_TileDiagonal;             // 0x1f0 largest tile diagonal. UNSURE-NAME
	float m_TileFlatDiagonal;                 // 0x1f4. UNSURE-NAME
	sTerrainMeshSlot m_Meshes[0x100];     // 0x1f8
	float m_TextureRect[4];           // 0x49f8 texture u0, v0, u1, v1, from the description. UNSURE-NAME
	cRenderGroup* m_pRenderGroup;          // 0x4a08. UNSURE-NAME
	int m_MaterialId;                 // 0x4a0c renderer material of the terrain. UNSURE-NAME
	int m_MipMaterialId;              // 0x4a10 renderer material of the low-detail meshes. UNSURE-NAME
	int m_MipTextureId;                  // 0x4a14. UNSURE-NAME
	int m_LayerIds[16];               // 0x4a18 renderer handles, one per texture layer
	int m_RockTextureId;              // 0x4a58 DRILLER_ROCK.TGA, put on the rock debris model. UNSURE-NAME
	cShadeProps m_Material;      // 0x4a5c
	sHMapPoint* GetPoint(int p_x, int p_y) { return &m_pPoints[p_y * m_Width + p_x]; } // (Terrain Generic.cpp). UNSURE-NAME
	sHMapPoint* m_pPoints;          // 0x4a78
	sTerrainTile** m_ppTextureOrder;    // 0x4a7c tiles sorted by texture layers ("Texture ordering for terrain"). UNSURE-NAME
	cCollisionShell* m_pCollisionShell;   // 0x4a80 UNSURE-NAME
	sTerrainFreed* m_pOcclusion;       // 0x4a84 which tiles are hidden from where. UNSURE-NAME
	unsigned short* m_pHeightMods;              // 0x4a88 per-cell height offsets from ModData.hmd. UNSURE-NAME
	short* m_pPreOffsetHeights;        // 0x4a8c heights before m_heightMods (editor only). UNSURE-NAME
	int m_SurfacePropsCoverage[16];              // 0x4a90. UNSURE-NAME
	int m_pModDataBackup;                  // 0x4ad0 UNSURE-NAME
	int m_pHolesBackup;                  // 0x4ad4 UNSURE-NAME
	int m_WriteOnShutdown;                  // 0x4ad8. UNSURE-NAME
	int m_UseTempModData;             // 0x4adc use the temporary copy of ModData.hmd. UNSURE-NAME
	int m_UseTempHoles;               // 0x4ae0 use the temporary copy of newholes.tga. UNSURE-NAME
	void* m_pMip0Data;                 // 0x4ae4 sample block of every tile at mip 0. UNSURE-NAME

	int m_numEdgeMips;                // 0x4ae8 mip levels with edge data (CreateMipEdges). UNSURE-NAME
	int m_numMips;                    // 0x4aec mip levels (CreateMipLevels). UNSURE-NAME
	int RayOccludedWorld(const Vector& p_from, const Vector& p_to, float& p_t, Vector& p_point, Vector& p_normal); // PS2, unreferenced (no PC code)
	void eCreateOcclusion(); // PS2, dead-stripped; STAND-IN body
	void eGetClosestPoint(const Vector& p_pos, int& p_x, int& p_z); // PS2, dead-stripped; STAND-IN body
	void eGetHeight(int p_x, int p_z, unsigned short& p_height); // PS2, dead-stripped; STAND-IN body
	void eGetVertPosition(int p_x, int p_z, Vector& p_pos); // PS2, dead-stripped; STAND-IN body
	void eResetOffsetFlags(); // PS2, dead-stripped; STAND-IN body
	void eSetHeight(int p_x, int p_z, const unsigned short& p_height); // PS2, dead-stripped; STAND-IN body
	void eSetOffset(int p_x, int p_z, short p_offset); // PS2, dead-stripped; STAND-IN body
	void eSetVertPosition(int p_x, int p_z, const Vector& p_pos); // PS2, dead-stripped; STAND-IN body
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

// FUNCTION: LEGORACERS2 0x4c81b0
inline cObject* cRegisterTerrain2::MakeGameObj(int p_unused, void* p_desc)
{
	return new cTerrain2((sInitTerrain2*) p_desc);
}

#endif // TERRAIN2_H
