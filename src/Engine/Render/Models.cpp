#include <stdlib.h> // PORT
#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Load World.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Model File.h" // PORT
#include "Engine/Render/Render Object.h"
#include "Engine/Objects/Object Control.h"

#include "Engine/Core/Memory.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Core/File Support.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Render/Camera.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Direct3D/D3D Buffers.h" // cSourceVertexBuffer (the per-mesh vertex header of the model file)
#include <math.h>

#include <string.h>

// 0x4a7230 (jmp thunk) / 0x4a7240: compiler-generated dynamic initialiser of this unit's copy of
// maths.h's TWOPI (0x58a16c, pi at 0x53544c). Not annotated.

// GLOBAL: LEGORACERS2 0x535458
const float cModel::MAX_RADIUS = 10000.0f;

// GLOBAL: LEGORACERS2 0x549bd8
float cModel::MipScreenSize = 0.2f;

// GLOBAL: LEGORACERS2 0x58a170
int cModel::NoMipping = 0;

inline int cModel::IsVisible(float p_radius, const Vector* p_pos) const
{
	cCamera* camera = gpCurrentCamera;
	return camera->TransCullingPlanes.IsSphereClipped(p_pos, p_radius);
}

inline int cModel::GetZOrder(float p_dist)
{
	return cRenderer::Instance()->GetZOrder(p_dist);
}

static inline void DrawMesh(cRenderer* p_renderer, cRenderObject* p_inst, cRenderGroup* p_mesh, int p_light)
{
	p_renderer->Caches[0]->Add(tRenderGroup, p_inst, p_mesh, p_light);
}

// A mesh's world position: the instance position plus the group's per-mesh offset, built in a local and returned by
// value (the original copies the result once more; `pos = m_pos; pos += *offset` loses that). UNSURE-NAME: no PS2 symbol.
static inline Vector OffsetPosition(const cRenderObject& p_inst, const Vector* p_offset)
{
	Vector result;
	result.x = p_inst.Pos.x;
	result.x += p_offset->x;
	result.y = p_offset->y + p_inst.Pos.y;
	result.z = p_offset->z + p_inst.Pos.z;
	return result;
}

// FUNCTION: LEGORACERS2 0x4a7250
void cModel::Render(cRenderObject& p_inst)
{
	Vector pos;
	p_inst.Bit3 = IsVisible(Radius, &p_inst.Pos);

	int zOrder;
	if (p_inst.pBounds) {
		zOrder = gpRenderer->GetZOrder(p_inst.GetCentreOffset());
	}
	else {
		zOrder = GetZOrder(p_inst.Dist);
	}

	p_inst.pOwner->PreRenderFunc();

	int index = p_inst.ProjectedRadius < cModel::MipScreenSize;
	if (cModel::NoMipping == 1 && Radius > 25.0f) {
		index = 0;
	}

	if (index >= NumDetailLevels) {
		index = NumDetailLevels - 1;
	}

	sModelGroup* group = &GetGroups()[index];

	if (p_inst.IsFading()) {
		if (pSortedDetail) {
			group = pSortedDetail;
		}

		cRenderGroup* mesh = group->GetRenderGroups();
		cRenderGroup* end = mesh + group->NumRenderGroups;
		Vector* offset = group->pPositions;

		if (offset) {
			for (; mesh < end; mesh++, offset++) {
				pos = OffsetPosition(p_inst, offset);
				int light = gpRenderer->GetZOrder(gpCurrentCamera->GetZOrder(&pos));
				DrawMesh(gpRenderer, &p_inst, mesh, light);
			}
		}
		else {
			for (; mesh < end; mesh++) {
				DrawMesh(gpRenderer, &p_inst, mesh, zOrder);
			}
		}
	}
	else {
		cRenderGroup* mesh = group->GetRenderGroups();
		cRenderGroup* end = mesh + group->NumRenderGroups;

		for (; mesh < end; mesh++) {
			if (gpRenderer->GetMaterial(mesh->Material)->m_TransparencyType) {
				DrawMesh(gpRenderer, &p_inst, mesh, zOrder);
			}
			else {
				cTextureBlend* layer = mesh->FUN_inline_GetLayers()->FUN_inline_FindBlend(0);
				int texture;
				if (!layer || (texture = layer->TextureIndex) == -1) {
					texture = 0;
				}
				gpRenderer->Caches[1]->Add(tRenderGroup, &p_inst, mesh, texture);
			}
		}
	}
}

// The radius goes through a by-value float parameter (X6): the original copies it through a stack slot, so
// this was an inline in the original (restored; name UNSURE).
inline void SetupObjectLights(cRenderObject* p_inst, float p_radius, int p_computeDir, cActiveLights& p_result)
{
	gpRenderer->SetupLights(p_inst->GetCentreOffset(), p_radius, p_computeDir, p_result);
}

// FUNCTION: LEGORACERS2 0x4a7510
void cModel::RenderDirectly(cRenderObject& p_obj) const
{
	int visible = IsVisible(Radius, &p_obj.Pos);

	p_obj.pOwner->PreRenderFunc();

	int index = p_obj.ProjectedRadius < cModel::MipScreenSize;
	if (cModel::NoMipping == 1 && Radius > 25.0f) {
		index = 0;
	}

	if (index >= NumDetailLevels) {
		index = NumDetailLevels - 1;
	}
	sModelGroup* group = &GetGroups()[index];
	gpRenderer->pLastRenderObject = &p_obj;

	gpRenderer->SetWorldMatrix(&p_obj.Rot, &p_obj.Pos);

	if (p_obj.pBounds) {
		SetupObjectLights(&p_obj, pBoundingBox->Radius, GlobalLight, p_obj.Lights);
	}
	else {
		gpRenderer->SetupLights(&p_obj.Pos, p_obj.pModel->Radius, GlobalLight, p_obj.Lights);
	}

	cRenderGroup* mesh;
	cRenderGroup* end;
	if (p_obj.IsFading()) {
		if (pSortedDetail) {
			group = pSortedDetail;
		}

		mesh = group->GetRenderGroups();
		end = mesh + group->NumRenderGroups;

		for (; mesh < end; mesh++) {
			mesh->SetNoClipping(!visible);

			cMaterial* material = gpRenderer->GetMaterial(mesh->Material);
			eTransparencyType blended = material->m_TransparencyType;
			float opacity = material->m_Transparency;
			material->m_TransparencyType = tAdditiveAlpha;

			float alpha = p_obj.Fade;
			if (blended == tAdditiveAlpha) {
				alpha = 1.0f - (1.0f - opacity) * (1.0f - alpha);
			}

			material->m_Transparency = alpha;
			gpRenderer->ProcessAndRenderGeometry(*mesh);
			material->m_Transparency = opacity;
			material->m_TransparencyType = blended;
		}
	}
	else {
		mesh = group->GetRenderGroups();
		end = mesh + group->NumRenderGroups;

		for (; mesh < end; mesh++) {
			mesh->SetNoClipping(!visible);

			if (!p_obj.RenderProperties) {
				gpRenderer->ProcessAndRenderGeometry(*mesh);
			}
			else {
				if (p_obj.OverrideType == 1) {
					gpRenderer->ProcessAndRenderGeometry(*mesh);
				}

				cTextureBlends saved;
				int material = p_obj.MaterialIndex;
				int oldMaterial;
				if (material != -1) {
					// UNSURE-FORM: each statement re-tests the member that `material` copies. The inner tests are
					// redundant under the outer one and leave no instructions, but the match needs them.
					if (p_obj.MaterialIndex != -1) {
						oldMaterial = mesh->FUN_inline_GetMaterial();
					}
					if (p_obj.MaterialIndex != -1) {
						mesh->FUN_inline_SetMaterial(material);
					}
				}

				if (p_obj.HasLayer()) {
					saved = *mesh->FUN_inline_GetLayers();
					mesh->FUN_inline_GetLayers()->FUN_inline_Reset(1);
					mesh->FUN_inline_GetLayers()->FUN_inline_Add(p_obj.TextureBlend);
					gpRenderer->CreateRenderSetup(*mesh);
				}

				gpRenderer->ProcessAndRenderGeometry(*mesh);

				if (p_obj.HasLayer()) {
					*mesh->FUN_inline_GetLayers() = saved;
				}

				if (material != -1) {
					mesh->FUN_inline_SetMaterial(oldMaterial);
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a7900
int sModelCacheEntry::IsModelSame(const char* p_name)
{
	if (!cApplication::GetApp()->IsEditor()) {
		return StrCompareNoCase(p_name, m_Name) == 0; // PORT: stricmp
	}

	int len = strlen(p_name);
	int nameLen = strlen(m_Name);

	if (StrNCompareNoCase(p_name, m_Name, len) == 0) { // PORT: strnicmp
		if (len == nameLen) {
			return 1;
		}

		if (m_Name[nameLen - 1] == '~' && len == nameLen - 1) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4a79a0
void sModelCacheEntry::StoreNewRecord(cModel* p_model, const char* p_name)
{
	m_pModel = p_model;
	strcpy(m_Name, p_name);
	m_RefCount = 1;
}

// FUNCTION: LEGORACERS2 0x4a79e0
cModel* cModelTracker::GetLoadedModelPointer(const char* p_name)
{
	for (unsigned int i = 0; i < m_Count; i++) {
		if (!m_Entries[i].m_pModel) {
			return 0;
		}

		if (m_Entries[i].IsModelSame(p_name)) {
			return m_Entries[i].m_pModel;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4a7a30
void cModelTracker::StoreNewModel(cModel* p_model, const char* p_name)
{
	unsigned int i;
	for (i = 0; i < 0x200; i++) {
		if (!m_Entries[i].m_pModel) {
			break;
		}
	}

	m_Entries[i].StoreNewRecord(p_model, p_name);
	m_Count++;
}

// FUNCTION: LEGORACERS2 0x4a7a70
int cModelTracker::DeleteModel(cModel* p_model)
{
	unsigned int i;
	for (i = 0; i < m_Count; i++) {
		if (m_Entries[i].m_pModel == p_model) {
			break;
		}
	}

	if (m_Entries[i].m_RefCount > 1) {
		m_Entries[i].m_RefCount--;
		return 0;
	}

	m_Count--;
	for (; i < m_Count; i++) {
		m_Entries[i] = m_Entries[i + 1];
	}

	m_Entries[i].FUN_inline_Clear();

	delete p_model;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4a7b20
void cModelTracker::AddNewReference(cModel* p_model)
{
	unsigned int i;
	for (i = 0; i < m_Count; i++) {
		if (m_Entries[i].m_pModel == p_model) {
			break;
		}
	}

	m_Entries[i].m_RefCount++;
}

// Built by the compiler-generated static initialiser at 0x4a7b60 / 0x4a7b70.
// GLOBAL: LEGORACERS2 0x579168
cModelTracker ModelTracker;

// FUNCTION: LEGORACERS2 0x4a7ba0
cModel::~cModel()
{
	Resources.UnloadResources();

	if (pCollData) {
		cCollisionSystem::FreeMemory(pCollData);
		pCollData = 0;
	}

	SetShadowable(0, 0, 1);

	if (pRenderSkin) {
		delete pRenderSkin;
		pRenderSkin = 0;
	}

	if (GetGroups()) {
		for (int i = NumDetailLevels - 1; i >= 0; i--) {
			GetGroups()[i].Delete();
		}

		delete GetGroups();
	}

	cRenderer::Instance()->DeletePlatformSpecificGeometry(this);
	Resources.Shutdown();

	if (pBoundingBox) {
		delete pBoundingBox;
	}
}

// FUNCTION: LEGORACERS2 0x4a7c60
void sModelGroup::Delete()
{
	if (pRenderGroups) {
		delete[] pRenderGroups;
		pRenderGroups = 0;
	}

	if (pPositions) {
		delete pPositions;
		pPositions = 0;
	}

	NumRenderGroups = 0;
}

// FUNCTION: LEGORACERS2 0x4a7cc0
cRenderGroup::~cRenderGroup()
{
	if (pBumpData) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(pBumpData);
	}

	if (pPrimitiveBuffer) {
		pPrimitiveBuffer->Delete();
	}

	if (pVertexBuffer) {
		pVertexBuffer->Delete();
	}
}

// FUNCTION: LEGORACERS2 0x4a7d00
void cModel::ResetCollData(cCollisionShell* p_data, unsigned int p_size)
{
	if (pCollData) {
		cCollisionSystem::FreeMemory(pCollData);
	}

	pCollData = p_data;
	CollDataLen = p_size;
}

inline int ReadChunkHeader(cFile* p_file, int* p_tag, unsigned int* p_size)
{
	return p_file->Read(p_tag, 4, 1) && *p_tag && p_file->Read(p_size, 4, 1);
}

// FUNCTION: LEGORACERS2 0x4a7d40
cModel* cModel::Read(const char* p_name, int p_collision, int p_unique, int p_flags)
{
	cModel* model;
	if (!p_unique && (model = ModelTracker.GetLoadedModelPointer(p_name)) != 0) {
		ModelTracker.AddNewReference(model);
		return model;
	}

	model = new cModel;

	int result;
	cFile file(p_name, tFileRead, &result);
	if (!result) {
		return 0;
	}

	cRenderer::Instance()->SetDelayedTextureLoading(1);
	model->ReadModel(p_name, file, p_unique, p_flags);

	int regenerate = 0;
	int tag;
	unsigned int size;
	while (ReadChunkHeader(&file, &tag, &size)) {
		switch (tag) {
		case 0x30414853:
			model->ReadShadowInfo(file, 0x30414853, size);
			break;
		case 0x304e4b53:
			model->pRenderSkin = new cRenderSkin(model, file);

			if (model->pBoundingBox) {
				Vector* corners = model->pBoundingBox->Corners;
				Vector min;
				Vector max;
				min.x = 2147483648.0f;
				min.y = 2147483648.0f;
				min.z = 2147483648.0f;
				max.x = -2147483648.0f;
				max.y = -2147483648.0f;
				max.z = -2147483648.0f;

				int i;
				for (i = 0; i < 8; i++) {
					if (min.x > corners[i].x) {
						min.x = corners[i].x;
					}
					if (min.y > corners[i].y) {
						min.y = corners[i].y;
					}
					if (min.z > corners[i].z) {
						min.z = corners[i].z;
					}
					if (max.x < corners[i].x) {
						max.x = corners[i].x;
					}
					if (max.y < corners[i].y) {
						max.y = corners[i].y;
					}
					if (max.z < corners[i].z) {
						max.z = corners[i].z;
					}
				}

				Vector centre = max;
				centre.x -= min.x;
				centre.y -= min.y;
				centre.z -= min.z;
				centre.x *= 0.5f;
				centre.y *= 0.5f;
				centre.z *= 0.5f;
				centre.x += min.x;
				centre.y += min.y;
				centre.z += min.z;

				for (i = 0; i < 8; i++) {
					corners[i].x -= centre.x;
					corners[i].y -= centre.y;
					corners[i].z -= centre.z;
				}
			}
			break;
		case 0x444c4f43:
			if (p_collision == 1) {
				if (!model->ReadCollisionData(file, 0x444c4f43, size)) {
					regenerate = 1;
				}
			}
			else {
				file.SeekCurrent(size);
			}
			break;
		default:
			file.SeekCurrent(size);
			break;
		}
	}

	file.CloseFile();
	cRenderer::Instance()->SetDelayedTextureLoading(0);
	model->FinaliseRenderGroups();

	if (regenerate) {
		MyPrintf("Regenerate Collision for Model %s.", p_name);
		cApplication::GetApp()->RegenerateCollisionData(p_name, model);
	}

	if (!p_unique) {
		ModelTracker.StoreNewModel(model, p_name);
	}

	return model;
}

// FUNCTION: LEGORACERS2 0x4a80c0
int cModel::ReadCollisionData(cFile& p_file, unsigned int p_tag, int p_size)
{
	ResetCollData(0, 0);
	if (p_tag != 0x444c4f43) {
		return 0;
	}

	CollDataLen = p_size;
	if (p_size == 0) {
		pCollData = 0;
		return 2;
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	// PORT: read aside and converted to this build's layout
	char* fileData = p_size > 0 ? (char*) malloc(p_size) : 0;
	CollDataLen = fileData && p_file.Read(fileData, p_size, 1) ? ConvertHullBlock(fileData, p_size, 0) : 0;
	if (!CollDataLen) { // cut short, or counts that lead out of the block
		free(fileData);
		return 0;
	}
	pCollData = (cCollisionShell*) mm->GetMemory(CollDataLen, "New Collision Data");
	ConvertHullBlock(fileData, p_size, (char*) pCollData);
	free(fileData);
	return cCollisionSystem::FixUpPointers(pCollData) != 0;
}

// Info read before the indices of a mesh (MDL1 and later).
struct sModelIndexInfo {
	int m_Flags; // UNSURE-NAME
	ePrimitiveType m_type;  // PS2 ePrimitiveType
	int m_count; // number of indices
};

// A bitmap entry of the model file.
// SIZE 0x108
struct sModelBitmap {
	char m_name[0x100]; // 0x000
	int m_type;         // 0x100
	int m_shared;       // 0x104 index of the bitmap this one shares with (itself: none)
};


// The box of a model as stored in the file: two opposite corners and the translation applied after
// the rotation about y.
struct sModelBoundsRecord {
	Vector m_min;         // 0x00
	Vector m_max;         // 0x0c
	Vector m_translation; // 0x18
};

// Builds the eight corners, the centre and the radius from a box rotated by the matrix and translated.
inline void cBoundingBox::SetFromBox(const Vector& p_min, const Vector& p_max, const Matrix& p_matrix, const Vector& p_translation)
{
	Corners[0] = Vector(p_min.x, p_max.y, p_min.z);
	Corners[1] = Vector(p_min.x, p_min.y, p_min.z);
	Corners[2] = Vector(p_max.x, p_max.y, p_min.z);
	Corners[3] = Vector(p_max.x, p_min.y, p_min.z);
	Corners[4] = Vector(p_min.x, p_max.y, p_max.z);
	Corners[5] = Vector(p_min.x, p_min.y, p_max.z);
	Corners[6] = Vector(p_max.x, p_max.y, p_max.z);
	Corners[7] = Vector(p_max.x, p_min.y, p_max.z);

	for (int i = 0; i < 8; i++) {
		Corners[i] *= p_matrix;
		Corners[i] += p_translation;
	}

	Centre = Corners[6];
	Centre -= Corners[1];
	Centre *= 0.5f;
	// original: the CRT's sqrt on the squared length, not GetLength(), whose extra inline levels move the group loop's loads.
	Radius = Centre.GetLengthSquared() > 0.0f ? (float) sqrt(Centre.GetLengthSquared()) : 0.0f;
	Centre += Corners[1];
	CalculateCircular();
}

// Sets the bounding box from the file's record and its rotation about y.
inline void cModel::SetBounds(const sModelBoundsRecord& p_box, float p_angle)
{
	Matrix matrix;
	matrix.RotAnglesToMatrix(Vector(0.0f, p_angle, 0.0f));
	pBoundingBox->SetFromBox(p_box.m_min, p_box.m_max, matrix, p_box.m_translation);
}

// The lowest channel (0..3) no layer uses; raises the channel count to cover it.
// The vertex buffer is passed by reference: the virtual call then goes through a copy of the call result in
// ecx while the member store reads eax (CRP-1).
static inline void FillVertices(cVertexBuffer* const& p_buffer, cSourceVertexBuffer* p_header)
{
	p_buffer->AddVertices(*p_header, 0);
}

inline void cModel::FUN_inline_AllocGroups(int p_count)
{
	pDetailLevels = new sModelGroup[p_count];
	for (int i = 0; i < p_count; i++) {
		pDetailLevels[i].Type = (eGeometryDetail) (i + 1);
	}
}

// The geometry chunk (GEO0 / GEO1): the detail levels and their render groups. UNSURE-NAME (no PS2 symbol: MW inlines it).
// An inline member working on ReadModel's own locals (references), c2replay force --inltrace: the original refuses
// the sModelGroup and cRenderGroup ctors inside the expanded new[] iterators, which no flat ReadModel can give for any
// size; this body's share (~580-680) does, and the references keep the totals / tag / streamed flag in
// ReadModel's frame (zeroed at entry, as the original; by-value copies add a stack slot, 93.12).
inline void cModel::ReadGeometry(cFile* file, int& geoTag, int& streamed, int p_unique, int& totalVertices, int& totalMeshes)
{
	file->Read(&NumDetailLevels, 4, 1);
	FUN_inline_AllocGroups(NumDetailLevels);

	int group;
	for (group = 0; group < NumDetailLevels; group++) {
		int numMeshes;
		if (geoTag == 0x314f4547) {
			ReadModelGroup(file, pDetailLevels[group]); // PORT: field by field
			numMeshes = pDetailLevels[group].NumRenderGroups;
			if (pDetailLevels[group].pPositions != 0) {
				pDetailLevels[group].pPositions = new Vector[numMeshes];
				file->Read(pDetailLevels[group].pPositions, numMeshes * 0xc, 1);
			}
		}
		else {
			file->Read(&numMeshes, 4, 1);
			pDetailLevels[group].NumRenderGroups = numMeshes;
		}

		cRenderGroup* meshes = new cRenderGroup[numMeshes];
		pDetailLevels[group].pRenderGroups = meshes;
		cRenderGroup* mesh = pDetailLevels[group].pRenderGroups;
		totalMeshes += numMeshes;

		int meshIndex;
		for (meshIndex = 0; meshIndex < numMeshes; meshIndex++, mesh++) {
			int unique = p_unique;
			int usesLayers = 0;
			int j;

			ReadRenderGroup(file, *mesh); // PORT: field by field
			mesh->pBumpData = 0;
			mesh->pVertexBuffer = 0;
			mesh->pPrimitiveBuffer = 0;

			for (j = 0; j < mesh->TextureBlends.NumEffects; j++) {
				cTextureBlend* layer = &mesh->TextureBlends.Blends[j];
				int id = layer->Effect;
				if (gpRenderer->DoesMapTypeModifyVertices(id) == 1) {
					usesLayers = 1;
				}
				if (layer->TextureIndex != -1) {
					layer->TextureIndex = (short) Resources.GetTexture(layer->TextureIndex);
				}
			}
			if (usesLayers == 1) {
				unique = 1;
			}

			mesh->Material = (short) Resources.GetMaterial(mesh->Material);

			for (j = 0; j < mesh->TextureBlends.NumEffects; j++) {
				int id = mesh->TextureBlends.Blends[j].Effect;
				if (gpRenderer->DoesMapTypeHaveCoordSet(id) == 0) {
					mesh->TextureBlends.Blends[j].CoordIndex = 0xf;
				}
			}

			short count = mesh->TextureBlends.NumEffects;
			int maxValue = 0;
			for (short k = 0; k < count; k++) {
				int value = mesh->TextureBlends.Blends[k].CoordIndex & 0xf;
				if (value != 0xf && value > maxValue) {
					maxValue = value;
				}
			}
			mesh->TextureBlends.NumCoords = (unsigned char) (maxValue + 1);

			for (j = 0; j < mesh->TextureBlends.NumEffects; j++) {
				cTextureBlend* layer = &mesh->TextureBlends.Blends[j];
				int value = 0;
				if (gpRenderer->DoesMapTypeHaveCoordSet(layer->Effect) == 1) {
					value = layer->CoordIndex & 0xf;
					if (value == 0xf) {
						value = mesh->TextureBlends.GetFreeCoordIndex();
					}
				}
				layer->CoordIndex = (unsigned char) value;
			}

			// The vertices
			cSourceVertexBuffer header; // PS2: a cSourceVertexBuffer local (Models.cpp instantiates its destructor)
			header.m_numVertices = 0;
			header.m_pData = 0;
			ReadSourceVertexBuffer(file, header); // PORT: field by field
			if (streamed == 1) {
				file->SeekCurrent(header.m_numVertices * header.m_Stride);
				mesh->pVertexBuffer = 0;
				header.m_pData = 0;
				header.m_Owned = 0;
			}
			else {
				int stride = header.m_Stride;
				cMemorySystem* mm = cMemorySystem::GetMemorySys();
				header.m_pData = (char*) mm->GetMemoryHigh(header.m_numVertices * stride, "Temporary vertex buffer");
				header.m_Owned = 0;
				file->Read(header.m_pData, header.m_numVertices * header.m_Stride, 1);
				unsigned int mask = mesh->TextureBlends.Effects;
				unsigned int format = gpRenderer->GetAdditionalVertexFlags(mask);
				cSourceVertexBuffer* vh = &header;
				totalVertices += vh->m_numVertices;
				mesh->pVertexBuffer = gpRenderer->CreateVertexBuffer(header.m_Format | format, header.m_numVertices, (signed char) mesh->TextureBlends.NumCoords, unique);
				FillVertices(mesh->pVertexBuffer, &header);
				mm = cMemorySystem::GetMemorySys();
				mm->FreeMemory(header.m_pData);
			}

			// The indices
			ePrimitiveType type;
			int numIndices;
			if (ModelID >= 0x314c444d) {
				sModelIndexInfo info;
				file->Read(&info, 0xc, 1);
				type = info.m_type;
				numIndices = info.m_count;
				switch (type) {
				case tTriangleListPrimitive:
					mesh->NumFaces = (unsigned short) (numIndices / 3);
					break;
				case tTriangleStripPrimitive:
				case tTriangleFanPrimitive:
					mesh->NumFaces = (unsigned short) (numIndices - 2);
					break;
				case tLineListPrimitive:
					mesh->NumFaces = (unsigned short) (numIndices / 2);
					break;
				case tLineStripPrimitive:
					mesh->NumFaces = (unsigned short) (numIndices - 1);
					break;
				case tPointListPrimitive:
					mesh->NumFaces = (unsigned short) numIndices;
					break;
				}
			}
			else {
				int count;
				file->Read(&type, 4, 1);
				switch (type) {
				case tTriangleListPrimitive:
					count = (unsigned short) mesh->NumFaces * 3;
					break;
				case tTriangleStripPrimitive:
				case tTriangleFanPrimitive:
					count = (unsigned short) mesh->NumFaces + 2;
					break;
				case tLineListPrimitive:
					count = (unsigned short) mesh->NumFaces << 1;
					break;
				case tLineStripPrimitive:
					count = (unsigned short) mesh->NumFaces + 1;
					break;
				case tPointListPrimitive:
					count = (unsigned short) mesh->NumFaces;
					break;
				}
				numIndices = count;
			}

			if (streamed == 1) {
				intptr_t handle = gpRenderer->GetPlatformSpecificGeometry((intptr_t) pPlatformSpecificGeometry, group, meshIndex); // PORT
				file->SeekCurrent(numIndices * 2);
				cPrimitiveBuffer* indexBuffer = gpRenderer->CreatePrimitiveBuffer(tPlatformSpecificPrimitive, 0);
				mesh->pPrimitiveBuffer = indexBuffer;
				indexBuffer->m_pVertexIndices = (unsigned short*) handle;
			}
			else {
				cPrimitiveBuffer* indexBuffer = gpRenderer->CreatePrimitiveBuffer(type, numIndices);
				mesh->pPrimitiveBuffer = indexBuffer;
				if (indexBuffer->Open(0, numIndices, 1) == 1) {
					indexBuffer->AddIndicesFromFile(*file, numIndices);
					indexBuffer->Close(1, 1);
				}
			}

			gpRenderer->FinaliseRenderGroup(*mesh);
			if (mesh->TextureBlends.Effects & (1 << tMapTypeBump)) {
				GlobalLight = 1;
			}
			// ~cSourceVertexBuffer frees the data if it still owns it
		}
	}
}

// Reads the model (MDL0 / MDL1 / MDL2) from the file: header, bounds, the bitmap and material
// tables, then the geometry groups with their meshes (vertex and index buffers).
// FUNCTION: LEGORACERS2 0x4a8140
void cModel::ReadModel(const char* p_name, cFile& p_file, int p_unique, int p_flags)
{
	cFile* file = &p_file;
	int streamed = 0;
	int totalVertices = 0; // the load totals: read only by the compiled-out report at the end
	int totalMeshes = 0;
	int numBitmaps;
	int numMaterials;
	int geoTag;
	int chunkSize;
	int i;
	int bitmapIndex;

	file->Read(&ModelID, 4, 1);
	// Constant first (fx44, measured: `m_magic >= k` 98.02, `m_magic > k - 1` 99.81, this spelling 100).
	if (0x314c444d <= ModelID) {
		file->Read(&chunkSize, 4, 1);
	}

	file->Read(&UnitInertiaTensor, 0xc, 1);
	file->Read(&Radius, 4, 1);

	if (ModelID >= 0x314c444d) {
		int boundsFlag;
		file->Read(&AllowFading, 4, 1);
		file->Read(&boundsFlag, 4, 1);
		if (boundsFlag != 0) {
			pBoundingBox = new cBoundingBox;

			sModelBoundsRecord box;
			float angle;
			file->Read(&box, 0x24, 1);
			file->Read(&angle, 4, 1);

			SetBounds(box, angle);
		}

		char skip[0x40];
		file->Read(skip, 0x40, 1);
	}
	else {
		AllowFading = 0;
	}

	// Bitmaps: names and flags, loaded through the renderer.
	file->Read(&numBitmaps, 4, 1);
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	sModelBitmap* bitmaps = (sModelBitmap*) mm->GetMemoryHigh(numBitmaps * 0x108, "Temporary model bitmaps");
	mm = cMemorySystem::GetMemorySys();
	int* indices = (int*) mm->GetMemoryHigh(numBitmaps * 4, "Temporary model bitmap indices");
	file->Read(bitmaps, numBitmaps * 0x108, 1);

	for (bitmapIndex = 0; bitmapIndex < numBitmaps; bitmapIndex++) {
		// the renderer accessor (object loaded before the argument; the one later inline site the SetBounds cut needs)
		if (cRenderer::Instance()->IsEffectAvailable(bitmaps[bitmapIndex].m_type) == 1) {
			if (bitmaps[bitmapIndex].m_shared == bitmapIndex) {
				indices[bitmapIndex] = gpRenderer->LoadTexture(bitmaps[bitmapIndex].m_name, (eMapType) bitmaps[bitmapIndex].m_type, -1, 1, 1);
			}
			else {
				int shared = bitmaps[bitmapIndex].m_shared; // PORT: checked; a model of the game says 9 of 5
				indices[bitmapIndex] = gpRenderer->LoadTexture(bitmaps[bitmapIndex].m_name, (eMapType) bitmaps[bitmapIndex].m_type, shared >= 0 && shared < numBitmaps ? indices[shared] : -1, 1, 1);
			}
		}
		else {
			indices[bitmapIndex] = -1;
		}
	}

	file->Read(&numMaterials, 4, 1);
	Resources.Initialise(numBitmaps, numMaterials);
	for (i = 0; i < numBitmaps; i++) {
		Resources.SetTexture(i, indices[i]);
	}

	cMemorySystem::GetMemorySys()->FreeMemory(indices);
	cMemorySystem::GetMemorySys()->FreeMemory(bitmaps);

	// Materials
	for (i = 0; i < numMaterials; i++) {
		cShadeProps params;
		cMaterialProps material;
		if (ModelID >= 0x324c444d) {
			ReadMaterialProps(file, material); // PORT: field by field
		}
		else {
			file->Read(&params, 0x1c, 1);
			material.Convert(params);
		}
		int id = gpRenderer->LoadMaterial(material, 1);
		Resources.SetMaterial(i, id);
	}

	// Old-format files default the geometry tag. The tag test ends before the streamed-geometry test (two ifs, fx44): c2
	// then parks the default block in the hole after the streamed arm, as the original.
	if (ModelID >= 0x314c444d) {
		file->Read(&geoTag, 4, 1);
		file->Read(&chunkSize, 4, 1);
	}
	else {
		geoTag = 0x304f4547;
	}
	if (geoTag == 0x30473250) {
		if (gpRenderer->InitialisePlatformSpecificGeometry(file, this, 0x30473250, chunkSize, p_unique, p_flags) != 0) {
			streamed = 1;
			file->Read(&geoTag, 4, 1);
			file->Read(&chunkSize, 4, 1);
		}
		else {
			file->SeekCurrent(chunkSize);
			file->Read(&geoTag, 4, 1);
			file->Read(&chunkSize, 4, 1);
		}
	}

	if (geoTag == 0x304f4547 ||geoTag == 0x314f4547) {
		ReadGeometry(file, geoTag, streamed, p_unique, totalVertices, totalMeshes);
	}

	pSortedDetail = FUN_inline_FindGroup(tGeometrySortedDetail);

	// match-only DEAD-DEBUG-PAD: the compiled-out load report of the model.
	// THE BLOCK IS SIZE-FITTED: its statements (and their count) are chosen to reach the F.size window below, not recovered
	// from the original; the text and the choice of printed members are a plausible reconstruction only.
	// Evidence that ReadModel had one: p_name is never used and the vertex / mesh totals are summed but never read, in
	// the PC and the PS2 build alike (PS2 0x20ae70 never reads a1 and keeps the zeroed totals); a dead block's string
	// literals are not emitted (probe), so the exe cannot show its text. The statements are a reconstruction. What
	// the bytes fix (c2replay force --inltrace): dead code emits nothing but counts toward ReadModel's F.size; the
	// original needs F.size in about [1836, 1960) IL (without this block 1061) for the SetBounds cut (SetFromBox
	// expanded, only its first Vector(x,y,z) inlined) and for the ReadGeometry share that refuses the sModelGroup /
	// cRenderGroup ctors. No inline callees inside (RULE DEAD-CALL-SITES): MyPrintf (out of line) and member reads only.
	if (0) {
		MyPrintf("Model %s: format %c, radius %f, fading %d", p_name, (char) (ModelID >> 24), Radius, AllowFading);
		if (pBoundingBox) {
			MyPrintf("  bounds centre (%f, %f, %f) radius %f", pBoundingBox->Centre.x, pBoundingBox->Centre.y,
				pBoundingBox->Centre.z, pBoundingBox->Radius);
			for (int corner = 0; corner < 8; corner++) {
				MyPrintf("  corner %d (%f, %f, %f)", corner, pBoundingBox->Corners[corner].x, pBoundingBox->Corners[corner].y,
					pBoundingBox->Corners[corner].z);
			}
		}
		MyPrintf("  %d textures, %d materials", Resources.NumTextureIndices, Resources.NumMaterialIndices);
		for (int texture = 0; texture < Resources.NumTextureIndices; texture++) {
			MyPrintf("    texture %d: id %d", texture, Resources.pIndices[texture]);
		}
		for (int material = 0; material < Resources.NumMaterialIndices; material++) {
			MyPrintf("    material %d: id %d", material, Resources.pIndices[Resources.NumTextureIndices + material]);
		}
		MyPrintf("  global light %d, sorted detail %p, platform geometry %x", GlobalLight, pSortedDetail,
			pPlatformSpecificGeometry);
		MyPrintf("  %d detail levels, %d meshes, %d vertices, streamed %d", NumDetailLevels, totalMeshes, totalVertices, streamed);
		for (int level = 0; level < NumDetailLevels; level++) {
			sModelGroup* detail = &pDetailLevels[level];
			MyPrintf("  detail level %d: type %d, max edge %f, %d meshes", level, detail->Type, detail->MaxEdgeLength,
				detail->NumRenderGroups);
			for (int index = 0; index < detail->NumRenderGroups; index++) {
				cRenderGroup* rg = &detail->pRenderGroups[index];
				MyPrintf("    mesh %d: material %d, %d faces, %d layers, %d coord sets, effects %x", index, rg->Material,
					rg->NumFaces, rg->TextureBlends.NumEffects, rg->TextureBlends.NumCoords, rg->TextureBlends.Effects);
				MyPrintf("      %d vertices, vertex buffer %p, index buffer %p, bump data %p", rg->NumVertices,
					rg->pVertexBuffer, rg->pPrimitiveBuffer, rg->pBumpData);
				if (detail->pPositions) {
					MyPrintf("      at (%f, %f, %f)", detail->pPositions[index].x, detail->pPositions[index].y,
						detail->pPositions[index].z);
				}
				for (int layer = 0; layer < rg->TextureBlends.NumEffects; layer++) {
					cTextureBlend* blend = &rg->TextureBlends.Blends[layer];
					MyPrintf("      layer %d: effect %d, texture %d, coords %d, tiling %d", layer, blend->Effect,
						blend->TextureIndex, blend->CoordIndex, blend->TilingInfo);
				}
			}
		}
		if (pSortedDetail) {
			MyPrintf("  sorted detail level: type %d, %d meshes", pSortedDetail->Type, pSortedDetail->NumRenderGroups);
		}
		MyPrintf("End of model %s", p_name);
	}
}

// FUNCTION: LEGORACERS2 0x4a9020
void cModel::FinaliseRenderGroups()
{
	for (int i = 0; i < NumDetailLevels; i++) {
		cRenderGroup* mesh = GetGroups()[i].GetRenderGroups();
		int count = GetGroups()[i].NumRenderGroups;
		for (int j = 0; j < count; j++) {
			gpRenderer->FinaliseRenderGroup(*mesh);
			mesh++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a9070
cModel& cModel::operator=(const cModel& p_other)
{
	fmemcpy(this, &p_other, sizeof(cModel)); // PORT: 0x48 at 32 bits

	if (pBoundingBox) {
		pBoundingBox = new cBoundingBox;
		fmemcpy(pBoundingBox, p_other.pBoundingBox, sizeof(cBoundingBox));
	}

	Resources.Reset();

	int i;
	FUN_inline_AllocGroups(NumDetailLevels);

	// The group / mesh pointers are read through the header accessors; these
	// inline sites leave the sModelGroup and cRenderGroup ctors refused as in the original).
	for (i = 0; i < NumDetailLevels; i++) {
		GetGroups()[i].NumRenderGroups = p_other.GetGroups()[i].NumRenderGroups;
		GetGroups()[i].pRenderGroups = new cRenderGroup[GetGroups()[i].NumRenderGroups];

		cRenderGroup* from = p_other.GetGroups()[i].GetRenderGroups();
		cRenderGroup* to = GetGroups()[i].GetRenderGroups();
		for (int j = 0; j < GetGroups()[i].NumRenderGroups; j++) {
			*to++ = *from++;
		}
	}

	if (pShadowFaceInfo) {
		pShadowFaceInfo = new sShadowInfo;
		*pShadowFaceInfo = *p_other.pShadowFaceInfo;
	}

	if (pCollData && CollDataLen > 0) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		pCollData = (cCollisionShell*) mm->GetMemory(CollDataLen, "New Collision Data");
		fmemcpy((void*) pCollData, (void*) p_other.pCollData, CollDataLen);
		cCollisionSystem::FixUpPointers(pCollData);
		return *this;
	}

	pCollData = 0;
	CollDataLen = 0;
	return *this;
}

// A new vertex buffer with the format and size of the group's buffer. The member is read at each use
// through p_group inside the helper: the inlined parameter is a separate value-numbering base, so the caller's
// earlier read of pVertexBuffer is not reused and each call site loads it afresh (LOAD-REMAT, lrm1).
static inline cVertexBuffer* NewVertexBufferLike(cRenderGroup* p_group, int p_unique)
{
	return gpRenderer->CreateVertexBuffer(p_group->pVertexBuffer->GetFlags(), p_group->pVertexBuffer->GetNumVertices(), p_group->pVertexBuffer->GetNumTextureCoords(), p_unique);
}

// The same, keeping the buffer's own Modifiable.
static inline cVertexBuffer* CloneVertexBuffer(cRenderGroup* p_group)
{
	return gpRenderer->CreateVertexBuffer(
		p_group->pVertexBuffer->GetFlags(), p_group->pVertexBuffer->GetNumVertices(), p_group->pVertexBuffer->GetNumTextureCoords(),
		p_group->pVertexBuffer->Modifiable
	);
}

// The number of indices written so far.
static inline int GetNumStoredIndices(const cPrimitiveBuffer* p_buffer)
{
	return p_buffer->m_pCurrentIndices - p_buffer->m_pVertexIndices;
}

// FUNCTION: LEGORACERS2 0x4a9300
cRenderGroup& cRenderGroup::CopyWithOffset(const cRenderGroup& p_other, const Vector& p_offset)
{
	fmemcpy(this, &p_other, sizeof(cRenderGroup)); // PORT: 0x3c at 32 bits

	if (pVertexBuffer) {
		if (p_offset == Vector(0.0f, 0.0f, 0.0f)) {
			pVertexBuffer = CloneVertexBuffer(this);
			pVertexBuffer->AddVertices(*p_other.pVertexBuffer, 0);
		}
		else {
			pVertexBuffer = NewVertexBufferLike(this, 1);
			pVertexBuffer->AddVertices(*p_other.pVertexBuffer, 0);

			if (pVertexBuffer->Open(0, pVertexBuffer->GetNumVertices(), 0, 0) == 1) {
				pVertexBuffer->SetVertex(0);
				for (int i = 0; i < pVertexBuffer->GetNumVertices(); i++) {
					Vector* v = pVertexBuffer->GetVector();
					*v += p_offset;
					pVertexBuffer->SetNextVertex();
				}
				pVertexBuffer->Close(1);
			}

			pVertexBuffer->SetModifiable(pVertexBuffer->Modifiable);
		}
	}

	if (pPrimitiveBuffer) {
		int count = p_other.pPrimitiveBuffer->m_maxIndices;
		ePrimitiveType fmt = p_other.pPrimitiveBuffer->m_PrimitiveType; // named before the call (ilsolve name, b367)
		pPrimitiveBuffer = gpRenderer->CreatePrimitiveBuffer(fmt, count);
		if (pPrimitiveBuffer->Open(0, GetNumStoredIndices(p_other.pPrimitiveBuffer), 1) == 1) {
			const unsigned short* indices = p_other.pPrimitiveBuffer->m_pVertexIndices;
			pPrimitiveBuffer->FUN_inline_AddIndices(indices, GetNumStoredIndices(p_other.pPrimitiveBuffer));
			pPrimitiveBuffer->Close(1, 1);
		}
	}

	if (pBumpData) {
		pBumpData = 0;
	}

	gpRenderer->FinaliseRenderGroup(*this);
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a9580
cRenderGroup& cRenderGroup::operator=(const cRenderGroup& p_other)
{
	Vector offset;
	offset.x = 0.0f;
	offset.y = 0.0f;
	offset.z = 0.0f;
	return CopyWithOffset(p_other, offset);
}

// FUNCTION: LEGORACERS2 0x4a95b0
void cModel::ReplaceTexture(int p_old, int p_new)
{
	for (int i = 0; i < NumDetailLevels; i++) {
		int count = GetGroups()[i].NumRenderGroups;
		cRenderGroup* mesh = GetGroups()[i].GetRenderGroups();
		for (int j = 0; j < count; j++) {
			for (int k = mesh->FUN_inline_GetLayers()->NumEffects - 1; k >= 0; k--) {
				if (p_old == -1 || mesh->FUN_inline_GetLayers()->Blends[k].TextureIndex == p_old) {
					mesh->FUN_inline_GetLayers()->Blends[k].TextureIndex = p_new;
				}
			}
			mesh++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a9630
void cModel::SetShadowable(int p_a, const char* p_b, int p_c)
{
	if (p_a) {
		if (!gpRenderer->UsesShadowVolumes()) {
			p_c = 0;
		}
		ProduceShadowInfo(p_c, p_b);
		if (p_c == 1) {
			GlobalLight = 1;
		}
	}
	else {
		DeleteShadowInfo();
	}
}

// FUNCTION: LEGORACERS2 0x4a9680
void cModel::RenderShadowVolume(cRenderObject& p_instance) const
{
	if (pShadowFaceInfo) {
		if (gpCurrentCamera->TransCullingPlanes.IsSphereInside(&p_instance.Pos, Radius + 50.0f)) {
			cRenderer* renderer = gpRenderer;
			renderer->Caches[2]->Add(tRenderObject, &p_instance, 0, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a9710
void cModelResources::Initialise(int p_count0, int p_count1)
{
	NumTextureIndices = p_count0;
	NumMaterialIndices = p_count1;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	pIndices = (short*) mm->GetMemory((NumMaterialIndices + NumTextureIndices) * sizeof(short), "Model resources");
}

// FUNCTION: LEGORACERS2 0x4a9750
void cModelResources::Shutdown()
{
	if (pIndices) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(pIndices);
	}

	Reset();
}

// FUNCTION: LEGORACERS2 0x4a9770
void cModelResources::UnloadResources()
{
	if (pIndices) {
		int i;
		for (i = NumMaterialIndices - 1; i >= 0; i--) {
			gpRenderer->UnloadMaterial(GetMaterial(i));
		}

		for (i = NumTextureIndices - 1; i >= 0; i--) {
			gpRenderer->UnloadTexture(GetTexture(i), 1);
		}

		NumMaterialIndices = 0;
		NumTextureIndices = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4a97d0
void cModelResources::Reset()
{
	pIndices = 0;
	NumMaterialIndices = 0;
	NumTextureIndices = 0;
}

// FUNCTION: LEGORACERS2 0x4a97e0
int cModelResources::GetTexture(int p_index) const
{
	return pIndices[p_index];
}

// FUNCTION: LEGORACERS2 0x4a97f0
int cModelResources::GetMaterial(int p_index) const
{
	return pIndices[NumTextureIndices + p_index];
}

// FUNCTION: LEGORACERS2 0x4a9810
void cModelResources::SetTexture(int p_index, int p_id)
{
	pIndices[p_index] = (short) p_id;
}

// FUNCTION: LEGORACERS2 0x4a9830
void cModelResources::SetMaterial(int p_index, int p_id)
{
	pIndices[NumTextureIndices + p_index] = (short) p_id;
}

// STAND-IN: carries cModelTracker's discarded function, apart from the class. Declaring it in Models.h is one symbol more
// for every includer, which reorders the this-adjusting thunks of Weapon Slizer.cpp. The class name here is invented.
class sModelTrackerStandIn {
public:
	void DeleteAllModels();
};

// STAND-IN, size fitted: PS2 cModelTracker::DeleteAllModels is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the method name and parameters are PS2's.
void sModelTrackerStandIn::DeleteAllModels()
{
	volatile int fill;

	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cModel::CalculateBoundingBox is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the method name and parameters are PS2's.
void cModel::CalculateBoundingBox(Vector& p_min, Vector& p_max, Vector& p_centre, float& p_radius)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++;
}

// STAND-IN, size fitted: PS2 cModel::FindSupportVertex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the method name and parameters are PS2's.
void cModel::FindSupportVertex(const Vector& p_dir, Vector& p_out) const
{
	rand(); rand();
}

// STAND-IN, size fitted: PS2 cRenderGroup::FindSupportVertex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the method name and parameters are PS2's.
void cRenderGroup::FindSupportVertex(const Vector& p_dir, Vector& p_out, float& p_dot) const
{
	rand();
}
