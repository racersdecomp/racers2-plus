#ifndef MODEL_H
#define MODEL_H

// Models (.MD2 files, magic "MDL2") and the model cache. One compilation unit, 0x4a7230 - 0x4a9840:
// Models.cpp holds the head (0x4a7230 - 0x4a8140) and the model resources from 0x4a8e70; the gap
// 0x4a8140 - 0x4a8e70 is not decompiled yet.

#include "Engine/Render/Renderer.h"
#include "Engine/Core/maths.h"

class cFile;
class cModel;
class cSkeleton;
class cCollisionShell;
class cModelJointList;

// PS2 eGeometryDetail (cDetailLevel::Type).
enum eGeometryDetail {
	tGeometryFirstLevel = 0,
	tGeometrySubdivisionDetail = 0,
	tGeometryNormalDetail = 1,
	tGeometryReducedDetail = 2,
	tGeometrySortedDetail = 3,
	tGeometryNumLevels = 4
};

// SIZE 0x14
struct sModelGroup {
	// Header inline; PS2 cDetailLevel's constructor is a multidef, so there is no single original address.
	// FUNCTION: LEGORACERS2 0x4a8ec0
	sModelGroup() : NumRenderGroups(0), pPositions(0), pRenderGroups(0) {}
	void Delete();

	eGeometryDetail Type; // 0x00 PS2 cDetailLevel::Type
	float MaxEdgeLength;        // 0x04
	int NumRenderGroups;      // 0x08
	Vector* pPositions;     // 0x0c per-mesh offsets
	cRenderGroup* pRenderGroups; // 0x10

	// PS2 cDetailLevel::GetRenderGroups().
	cRenderGroup* GetRenderGroups() { return pRenderGroups; }
};

// Bounding box: the 8 corners, their centre and radius. Name and layout: PS2 DWARF cBoundingBox.
// SIZE 0x74
struct cBoundingBox {
	cBoundingBox() : Circular(1), Radius(0) {}
	// No PS2 symbol (a one-line getter is inlined everywhere); the radius is copied box to box through the FPU.
	float GetRadius() const { return Radius; }
	int IsCircular() const { return Circular; }
	inline void SetFromBox(const Vector& p_min, const Vector& p_max, const Matrix& p_matrix, const Vector& p_translation); // UNSURE-NAME, defined in Models.cpp
	// The smallest and largest corner coordinates of the box (the loop of CalculateCircular; also used by
	// cCarBrickManager::InitialiseObject). One definition for both sites. UNSURE-NAME: no PS2 symbol (MW inlines it).
	void GetExtents(Vector& p_min, Vector& p_max) const  // HELPER-FIT
	{
		p_min.x = 2147483648.0f;
		p_min.y = 2147483648.0f;
		p_min.z = 2147483648.0f;
		p_max.x = -2147483648.0f;
		p_max.y = -2147483648.0f;
		p_max.z = -2147483648.0f;
		for (int i = 0; i < 8; i++) {
			p_min.Min(Corners[i]);
			p_max.Max(Corners[i]);
		}
	}
	// FUNCTION: LEGORACERS2 0x4a8ed0
	void CalculateCircular()
	{
		Circular = 1;

		Vector min;
		Vector max;
		GetExtents(min, max);

		float dx = max.x - min.x;
		float dz = max.z - min.z;

		if (dx < dz) {
			if (dz > 0.0f && dx / dz > 0.5f) {
				Circular = 0;
			}
		}
		else if (dx > 0.0f && dz / dx > 0.5f) {
			Circular = 0;
		}
	}

	Vector Corners[8]; // 0x00
	int Circular;      // 0x60 PS2 cBoundingBox::Circular; cleared when the box is flat (x/z extents differ by more than 2x)
	Vector Centre;     // 0x64
	float Radius;     // 0x70
};

// Shadow data of a model, see 0x4c5bb0 (which builds one with the same inline constructor).
// SIZE 0x38
class sShadowInfo {
public:
	sShadowInfo()
		: pEdges(0), pNormals(0), NumEdges(0), NumNormals(0), Visible(1), Width(1.0f), Length(1.0f),
		  Offset(0.0f, 0.0f, 0.0f), TextureIndex(-1), Projected(0), Volumes(0), Instance(0)
	{
	}

	sShadowInfo* operator=(const sShadowInfo& p_other); // copy, shadow unit
	void SetDimensions(cBoundingBox& p_bounds, float p_a, float p_b); // fit the projected shadow to the bounds
	void SetNoOffset();                                            // clear the centre
	void GetCorners(Vector* p_out);                                // the four corners of the projected shadow

	char* pEdges; // 0x00 edges (sShadowEdge, 0x24 bytes each), "Shadow edge info"
	char* pNormals; // 0x04 face normals (Vector each), "Shadow face info"
	int NumEdges;   // 0x08 edge count
	int NumNormals;   // 0x0c face count
	int Visible;   // 0x10 shadow enabled
	float Width; // 0x14 half width of the projected shadow
	float Length; // 0x18 half depth of the projected shadow
	Vector Offset; // 0x1c centre of the projected shadow (PS2 Offset)
	int TextureIndex;   // 0x28 texture id, -1 = the renderer's default
	unsigned int Projected; // 0x2c bit per user: the texture was loaded for that user
	unsigned int Volumes; // 0x30 bit per user: that user owns the edge / face data
	int Instance;   // 0x34 number of users
};

// One entry of a skin's blend vertex table: the lookup array (one 16-bit index per blend) and
// the vector positions. Names after the allocation tags.
// SIZE 0x0c
struct sBlendVertex {
	int m_Count;              // 0x00
	short* m_pLookup;          // 0x04 "BlendVertex lookup array"
	Vector* m_pPositions;       // 0x08 "Vector positions"
};

// One bone influence: a position in the bone's space and its weight (1/256 units).
// SIZE 0x10
struct sSkinInfluence {
	float m_X;      // 0x00
	float m_Y;      // 0x04
	float m_Z;      // 0x08
	short m_Weight; // 0x0c
	short m_Bone;   // 0x0e
};

// One vertex of the skin ("blend vertices" data).
// SIZE 0x30
struct sSkinVertex {
	sSkinInfluence m_Inf[2]; // 0x00
	Vector m_Out;            // 0x20 the skinned position
	short m_Count;           // 0x2c number of influences
	short m_Padding;         // 0x2e cleared UNSURE-NAME
};

// Skin of a model (the "SKN0" chunk). Unit 0x4e7ef0 (Skin Process.cpp).
// UNSURE-NAME: the class name is a guess.
// SIZE 0x20
class cRenderSkin {
public:
	cRenderSkin(cModel* p_model, cFile& p_file);
	~cRenderSkin();
	void ProcessBlendVertices();
	void UpdateModel();

	cSkeleton* m_pSkeleton;       // 0x00 owner skeleton, set when its render object links the skin (UNSURE-NAME)
	cModel* m_pModel;              // 0x04
	int m_Enabled;                // 0x08 UNSURE-NAME
	int m_numBlendVertices;       // 0x0c number of sSkinVertex in m_blend (UNSURE-NAME)
	int m_numVertices;            // 0x10 number of meshes (entries of m_vertices)
	int m_BlendDirty;             // 0x14 set when the skeleton moved; the blend output is rebuilt then (UNSURE-NAME)
	void* m_pBlend;                // 0x18 "blend vertices"
	sBlendVertex* m_pVertices;      // 0x1c
};

// Two lists of resource ids sharing one allocation ("Model resources").
// SIZE 0x08
struct cModelResources {
	cModelResources() : pIndices(0), NumTextureIndices(0), NumMaterialIndices(0) {}

	void Initialise(int p_count0, int p_count1);
	void Shutdown();
	void UnloadResources();
	void Reset();
	int GetTexture(int p_index) const;
	int GetMaterial(int p_index) const;
	void SetTexture(int p_index, int p_id);
	void SetMaterial(int p_index, int p_id);

	short* pIndices;   // 0x00
	short NumTextureIndices; // 0x04
	short NumMaterialIndices; // 0x06
};

// The lights chosen for a placed object by the renderer's SetupLights (slot 0x3c): a mask of the lights
// that are on (-1 = not chosen yet) and the direction the lighting comes from.
// PS2 cActiveLights (DWARF: LightMask, GlobalDirection); its constructor is inline.
// SIZE 0x10
struct cActiveLights {
	// FUNCTION: LEGORACERS2 0x43b880
	cActiveLights() : LightMask(-1), GlobalDirection(0.0f, 0.0f, 0.0f) {}

	unsigned int LightMask;  // 0x00
	Vector GlobalDirection; // 0x04
};

// SIZE 0x48
class cModel {
public:
	cModel()
		: ModelID(0x324c444d), GlobalLight(0), Radius(0), pDetailLevels(0), pSortedDetail(0), pBoundingBox(0), pRenderSkin(0),
		  pPlatformSpecificGeometry(0), NumDetailLevels(0), AllowFading(1), pShadowFaceInfo(0), pCollData(0), CollDataLen(0)
	{
	}
	~cModel();

	// Visibility and z-order tests of one instance. UNSURE-NAME: no PS2 symbol (MW inlines them);
	// both take the float by value, which the original copies through a stack slot at each site.
	int IsVisible(float p_radius, const Vector* p_pos) const;
	int GetZOrder(float p_dist);
	void Render(cRenderObject& p_inst);
	void RenderDirectly(cRenderObject& p_obj) const; // PS2 RenderDirectly(cRenderObject&) const
	void ResetCollData(cCollisionShell* p_data, unsigned int p_size);
	static cModel* Read(const char* p_name, int p_collision, int p_unique, int p_flags); // UNSURE-NAME: PS2 cModel::Read?

	static const float MAX_RADIUS; // PS2 name: the radius of the generated models (spline, AI quad)
	// Mip selection (PS2 cModel statics, set by cRenderer::SetOptions).
	static float MipScreenSize; // instances whose screen size is below it draw their second group
	static int NoMipping;       // 1: the lowest detail levels (radius > 25 still uses the far group)
	int ReadCollisionData(cFile& p_file, unsigned int p_tag, int p_size);
	void ReadModel(const char* p_name, cFile& p_file, int p_unique, int p_flags);
	inline void ReadGeometry(cFile* file, int& geoTag, int& streamed, int p_unique, int& totalVertices, int& totalMeshes);
	inline void SetBounds(const struct sModelBoundsRecord& p_box, float p_angle);
	void FinaliseRenderGroups();
	cModel& operator=(const cModel& p_other);
	void ReplaceTexture(int p_old, int p_new);
	void SetShadowable(int p_a, const char* p_b, int p_c);
	void RenderShadowVolume(cRenderObject& p_instance) const;
	// UNSURE-NAME: invented helper name.
	sModelGroup* FindGroup(int p_type)
	{
		for (int i = 0; i < NumDetailLevels; i++) {
			if (pDetailLevels[i].Type == p_type) {
				return &pDetailLevels[i];
			}
		}

		return 0;
	}
	void ProduceShadowInfo(int p_a, const char* p_b);                              // shadow unit
	void DeleteShadowInfo();                                              // shadow unit
	void BuildShadowVolume(cRenderObject& p_inst) const;                              // draw the shadow volume, shadow unit
	void ReadShadowInfo(cFile& p_file, unsigned int p_tag, int p_size); // "SHA0" chunk, shadow unit
	// Bounding radius setter. Not in the PS2 symbols (always inlined); one site copies the constant through
	// the FPU (rule X58), so the original stored it through a float parameter.
	// UNSURE-NAME: invented helper name.
	void SetRadius(float p_radius) { Radius = p_radius; }
	float GetRadius() const { return Radius; } // UNSURE-NAME: no PS2 symbol (MW inlines it)
	// Allocates p_count groups, the first one of type 1. UNSURE-NAME: no PS2 symbol (MW inlines it).
	void SetNumGroups(int p_count)
	{
		NumDetailLevels = p_count;
		pDetailLevels = new sModelGroup[p_count];
		pDetailLevels[0].Type = tGeometryNormalDetail;
	}
	// Allocates p_count groups numbered 1..p_count; m_numGroups is not stored. Shared by ReadModel and operator=, so
	// it is defined inline in Models.cpp. UNSURE-NAME: no PS2 symbol (always inlined; PS2-SILENT).
	// UNSURE-NAME: invented helper name.
	void AllocGroups(int p_count);
	sModelGroup* GetGroups() const { return pDetailLevels; } // UNSURE-NAME: no PS2 symbol; const because operator= reads p_other through it

	unsigned int ModelID;                // 0x00 "MDL2"
	int GlobalLight;               // 0x04
	float Radius;              // 0x08
	sModelGroup* pDetailLevels;       // 0x0c
	sModelGroup* pSortedDetail;      // 0x10 replaces m_groups when drawing translucent
	// 1 or 0 (PS2 compares the same value with 1). UNSURE-NAME
	int HasBoundingBox() const
	{
		if (pBoundingBox != 0) {
			return 1;
		}
		return 0;
	}
	cBoundingBox* pBoundingBox;      // 0x14
	cRenderSkin* pRenderSkin;     // 0x18
	void* pPlatformSpecificGeometry;               // 0x1c
	int NumDetailLevels;             // 0x20
	int AllowFading;               // 0x24
	sShadowInfo* pShadowFaceInfo;          // 0x28
	cModelResources Resources; // 0x2c
	MatDiag UnitInertiaTensor; // 0x34 PS2 UnitInertiaTensor
	cCollisionShell* pCollData;     // 0x40 collision data
	unsigned int CollDataLen;      // 0x44 collision data size
	cModel& operator=(cModelJointList& p_list); // PS2-only declaration (Models.cpp, dead): no PC code. UNSURE-TYPE: return type
	void CalculateBoundingBox(Vector& p_min, Vector& p_max, Vector& p_centre, float& p_radius); // PS2-only declaration: no PC code
	void FindSupportVertex(const Vector& p_dir, Vector& p_out) const; // PS2-only declaration: no PC code
	void ReplaceTexture(const char* p_old, const char* p_new); // PS2-only declaration: no PC code
	void WriteShadowInfo(cFile& p_file); // PS2-only declaration: no PC code
};

// One loaded model and the name it was loaded under.
// SIZE 0x88
struct sModelCacheEntry {
	sModelCacheEntry()
	{
		m_pModel = 0;
		m_RefCount = 0;
	}

	int IsModelSame(const char* p_name);
	void StoreNewRecord(cModel* p_model, const char* p_name);

	// UNSURE-NAME: invented helper name.
	void Clear()
	{
		m_pModel = 0;
		m_RefCount = 0;
	}

	cModel* m_pModel;         // 0x00
	char m_Name[0x80];       // 0x04
	unsigned int m_RefCount; // 0x84
};

// Cache of loaded models, shared by name and reference counted.
class cModelTracker {
public:
	cModelTracker() : m_Count(0) {}

	cModel* GetLoadedModelPointer(const char* p_name);
	void StoreNewModel(cModel* p_model, const char* p_name);
	int DeleteModel(cModel* p_model);
	void AddNewReference(cModel* p_model);

	unsigned int m_Count;              // 0x00
	sModelCacheEntry m_Entries[0x200]; // 0x04
};

extern cModelTracker ModelTracker;


#endif // MODEL_H
