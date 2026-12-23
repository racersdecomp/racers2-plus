#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Render Group Cache.h"

#include <math.h>

#include "Engine/Core/maths.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Limits.h" // PLUS
#include "Engine/Render/Render Object.h"
#include "Engine/Terrain/Terrain List.h"
#include "Engine/Render/Textures.h"
#include "Engine/Terrain/Water Courses.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Render/Particles.h" // cEffectRenderer (render links of type 4)
#include "Engine/Render/Camera.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Slot.h"

// The unit starts with the maths.h 2 pi initialiser (0x4bd5d0/0x4bd5e0, TWOPI at 0x67a3cc).

// FUNCTION: LEGORACERS2 0x4bd5f0
void cRenderCache::Initialise(int p_tableSize, int p_capacity, int p_shift, int p_selfFlushing)
{
	m_Capacity = p_capacity;
	m_TableSize = p_tableSize;
	m_Shift = p_shift;
	m_SelfFlushing = p_selfFlushing;
	m_pEntries = new cRenderLink[p_capacity];

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_ppOrder = (cRenderLink**) mm->GetMemory((m_TableSize + 1) * sizeof(cRenderLink*), "Render group cache order table") /* PORT */;
	mm = cMemorySystem::GetMemorySys();
	m_ppLookup = (cRenderLink**) mm->GetMemory((m_TableSize + 1) * sizeof(cRenderLink*), "Render group cache lookup table") /* PORT */;

	fmemclear(m_ppOrder, (m_TableSize + 1) * sizeof(cRenderLink*)); // PORT: was * 4
	fmemclear(m_ppLookup, (m_TableSize + 1) * sizeof(cRenderLink*));

	m_Count = 1;
	Clear();
}

// FUNCTION: LEGORACERS2 0x4bd6d0
void cRenderCache::Shutdown()
{
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppLookup);
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppOrder);
	delete m_pEntries;
}

// FUNCTION: LEGORACERS2 0x4bd710
void cRenderCache::Clear()
{
	if (m_Count > 0) {
		fmemclear(m_ppLookup, m_TableSize * sizeof(cRenderLink*)); // PORT: was * 4
		m_Count = 0;
		m_OrderCount = 0;
		m_ppOrder[0] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4bd770
void cSortedRenderCache::Add(eRenderType p_type, void* p_transform, void* p_data, int p_key)
{
	// PLUS: the original checks neither the place nor the count. What is out of range is not drawn, as the original draws nothing outside
	// the table either (it writes there).
	int index = p_key >> m_Shift;
	if (index < 0 || index >= m_TableSize) {
		if (index != m_TableSize) { // the farthest distances: the original has a place for them that it never draws
			Limits::Refused(Limits::eTable_Sorted);
		}
		return;
	}
	if (!Limits::Room(Limits::eTable_Sorted, m_Count, m_Capacity)) {
		return;
	}

	cRenderLink* entry = &m_pEntries[m_Count];
	m_Count++;
	cRenderLink** bucket = &m_ppLookup[index];
	entry->m_Type = p_type;
	entry->m_pNext = *bucket;
	entry->m_pData = p_data;
	entry->m_pTransform = p_transform;
	*bucket = entry;
}

// FUNCTION: LEGORACERS2 0x4bd7c0
void cGroupedRenderCache::Add(eRenderType p_type, void* p_transform, void* p_data, int p_key)
{
	if (m_Count >= m_Capacity) {
		// PORT: original bug: a list that fills up mid-frame is drawn without this reset (FlushCache does it). Lava, sea
		// and terrain set the world matrix themselves, so the last object's next groups were drawn at their position:
		// the volcano on Dino Island flickered.
		gpRenderer->pLastRenderObject = 0;
		Render();
	}

	cRenderLink* entry = &m_pEntries[m_Count];
	m_Count++;
	Limits::Used(Limits::eTable_Grouped, m_Count, m_Capacity); // PLUS
	// PLUS: original bug: the marker of Sandy Bay's bonus game comes with a distance for its key, up to ten times the table's size
	int index = p_key < -1 ? 0 : p_key >= m_TableSize - 1 ? m_TableSize - 1 : p_key + 1;
	cRenderLink*** bucket = (cRenderLink***) &m_ppLookup[index];
	cRenderLink** head = *bucket;
	if (head == 0) {
		head = &m_ppOrder[m_OrderCount];
		m_OrderCount++;
		head[1] = 0;
		*bucket = head;
	}

	entry->m_Type = p_type;
	entry->m_pNext = *head;
	entry->m_pData = p_data;
	entry->m_pTransform = p_transform;
	*head = entry;
}

// FUNCTION: LEGORACERS2 0x4bd830
void cShadowRenderCache::Add(eRenderType p_type, void* p_transform, void* p_data, int p_key)
{
	if (!Limits::Room(Limits::eTable_Shadows, m_Count, m_Capacity)) { // PLUS: the original does not check
		return;
	}

	cRenderLink* entry = &m_pEntries[m_Count];
	m_Count++;
	entry->m_Type = p_type;
	entry->m_pNext = m_ppOrder[0];
	entry->m_pData = p_data;
	entry->m_pTransform = p_transform;
	m_ppOrder[0] = entry;
}

// FUNCTION: LEGORACERS2 0x4bd870
void cSortedRenderCache::Render()
{
	cRenderLink** bucket = &m_ppLookup[m_TableSize - 1];
	if (m_Count > 0) {
		for (; bucket >= m_ppLookup; bucket--) {
			for (cRenderLink* entry = *bucket; entry; entry = entry->m_pNext) {
				gpRenderer->RenderLink(*entry);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bd8c0
void cGroupedRenderCache::Render()
{
	cRenderLink** head = m_ppOrder;
	if (m_Count > 0) {
		for (cRenderLink* entry = *head; entry; entry = *++head) {
			do {
				gpRenderer->RenderLink(*entry);
				entry = entry->m_pNext;
			} while (entry);
		}

		Clear();
	}
}

// Whether the instance's model has shadow data with a shadow mesh (cModel::pShadowFaceInfo, pNormals).
inline int HasShadowMesh(cModel* p_model)
{
	if (p_model->pShadowFaceInfo == 0) {
		return 0;
	}
	return p_model->pShadowFaceInfo->pNormals != 0;
}

// FUNCTION: LEGORACERS2 0x4bd900
void cShadowRenderCache::Render()
{
	cRenderLink** head = m_ppOrder;
	cRenderLink* entry;
	if (gpRenderer->DetailLevel >= 3 && m_Count > 0) {
		if (gpRenderer->UsesShadowVolumes() == 1) {
			while (*head) {
				entry = *head;
				do {
					cRenderObject* inst = (cRenderObject*) entry->m_pTransform;
					if (!HasShadowMesh(inst->pModel)) {
						gpRenderer->RenderShadowTexture(*inst);
					}

					entry = entry->m_pNext;
				} while (entry);
				head++;
			}

			gpRenderer->SetRenderPipeline(tShadowVolumeRendering);
			head = m_ppOrder;
			while (*head) {
				entry = *head;
				do {
					cRenderObject* inst = (cRenderObject*) entry->m_pTransform;
					cModel* model = inst->pModel;
					if (HasShadowMesh(model) == 1) {
						model->BuildShadowVolume(*inst);
					}

					entry = entry->m_pNext;
				} while (entry);
				head++;
			}

			gpRenderer->RenderShadow();
			gpRenderer->SetRenderPipeline(tUndoShadowVolumeRendering);
			return;
		}

		for (entry = *head; entry; entry = *++head) {
			do {
				gpRenderer->RenderShadowTexture(*(cRenderObject*) entry->m_pTransform);
				entry = entry->m_pNext;
			} while (entry);
		}
	}
}

// Selects the render pipeline: leaving the current one (0xe), then entering the new one
// unless it is the default (0). PS2: cPS2Renderer::SetRenderPipeline.
static inline void SetRenderPipeline(cRenderer* p_renderer, eRenderPipeline p_mode)
{
	if (p_renderer->LastRenderPipeState != p_mode) {
		p_renderer->LastRenderPipeState = p_mode;
		p_renderer->SetRenderPipeline(tUndoLastPipelineState);
		if (p_mode != 0) {
			p_renderer->SetRenderPipeline(p_mode);
		}
	}
}

// Draws one render group entry: the entry's type selects what its two pointers are (0: a mesh and
// its model instance; 1: an instance drawn as a whole; 2 / 3: renderer objects; 4 / 5: an object
// and an argument).
// FUNCTION: LEGORACERS2 0x4bda20
void cRenderer::RenderLink(cRenderLink& p_entry)
{
	cRenderObject* inst;
	cRenderGroup* mesh;
	cMaterial* material;
	eTransparencyType oldBlend;
	float oldOpacity;
	int savedMaterial;
	void* data; // the link's render data (PS2 cRenderLink::pRenderData)

	if (p_entry.m_Type == tRenderGroup) {
		inst = (cRenderObject*) p_entry.m_pTransform;
		mesh = (cRenderGroup*) p_entry.m_pData;
		mesh->SetNoClipping(~inst->Bit3);
		::SetRenderPipeline(this, tGenericRendering);

		if (pLastRenderObject != inst) {
			pLastRenderObject = inst;
			SetWorldMatrix(&inst->Rot, &inst->Pos);
			float radius = inst->pModel->Radius;
			SetupLights(&inst->Pos, radius, inst->pModel->GlobalLight, inst->Lights);
		}

		if (!inst->RenderProperties) {
			if (!inst->IsFading()) {
				ProcessAndRenderGeometry(*mesh);
				return;
			}

			int matIndex = mesh->GetMaterial();
			cMaterial* material = GetMaterial(matIndex);
			eTransparencyType oldBlend = material->m_TransparencyType;
			float oldOpacity = material->m_Transparency;
			material->m_TransparencyType = tAdditiveAlpha;
			float opacity = inst->Fade;
			if (oldBlend == tAdditiveAlpha) {
				opacity = 1.0f - (1.0f - oldOpacity) * (1.0f - opacity);
			}

			material->m_Transparency = opacity;
			ProcessAndRenderGeometry(*mesh);
			material->m_TransparencyType = oldBlend;
			material->m_Transparency = oldOpacity;
			return;
		}

		// savedLayers lives in its own block up to the material restore.
		{
			cTextureBlends savedLayers;
			if (inst->IsFading()) {
				material = GetMaterial(mesh->GetMaterial());
				oldBlend = material->m_TransparencyType;
				oldOpacity = material->m_Transparency;
				material->m_TransparencyType = tAdditiveAlpha;
				// Own if / else here (the else arm is one more block while c2 colours).
				float opacity;
				if (oldBlend == tAdditiveAlpha) {
					// FOLD-LATE: read the fade back through opacity (orig `fld [fade]; fsubr 1.0`, load shared by both arms)
					opacity = inst->Fade;
					opacity = 1.0f - (1.0f - oldOpacity) * (1.0f - opacity);
				}
				else {
					opacity = inst->Fade;
				}

				material->m_Transparency = opacity;
			}

			if (inst->OverrideType == 1) {
				ProcessAndRenderGeometry(*mesh);
			}

			int newMaterial = inst->MaterialIndex;
			if (newMaterial != -1) {
				savedMaterial = mesh->GetMaterial();
				mesh->SetMaterial(newMaterial);
			}

			if (inst->HasLayer()) {
				savedLayers = *mesh->GetTextureBlends();
				mesh->GetTextureBlends()->Reset(1);
				mesh->GetTextureBlends()->AddBlend(inst->TextureBlend);
				CreateRenderSetup(*mesh);
			}

			ProcessAndRenderGeometry(*mesh);
			if (inst->HasLayer()) {
				*mesh->GetTextureBlends() = savedLayers;
			}

			if (newMaterial != -1) {
				mesh->SetMaterial(savedMaterial);
			}
		}

		if (inst->IsFading()) {
			eTransparencyType& type = material->m_TransparencyType; // UNSURE-REF: reference local reproduces original order; author intent unverified
			type = oldBlend;
			material->m_Transparency = oldOpacity;
		}
	}
	else {
		switch (p_entry.m_Type) {
		case tRenderObject: {
			inst = (cRenderObject*) p_entry.m_pTransform;
			cModel* model = inst->pModel;
			float dist = inst->Dist;
			float radius = model->Radius;
			inst->ProjectedRadius = GetProjectedSize(radius, dist);
			::SetRenderPipeline(this, tGenericRendering);

			model->RenderDirectly(*inst);
			pLastRenderObject = inst;
			break;
		}
		case tParticle: {
			data = p_entry.m_pData;
			::SetRenderPipeline(this, tParticleRendering);

			pLastRenderObject = 0;
			RenderParticleSetup(*(cParticle*) data);
			break;
		}
		case tEffectRenderer: {
			data = p_entry.m_pData;
			::SetRenderPipeline(this, tGenericRendering);

			pLastRenderObject = 0;
			((cEffectRenderer*) data)->RenderDirectly(p_entry.m_pTransform);
			LastRenderPipeState = tGenericRendering;
			break;
		}
		case tPolygon: {
			data = p_entry.m_pData;
			::SetRenderPipeline(this, tPolygonRendering);

			pLastRenderObject = 0;
			RenderPolygon(*(cPolygon*) data);
			break;
		}
		case tGenericObject: {
			data = p_entry.m_pData;
			::SetRenderPipeline(this, tGenericRendering);

			pLastRenderObject = 0;
			((cObject*) data)->RenderDirectly(p_entry.m_pTransform);
			break;
		}
		}
	}
}

// Lighting value of a world position: the squared distance falloff of its camera depth.
// FUNCTION: LEGORACERS2 0x4bdf00
int cRenderer::GetZOrder(const Vector* p_pos)
{
	return GetZOrder(gpCurrentCamera->GetZOrder(p_pos));
}


// GLOBAL: LEGORACERS2 0x53638c
const float g_zOrderCurveScale = 1.8189894e-12f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x536390
const float g_zOrderRange = 8192.0f; // largest render z order. UNSURE-NAME

// FUNCTION: LEGORACERS2 0x4bdf30
int cRenderer::GetZOrder(float p_dist)
{
	if (*(unsigned int*) &p_dist & 0x80000000) {
		return 0;
	}

	float diff = g_zOrderRange - p_dist;
	float square = diff * diff;
	float quad = square * square;
	p_dist = g_zOrderRange - quad * g_zOrderCurveScale;
	return FloatToInt(p_dist);
}

// Triangle strip over a p_width x p_height grid of vertices, two rows per pass, with a repeated
// index at each turn.
// FUNCTION: LEGORACERS2 0x4bdf80
void cPrimitiveBuffer::SetRectangleStripIndices(int p_width, int p_height)
{
	int width = p_width;
	int rows = p_height - 1;
	unsigned short* out = m_pVertexIndices;
	unsigned short upper = 0;
	unsigned short lower = width;
	int total = (width * 2 + 1) * rows;
	if (m_pCurrentIndices - out < total) {
		m_pCurrentIndices = out + total;
	}

	int i;
	for (int pass = rows >> 1; pass > 0; pass--) {
		for (i = width; i > 0; i--) {
			*out++ = upper++;
			*out++ = lower++;
		}

		*out = out[-1];
		out++;
		unsigned short lowerBack = lower - 1;
		unsigned short nextBack = width + lowerBack;
		for (i = width; i > 0; i--) {
			*out++ = lowerBack--;
			*out++ = nextBack--;
		}

		*out = out[-1];
		out++;
		upper = nextBack + 1;
		lower = width + upper;
	}
}

// FUNCTION: LEGORACERS2 0x4be020
void cPrimitiveBuffer::AddIndicesFromFile(cFile& p_file, int p_count)
{
	p_file.Read(m_pCurrentIndices, p_count * 2, 1);
	m_pCurrentIndices += p_count;
}

// Create a material from compact parameters (see cMaterialProps::Convert); returns its id.
// FUNCTION: LEGORACERS2 0x4be050
int cRenderer::LoadMaterial(const cShadeProps& p_params, int p_shared)
{
	cMaterialProps desc;
	desc.Convert(p_params);
	return LoadMaterial(desc, p_shared);
}

// PS2 has both constructors in Renderer.cpp.
inline cMaterial::cMaterial()
{
	InUse = 0;
	ReferenceCount = 0;
}

inline cTextureBind::cTextureBind()
{
	m_pObject = 0;
	m_Refs = 0;
}

inline void cSimpleList::Initialise(int p_maxElements)
{
	m_capacity = p_maxElements;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_data = (char*) mm->GetMemory(m_elemSize * m_capacity, "Elements in a cSimpleList");
}

// Allocates the storage of one of the renderer's lists. UNSURE-FORM: the original had inline calls here; which helper is not
// known.
static inline void* AllocateList(int p_size, char* p_tag)
{
	return cMemorySystem::GetMemorySys()->GetMemory(p_size, p_tag);
}

// Initialises the renderer's lists: c_materials materials, c_textures + 0x20 texture entries, 0x20 animated
// sequences, the three render group caches (the objects at +4, +0x2c and +0x54) and the list of
// objects. Returns what the implementation's first virtual returns.
// FUNCTION: LEGORACERS2 0x4be0a0
int cRenderer::InitialiseGeneric()
{
	DetailLevel = 8;
	QualityLevel = 8;
	CompressionLevel = 3;

	pMaterials = new cMaterial[c_materials];

	pBaseTextures = new cTextureBind[c_textures + 0x20];

	pMultiFrameTextures = new cMultiFrameTexture[0x20];

	pAnimatedTextures = (cTextureBind**) AllocateList(0x20 * sizeof(cTextureBind*), "Animated textures");
	pAnimatedMaterials = (cMaterial**) AllocateList(0x20 * sizeof(cMaterial*), "Animated materials");
	pMaterialAnimators = (sMaterialHook*) AllocateList(0x20 * sizeof(sMaterialHook), "Material animators"); // PORT: the three were sizes in bytes
	NumMaterialAnimators = 0;
	NumAnimatedMaterials = 0;
	NumAnimatedTextures = 0;
	NumBaseTextures = 0;

	SortedCache.Initialise(0x800, 3000, 2, 0);
	GroupedCache.Initialise(c_textures + 1, 0x200, 0, 1);
	ShadowCache.Initialise(2, 0x100, 0, 0);
	Caches[0] = &SortedCache;
	Caches[1] = &GroupedCache;
	Caches[2] = &ShadowCache;
	DelayedTextureLoading = 0;
	DefaultSkyBox = 0;
	fmemclear(pHashTable, sizeof(pHashTable));

	pShadowTerrains = new cTerrainList;
	pShadowTerrains->Initialise(0x10);
	NumProjectedShadows = 0;
	pShadowRenderGroup = 0;
	return Init();
}

// 0x4be2f0 / 0x4be320: the inline constructors of cBaseTexture and cMaterialProps (Renderer.h), emitted after their
// first user above.

// Releases every texture and material and frees the lists made by InitialiseGeneric.
// FUNCTION: LEGORACERS2 0x4be330
void cRenderer::ShutdownGeneric()
{
	cMemorySystem* mm;
	int i;

	for (i = 0; i < c_textures; i++) {
		if (GetTexture(i)->m_inUse != 0) {
			if (GetTextureBind(i, 1) != 0) {
				UnloadTexture(i, 1);
			}
			else {
				GetTexture(i)->Remove();
				cBaseTexture* tex = GetTexture(i);
				tex->m_inUse = 0;
			}
		}
	}

	for (i = 0; i < c_materials; i++) {
		if (GetMaterial(i)->InUse != 0) {
			UnloadMaterial(i);
		}
	}

	Shutdown();

	delete pShadowTerrains;

	ShadowCache.Shutdown();
	GroupedCache.Shutdown();
	SortedCache.Shutdown();
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(pMaterialAnimators);
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(pAnimatedMaterials);
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(pAnimatedTextures);
	operator delete(pMultiFrameTextures);
	operator delete(pBaseTextures);
	operator delete(pMaterials);
}

// Hue (0 - 359), saturation and value (0 - 0x3ff) to a colour dword (b, g, r, a in memory order),
// in 10 bit fixed point.
// FUNCTION: LEGORACERS2 0x4be460
cBGRA cRenderer::ConvertHSVToBGR(int p_hue, int p_saturation, int p_value)
{
	int sector = (p_hue / 60) * 0x400;
	int fraction = (p_hue * 0x400) / 60 - (p_hue / 60) * 0x400;
	int p = ((0x400 - p_saturation) * p_value) / 0x400;
	int q = (0x400 - (fraction * p_saturation) / 0x400) * p_value / 0x400;
	int t = (0x400 - ((0x400 - fraction) * p_saturation) / 0x400) * p_value / 0x400;
	int r;
	int g;
	int b;

	switch (sector) {
	case 0:
		r = p_value;
		g = t;
		b = p;
		break;
	case 0x400:
		r = q;
		g = p_value;
		b = p;
		break;
	case 0x800:
		r = p;
		g = p_value;
		b = t;
		break;
	case 0xc00:
		r = p;
		g = q;
		b = p_value;
		break;
	case 0x1000:
		r = t;
		g = p;
		b = p_value;
		break;
	case 0x1400:
		r = p_value;
		g = p;
		b = q;
		break;
	}

	// No default: for a hue of 360 or more the original reads r, g and b from their (never written) home slot,
	// which is the saturation argument's: the colour local shares that dead parameter slot.
	cBGRA colour;
	colour.Red = (unsigned char) (r >> 2);
	colour.Green = (unsigned char) (g >> 2);
	colour.Blue = (unsigned char) (b >> 2);
	colour.Alpha = 0xff;
	return colour;
}

// Appends an object to the renderer's list.
// FUNCTION: LEGORACERS2 0x4be5b0
void cRenderer::AddTerrainToShadowList(cTerrain2* p_object)
{
	cTerrainList* list = pShadowTerrains;
	if (!Limits::Room(Limits::eTable_ShadowGrounds, list->m_count, list->m_capacity)) { // PLUS: the original does not check
		return;
	}

	char* slot = list->m_data + list->m_elemSize * list->m_count;
	list->m_count++;
	*(cTerrain2**) slot = p_object;
}

// Removes an object from the renderer's list, shifting the rest down.
// FUNCTION: LEGORACERS2 0x4be5e0
void cRenderer::RemoveTerrainFromShadowList(cTerrain2* p_object)
{
	for (int i = 0; i < pShadowTerrains->m_count; i++) {
		cTerrainList* list = pShadowTerrains;
		if (*(cTerrain2**) (list->m_elemSize * i + list->m_data) == p_object) {
			list->m_count--;
			if (i < list->m_count) {
				char* dst = list->m_data;
				int size = list->m_elemSize;
				int bytes = (list->m_count - i) * size;
				dst += size * i;
				char* src = dst + size;
				if (bytes > 0) {
					do {
						*dst = *src;
						dst++;
						src++;
						bytes--;
					} while (bytes != 0);
				}
			}
			return;
		}
	}
}

// A colour value of the material description, built as a temporary and copied as one block.

// Makes the shadow quad on first use (a reference count): a translucent material, the shadow
// texture and a one-quad mesh.
// FUNCTION: LEGORACERS2 0x4be650
void cRenderer::InitialiseProjectedShadows()
{
	cMaterialProps desc;
	if (NumProjectedShadows == 0) {
		desc.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Emissive = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Power = 0.0f;
		desc.m_Transparency = 0.5f;
		desc.m_TransparencyType = tSubtractiveColour;
		ShadowMaterialIndex = LoadMaterial(desc, 0);
		ShadowTextureIndex = LoadTexture("game data\\common\\effects\\shadow\\shadow.tga", tMapTypeBase, -1, 1, 1);

		pShadowRenderGroup = new cRenderGroup;
		pShadowRenderGroup->SetVertices(CreateVertexBuffer(0xd, 0x400, 1, 1));
		pShadowRenderGroup->SetIndices(CreatePrimitiveBuffer(tTriangleListPrimitive, 0x1686));
		pShadowRenderGroup->SetEffectFlag(0x40); // mesh flag 0x40 (not the hidden bit)
		pShadowRenderGroup->SetMaterial(ShadowMaterialIndex);
		pShadowRenderGroup->GetTextureBlends()->Reset(1);
		pShadowRenderGroup->GetTextureBlends()->AddLayer(0, ShadowTextureIndex, 0, 0);

		FinaliseRenderGroup(*pShadowRenderGroup);
	}
	NumProjectedShadows++;
}

// Drops a reference to the shadow quad; the last one frees it.
// FUNCTION: LEGORACERS2 0x4be860
void cRenderer::ShutdownProjectedShadows()
{
	if (NumProjectedShadows != 0 && --NumProjectedShadows == 0) {
		cRenderGroup* mesh = pShadowRenderGroup;
		if (mesh != 0) {
			delete mesh;
			pShadowRenderGroup = 0;
		}

		gpRenderer->UnloadTexture(ShadowTextureIndex, 1);
		gpRenderer->UnloadMaterial(ShadowMaterialIndex);
	}
}

// Builds a sphere of p_radius with p_count * 2 segments around and p_count & ~1 rings, as one
// indexed triangle strip: positions, normals and texture coordinates (v scaled by p_vscale).
// FUNCTION: LEGORACERS2 0x4be8d0
void cRenderer::MakeSphere(cRenderGroup*& p_out, int p_material, int p_texture, int p_count, float p_radius, float p_vscale)
{
	int segments = p_count * 2;
	int rings = p_count & 0xfffffffe;
	int indexCount = (segments * 2 + 3) * rings;
	int rowVertices = segments + 1;
	int vertexCount = (rings + 1) * rowVertices;

	p_out = new cRenderGroup;
	(p_out)->SetMaterial(p_material);
	(p_out)->SetNumPrims(indexCount - 3);
	(p_out)->SetNumVertices(vertexCount);
	(p_out)->SetVertices(gpRenderer->CreateVertexBuffer(0xb, vertexCount, 1, 0));
	(p_out)->SetIndices(gpRenderer->CreatePrimitiveBuffer(tTriangleStripPrimitive, indexCount));
	(p_out)->GetTextureBlends()->Reset(1);
	(p_out)->GetTextureBlends()->AddLayer(0, p_texture, 0, 3);

	int i;
	cVertexBuffer* vertices = (p_out)->GetVertices();
	if (vertices->Open(0, vertexCount, 1, 0) == 1) {
		float fsegments = (float) segments;
		float azimuthStep = (g_pi + g_pi) / fsegments;
		float frings = (float) rings;
		float ringStep = g_pi / frings;
		vertices->SetVertex(0);
		for (int ring = 0; ring <= rings; ring++) {
			float angle = (float) ring * ringStep;
			float ringRadius = sinf(angle) * p_radius;
			for (int segment = 0; segment <= segments; segment++) {
				Vector normal;
				cTextureUV uv;
				float j = (float) segment;
				normal.x = sinf(j * azimuthStep) * ringRadius;
				normal.y = -(cosf(angle) * p_radius);
				normal.z = -(cosf(j * azimuthStep) * ringRadius);
				vertices->SetVector(normal);
				normal.Normalise();
				vertices->SetNormal(normal);
				uv.U = (j / fsegments) * p_vscale;
				uv.V = (float) ring / frings;
				vertices->SetTextureCoord(0, uv);
				vertices->SetNextVertex();
			}
		}

		cPrimitiveBuffer* indices = (p_out)->GetIndices();
		if (indices->Open(0, indexCount, 1) == 1) {
			unsigned short* tempIndices = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(indexCount * 2, "Temp indices");
			unsigned short* out = tempIndices;
			unsigned short upper = 0;
			unsigned short lower = segments + 1;
			for (int pass = 0; pass < rings >> 1; pass++) {
				for (i = rowVertices; i > 0; i--) {
					*out++ = upper++;
					*out++ = lower++;
				}

				*out = out[-1];
				out++;
				unsigned short lowerBack = lower - 1;
				unsigned short nextBack = segments + 1 + lowerBack;
				for (i = rowVertices; i > 0; i--) {
					*out++ = lowerBack--;
					*out++ = nextBack--;
				}

				*out = out[-1];
				out++;
				upper = nextBack + 1;
				lower = segments + 1 + upper;
			}

			indices->AddIndices(tempIndices, indexCount);
			cMemorySystem::GetMemorySys()->FreeMemory(tempIndices);
			vertices->Close(1);
			indices->Close(1, 1);
		}
	}

	gpRenderer->FinaliseRenderGroup(*p_out);
}

// The original unit ends with this cRenderer member (0x4bec30, before lightdata at 0x4becd0; PS2 cRenderer::SetOptions).

// FUNCTION: LEGORACERS2 0x4bec30
void cRenderer::SetOptions(int p_level, int p_b, int p_c)
{
	DetailLevel = p_level;
	QualityLevel = p_b;
	CompressionLevel = p_c;
	cRenderObject::ChangeDetailLevel(p_level);
	int level = DetailLevel;
	if (level <= 2) {
		cModel::MipScreenSize = 2147483648.0f;
		cModel::NoMipping = 1;
	}
	else {
		cModel::MipScreenSize = 0.2f;
		if (level > 8) {
			cModel::MipScreenSize = 0.0f;
		}

		cModel::NoMipping = 0;
	}

	SetVideoRAMScheme(GetVideoRAMScheme());
}

// STAND-IN, size fitted: PS2 cRenderGroup::Setup is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cRenderGroup::Setup(int p_a, int p_b, unsigned short* p_indices, int p_count, cVertexBuffer* p_buffer)
{
	volatile int fill;

	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cPrimitiveBuffer::SetSquareStripIndices is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cPrimitiveBuffer::SetSquareStripIndices(int p_count)
{
	rand(); rand();
}
