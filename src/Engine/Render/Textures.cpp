#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Textures.h"
#include "Engine/Core/maths.h"

#include "Engine/Core/File Support.h"
#include "Game Code/Load World.h"
#include "Engine/Physics/Atom Physics.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Slot.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Core/Misc.h"
#include "platform/Replay.h" // PLUS

#include <stdlib.h>
#include <string.h>
#include "Engine/Render/Limits.h" // PLUS

// The mip file extension: a const array of this unit (.rdata, after its maths constants), read by all
// four users below. The pooled ".MIP" literal belongs to TGA Reader.cpp.
// GLOBAL: LEGORACERS2 0x5363c0
extern const char MIPExtention[] = ".MIP";

// STAND-IN: 0x4c, read by nothing; the code that did was discarded. UNSURE-NAME, UNSURE-TYPE
// GLOBAL: LEGORACERS2 0x5363c8
extern const int g_unusedTextureConstant = 0x4c;

// FUNCTION: LEGORACERS2 0x4bf920
int cTexture::LoadNormalMapMIPFile(char* p_name, cTGABitmap* p_image)
{
	char name[0x88];
	int len = strlen(p_name);
	fmemcpy(name, p_name, len + 1);
	char* suffix = name + len - 4;
	strcpy(suffix, "_NM");
	strcat(suffix, MIPExtention);
	if (p_image->LoadFile(name, 0) == 0) {
		if (p_image->LoadFile(p_name, 0) == 0) {
			return 0;
		}
		strcpy(suffix, "_NM.TGA");
		gpRenderer->CreateNormalMap(name, p_image);
		p_image->ReleaseBitmap();
		return LoadMIPFile(name, *p_image);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bfa60
int cTexture::LoadMIPFile(const char* p_name, cTGABitmap& p_image)
{
	char name[0x84];
	int len = strlen(p_name);
	fmemcpy(name, p_name, len + 1);
	strcpy(name + len - 4, MIPExtention);
	if (p_image.LoadFile(name, 0) == 0) {
		if (p_image.LoadFile(p_name, 0) == 0) {
			return 0;
		}
		gpRenderer->CreateMipMaps(p_name, MIPExtention, &p_image);
		p_image.ReleaseBitmap();
		if (p_image.LoadFile(name, 0) == 0) {
			return 0;
		}
	}
	return 1;
}

// p_index and p_flags are not used.
// FUNCTION: LEGORACERS2 0x4bfb50
cBaseTexture* cRenderer::CreateTGATexture(const char* p_name, eMapType p_type, int p_index, int p_mode, int p_flags, int p_load)
{
	int i;
	cTexture* item;
	int hash = cBaseTexture::ComputeHash(p_name);
	cTGABitmap image;
	if (*p_name == 0) {
		p_mode = 0;
	}
	else if (p_mode == 1) {
		if (pHashTable[hash] != 0 && ((cTexture*) pHashTable[hash])->IsTextureTheSame(p_name, hash, p_type) != 0) {
			return pHashTable[hash];
		}
		for (i = 0; i < c_textures; i++) {
			if (GetTexture(i)->IsTextureTheSame(p_name, hash, p_type) != 0) {
				return GetTexture(i);
			}
		}
	}
	for (i = 0; i < c_textures; i++) {
		// The flag test goes through its own local and the slot is fetched again for the item.
		cTexture* slot = GetTexture(i);
		if (slot->m_inUse == 0) {
			item = GetTexture(i);
			item->m_inUse = 1;
			Limits::Used(Limits::eTable_Textures, i + 1, c_textures); // PLUS
			item->m_delayed = 1;
			item->Initialise(p_name, p_type, p_mode);
			item->m_Id = i;
			if (p_load == 0 || item->Load() != 0) {
				pHashTable[hash] = item;
				return item;
			}
			item->m_inUse = 0;
			return 0;
		}
	}
	Limits::Refused(Limits::eTable_Textures); // PLUS
	// PLUS: without a place a picture is a white square, the last ones loaded first: the ring's EXIT
	if (Replay::Active()) {
		Replay::Fail("no texture slot is free");
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4bfce0
void cTexture::Initialise(const char* p_name, eMapType p_type, int p_flag)
{
	unsigned char hash;
	Shared = (char) p_flag;
	strcpy(m_Name, p_name);
	DefaultSkybox = 0;
	MapType = p_type;
	AlphaMapType = 0;
	hash = cBaseTexture::ComputeHash(m_Name);
	m_nameHash = hash;
}

// FUNCTION: LEGORACERS2 0x4bfd70
int cTexture::Load()
{
	// 0x54a50c (PS2 pSuffixes$, Textures.cpp): the sky box face file name endings
	static char* pSuffixes[6] = {"_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA"};

	m_delayed = 0;
	if (m_Name[0] != 0) {
		int len = strlen(m_Name);
		cTGABitmap image;
		if (MapType == tMapTypeReflect) {
			int i;
			for (i = len; i >= 0 && m_Name[i] != '\\'; i--) {
			}
			DefaultSkybox = (char) (strcmp(m_Name + i + 1, "DEFAULT SKY BOX.TGA") == 0);
		}
		if (MapType == tMapTypeReflect && gpRenderer->AreCubeTexturesAvailable() == 1) {
			char name[0x84];
			fmemcpy(name, m_Name, len + 1);
			int face;
			for (face = 0; face < 6; face++) {
				strcpy(name + len - 4, pSuffixes[face]);
				if (LoadMIPFile(name, image) != 1) {
					return 0;
				}
				gpRenderer->UploadCubeTexture(m_Id, image, name, face);
				image.ReleaseBitmap();
			}
		}
		else {
			int result;
			// DUP-TAIL: the check / upload / release tail is written in both arms
			if (MapType == tMapTypeBump) {
				result = LoadNormalMapMIPFile(m_Name, &image);
				if (result != 1) {
					return 0;
				}
				gpRenderer->UploadTexture(m_Id, image, MapType, m_Name);
				image.ReleaseBitmap();
			}
			else {
				result = LoadMIPFile(m_Name, image);
				if (result == 1) {
					gpRenderer->UploadTexture(m_Id, image, MapType, m_Name);
					image.ReleaseBitmap();
				}
				else {
					return 0;
				}
			}
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bffb0
int cBaseTexture::ComputeHash(const char* p_str)
{
	int sum = 0;
	char ch = *p_str;
	while (ch != 0) {
		sum += ch;
		ch = *++p_str;
	}
	return sum & 0xff;
}

// FUNCTION: LEGORACERS2 0x4bffd0
int cTexture::IsTextureTheSame(const char* p_name, unsigned int p_hash, eMapType p_type)
{
	if (m_inUse != 0 && Shared != 0 && m_nameHash == p_hash) {
		if (strcmp(m_Name, p_name) == 0 && MapType == p_type) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4c0050
void cTexture::Remove()
{
	gpRenderer->RemoveTexture(m_Id);
}

// FUNCTION: LEGORACERS2 0x4c0070 FOLDED
int cMultiFrameTexture::Initialise(const char* p_name)
{
	strcpy(m_Name, p_name);
	m_Id = gpRenderer->LoadTexture("", tMapTypeBase, 0, 0, 0);
	return 1;
}

// The base implementation of the pure Initialise: the same body as cMultiFrameTexture's, so the link folds the two
// into 0x4c0070 (ICF). cDisplay::CreateAVIVideoFile (0x4ea460) calls it on a movie slot, whose own vtable slot 0 is
// _purecall (0x5356f0).
int cBaseTexture::Initialise(const char* p_name)
{
	strcpy(m_Name, p_name);
	m_Id = gpRenderer->LoadTexture("", tMapTypeBase, 0, 0, 0);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4c00c0
int cMultiFrameTexture::Load()
{
	char path[0x80];
	char digits[0xc];
	char* lineEnd;
	char* end;
	char* name;
	char* ext;
	char* cursor;
	char* buf;
	char* line;
	float scale;
	int i;

	cFile file(m_Name, tFileRead, 0);
	cMemorySystem* memory = cMemorySystem::GetMemorySys();
	buf = (char*) memory->GetMemoryHigh(file.Size() + 1, "Temporary IFL file"); // PORT: + 1, the last line's end is written
	end = buf + file.Size();
	*end = 0;
	cursor = buf;
	m_delayed = 0;
	name = path;
	Time = 0;
	NumFrames = 0;
	file.Read(buf, file.Size(), 1);
	file.CloseFile();
	strcpy(path, m_Name);
	for (i = strlen(m_Name) - 1; i > 0; i--) {
		if (path[i] == '\\') {
			name = path + i + 1;
			break;
		}
	}

	if (buf < end) {
		do {
			line = cursor;
			while (*cursor >= ' ' && cursor < end) {
				cursor++;
			}
			lineEnd = cursor;
			if (cursor > line && *line != ';') {
				*cursor = 0;
				StrToUpper(line); // PORT: strupr
				ext = strstr(line, ".TGA");
				if (ext != 0) {
					ext[4] = 0;
					strcpy(name, line);
					TextureIndices[NumFrames] = gpRenderer->LoadTexture(path, tMapTypeBase, -1, 1, 1);
					char* digit = digits;
					for (cursor = ext + 5; cursor < lineEnd; cursor++) {
						if (*cursor >= '0' && *cursor <= '9') {
							*digit++ = *cursor;
						}
						if (digit >= digits + 9) {
							break;
						}
					}
					*digit = 0;
					Intervals[NumFrames] = strlen(digits) != 0 ? atoi(digits) : 1;
					NumFrames++;
				}
			}
			while (*cursor < ' ') {
				if (cursor >= end) {
					goto done;
				}
				cursor++;
			}
		} while (cursor < end);
	}
done:
	cMemorySystem::GetMemorySys()->FreeMemory(buf);
	if (NumFrames > 0) {
		scale = (float) (int) cAtomPhysics::PhysicsFPS * (1.0f / 30.0f); // PORT: times the reciprocal, as VC6 compiled the division
		scale *= cAtomPhysics::PhysicsDeltaMS;
		gpRenderer->SetupTextureRedirection(m_Id, TextureIndices[0]);
		for (i = 1; i < NumFrames; i++) {
			Intervals[i] += Intervals[i - 1];
		}
		for (i = 0; i < NumFrames; i++) {
			Intervals[i] = FloatToInt((float) Intervals[i] * scale);
		}
		TimeFrames = Intervals[NumFrames - 1];
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4c03c0
void cMultiFrameTexture::Update()
{
	int i;
	unsigned int time;
	if (0 < NumFrames) {
		time = Time % TimeFrames;
		Time += FloatToInt(cAtomPhysics::PhysicsDeltaMS);
		i = 0;
		if (0 < NumFrames) {
			short* end = Intervals;
			do {
				if (!((short) time < *end)) {
					i++;
					end++;
				} else {
					gpRenderer->SetupTextureRedirection(m_Id, TextureIndices[i]);
					return;
				}
			} while (i < NumFrames);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c0450
void cMultiFrameTexture::Remove()
{
	int i;
	short* frame;
	gpRenderer->UnloadTexture(m_Id, 0);
	i = 0;
	if (0 < NumFrames) {
		frame = TextureIndices;
		do {
			gpRenderer->UnloadTexture(*frame, 1);
			i++;
			frame++;
		} while (i < NumFrames);
	}
}

// FUNCTION: LEGORACERS2 0x4c04a0
void cMultiFrameTexture::SetAnimationFrame(unsigned int p_pos)
{
	gpRenderer->SetupTextureRedirection(m_Id, TextureIndices[(NumFrames * (int) (p_pos & 0xffff)) >> 16]);
}

// FUNCTION: LEGORACERS2 0x4c04e0
void cMaterialProps::SetAnimName(char* p_name)
{
	strcpy(m_AnimName, p_name);
}

// FUNCTION: LEGORACERS2 0x4c0510
void cMaterial::Allocate(const cMaterialProps* p_desc, unsigned char p_shared)
{
	InUse = 1;
	ReferenceCount = 0;
	m_Diffuse = p_desc->m_Diffuse;
	m_Ambient = p_desc->m_Ambient;
	m_Specular = p_desc->m_Specular;
	m_Emissive = p_desc->m_Emissive;
	m_Power = p_desc->m_Power;
	m_Transparency = p_desc->m_Transparency;
	m_TransparencyType = p_desc->m_TransparencyType;
	strcpy(m_AnimName, p_desc->m_AnimName);
	m_pCallback = 0;
	Shared = p_shared;
}

// FUNCTION: LEGORACERS2 0x4c05e0
int cMaterial::IsMaterialTheSame(const cMaterialProps* p_desc)
{
	if (InUse == 0 || Shared == 0) {
		return 0;
	}
	if (FindDifference(p_desc) != 0) {
		return 0;
	}
	return strcmp(m_AnimName, p_desc->m_AnimName) == 0;
}

// FUNCTION: LEGORACERS2 0x4c0670
int cMaterial::SetUpdateCallback(tMaterialCallback p_callback)
{
	if (m_AnimName[0] == 0) {
		return 0;
	}
	if (m_pCallback != 0) {
		return 0;
	}
	m_pCallback = p_callback;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4c06a0
int cMaterial::RemoveUpdateCallback(tMaterialCallback p_callback)
{
	if (m_AnimName[0] == 0) {
		return 0;
	}
	if (m_pCallback != p_callback) {
		return 0;
	}
	m_pCallback = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4c06d0
cMaterial* cRenderer::GetMaterial(int p_id)
{
	return pMaterials + p_id;
}

// FUNCTION: LEGORACERS2 0x4c06f0
cMaterial* cRenderer::GetMaterial(unsigned char* p_name)
{
	int i = 0;
	char* name = pMaterials->m_AnimName;
	intptr_t inUse = &pMaterials->InUse - pMaterials->m_AnimName; // PORT: was 0xc, and the stride 0x5c
	for (; i < c_materials; i++, name += sizeof(cMaterial)) {
		if (name[inUse] != 0) {
			if (strcmp(name, (char*) p_name) == 0) {
				goto found;
			}
		}
	}
	return 0;
found:
	return (cMaterial*) ((intptr_t) pMaterials + i * (int) sizeof(cMaterial)); // PORT: was 0x5c
}

// Returns the id of the new (or, with p_shared == 1, an identical shared) material; 0 when all
// c_materials slots are in use.

// FUNCTION: LEGORACERS2 0x4c0770
int cRenderer::LoadMaterial(const cMaterialProps& p_desc, int p_shared)
{
	int i;
	int j;
	if (p_shared == 1) {
		for (i = 0; i < c_materials; i++) {
			if (pMaterials[i].IsMaterialTheSame(&p_desc) != 0) {
				pMaterials[i].AddRef();
				return i;
			}
		}
	}
	for (i = 0; i < c_materials; i++) {
		if (pMaterials[i].InUse == 0) {
			pMaterials[i].Allocate(&p_desc, p_shared);
			Limits::Used(Limits::eTable_Materials, i + 1, c_materials); // PLUS
			pMaterials[i].AddRef();
			if (p_desc.m_AnimName[0] != 0) {
				if (Limits::Room(Limits::eTable_AnimatedMaterials, NumAnimatedMaterials, 0x20)) { // PLUS: the original does not check
					pAnimatedMaterials[NumAnimatedMaterials] = &pMaterials[i];
					NumAnimatedMaterials++;
				}
				for (j = 0; j < NumMaterialAnimators; j++) {
					if (strcmp(pMaterialAnimators[j].m_Name, pMaterials[i].m_AnimName) == 0) {
						pMaterials[i].SetUpdateCallback(pMaterialAnimators[j].m_Callback);
						cMaterial* material = &pMaterials[i];
						if (material->m_pCallback != 0) {
							material->m_pCallback(material, tMaterialCallbackCreate);
						}
						break;
					}
				}
			}
			return i;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4c0910
void cRenderer::UpdateResources()
{
	int i = 0;
	if (0 < NumAnimatedTextures) {
		do {
			pAnimatedTextures[i]->m_pObject->Update();
			i++;
		} while (i < NumAnimatedTextures);
	}
	i = 0;
	if (0 < NumAnimatedMaterials) {
		do {
			cMaterial* material = pAnimatedMaterials[i];
			if (material->m_pCallback != 0) {
				material->m_pCallback(material, tMaterialCallbackPreUpdate);
			}
			i++;
		} while (i < NumAnimatedMaterials);
	}
	i = 0;
	if (0 < NumAnimatedMaterials) {
		do {
			cMaterial* material = pAnimatedMaterials[i];
			if (material->m_pCallback != 0) {
				material->m_pCallback(material, tMaterialCallbackUpdate);
			}
			i++;
		} while (i < NumAnimatedMaterials);
	}
}

// FUNCTION: LEGORACERS2 0x4c09a0
cBaseTexture* cRenderer::CreateMultiFrameTexture(const char* p_name, int p_load)
{
	cMultiFrameTexture* list = pMultiFrameTextures;
	int i;
	for (i = 0; i < 0x20; i++) {
		if (list[i].m_inUse != 0 && strcmp(p_name, list[i].m_Name) == 0) {
			return &list[i];
		}
	}
	for (i = 0; i < 0x20; i++) {
		if (list[i].m_inUse == 0) {
			cMultiFrameTexture* sequence = &list[i];
			sequence->m_inUse = 1;
			sequence->m_delayed = 1;
			sequence->Initialise((char*) p_name);
			if (p_load != 0) {
				sequence->Load();
			}
			return sequence;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4c0a60
int cRenderer::GetTextureIndex(cBaseTexture* p_object, short p_flags)
{
	cTextureBind* entry;
	if (p_object == 0) {
		return -1;
	}
	entry = GetTextureBind(p_object);
	if (entry == 0) {
		entry = &pBaseTextures[NumBaseTextures];
		NumBaseTextures++;
		entry->m_pObject = p_object;
		entry->m_Refs = 0;
		entry->m_Flags = p_flags;
		if (p_object->IsAnimated() != 0) {
			if (Limits::Room(Limits::eTable_AnimatedTextures, NumAnimatedTextures, 0x20)) { // PLUS: the original does not check
				pAnimatedTextures[NumAnimatedTextures] = entry;
				NumAnimatedTextures++;
			}
		}
	}
	entry->m_Refs++;
	return p_object->m_Id;
}

// FUNCTION: LEGORACERS2 0x4c0ae0
cTextureBind* cRenderer::GetTextureBind(int p_id, int p_flags)
{
	int i = 0;
	int count = NumBaseTextures;
	if (0 < count) {
		cTextureBind* entry = pBaseTextures;
		for (; i < count; i++, entry++) {
			if (!(entry->m_pObject->m_Id != p_id || entry->m_Flags != p_flags)) {
				goto found;
			}
		}
	}
	return 0;
found:
	return &pBaseTextures[i];
}

// FUNCTION: LEGORACERS2 0x4c0b30
cTextureBind* cRenderer::GetTextureBind(cBaseTexture* p_object)
{
	int i = 0;
	int count = NumBaseTextures;
	if (0 < count) {
		cTextureBind* entry = pBaseTextures;
		for (; i < count; i++, entry++) {
			if (!(entry->m_pObject != p_object || entry->m_Flags == 0)) {
				goto found;
			}
		}
	}
	return 0;
found:
	return &pBaseTextures[i];
}

// Load (or share) a texture and return its id, -1 on failure. p_a: type (passed to DoesMapTypeUseAlphaChannel,
// stored in the slot), p_b: slot used directly when DoesMapTypeUseAlphaChannel(p_a) == 1, p_c: 1 = share an already
// loaded texture of the same name and type, p_d: flags of the texture list entry. .IFL names give
// an animated sequence, .AVI names CreateAVIVideoFile. With high-res textures on (UseHighResolutionTextures), a
// "HighRes\<name>.MIP" next to the file is used when it exists.
// FUNCTION: LEGORACERS2 0x4c0b70
int cRenderer::LoadTexture(const char* p_name, eMapType p_mapType, int p_b, int p_c, int p_d)
{
	char name[0x8c];
	int len = strlen(p_name);
	int load = DelayedTextureLoading != 1;
	fmemcpy(name, p_name, len + 1);
	StrToUpper(name); // PORT: strupr
	char* ext = name + len - 4;
	if (ext < name) {
		ext = name;
	}
	if (*ext == 0 || strcmp(ext, ".TGA") == 0) {
		if (DoesMapTypeUseAlphaChannel(p_mapType) == 1) {
			if (p_b != -1) {
				cTexture* item = GetTexture(p_b);
				item->AlphaMapType = p_mapType;
				return GetTextureIndex(item, p_d);
			}
			return -1;
		}

		if (UseHighResolutionTextures() == 1) {
			int i = strlen(name);
			while (i >= 0 && name[i] != '\\') {
				i--;
			}
			i++;
			strcpy(name + i, "HighRes\\");
			strcpy(name + i + 8, p_name + i);
			i = strlen(name);
			strcpy(name + i - 4, MIPExtention);
			if (cFile::FileExists(name) == 0) {
				fmemcpy(name, p_name, len + 1);
			}
			else {
				strcpy(name + i - 4, ".tga");
			}
			StrToUpper(name); // PORT: strupr
		}
		return GetTextureIndex(CreateTGATexture(name, p_mapType, p_b, p_c, p_d, load), p_d);
	}
	if (strcmp(ext, ".IFL") == 0) {
		return GetTextureIndex(CreateMultiFrameTexture(name, load), p_d);
	}
	if (strcmp(ext, ".AVI") == 0) {
		return GetTextureIndex(CreateAVIVideoFile(name, load), p_d);
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x4c0ec0
void cRenderer::LoadTexture(int p_id)
{
	if (p_id != -1) {
		cTextureBind* entry = GetTextureBind(p_id, 1);
		if (entry != 0) {
			entry->m_Refs++;
		}
	}
}

// Release one reference of a texture list entry; the last one releases the texture slot.
// FUNCTION: LEGORACERS2 0x4c0ee0
void cRenderer::UnloadTexture(int p_id, int p_flag)
{
	cTextureBind* entry;
	if (p_id != -1 && (entry = GetTextureBind(p_id, p_flag)) != 0 && --entry->m_Refs == 0) {
		cBaseTexture* object = entry->m_pObject;
		int i;
		if (object->m_inUse != 0) {
			if (object->IsAnimated() != 0) {
				for (i = 0; i < NumAnimatedTextures; i++) {
					if (pAnimatedTextures[i] == entry) {
						NumAnimatedTextures--;
						pAnimatedTextures[i] = pAnimatedTextures[NumAnimatedTextures];
						break;
					}
				}
			}
			if (DefaultSkyBox == 1) {
				for (i = 0; i < 6; i++) {
					if (DefaultSkyBoxTextures[i] == object->m_Id) {
						DefaultSkyBox = 0;
						break;
					}
				}
			}
			cBaseTexture** slot = &pHashTable[object->m_nameHash];
			if (*slot == object) {
				*slot = 0;
			}
			object->Remove();
			entry = GetTextureBind(p_id, p_flag);
			entry->m_pObject->m_inUse = 0;
		}
		cTextureBind* last = &pBaseTextures[NumBaseTextures - 1];
		if (entry < last) {
			*entry = *last;
			if (last->m_pObject->IsAnimated() != 0) {
				for (i = 0; i < NumAnimatedTextures; i++) {
					if (pAnimatedTextures[i] == last) {
						pAnimatedTextures[i] = entry;
						break;
					}
				}
			}
		}
		NumBaseTextures--;
	}
}

// FUNCTION: LEGORACERS2 0x4c1050
void cRenderer::UnloadMaterial(int p_id)
{
	if (p_id != -1) {
		cMaterial* material = &pMaterials[p_id];
		if (material->InUse != 0 && --material->ReferenceCount == 0) {
			if (material->m_AnimName[0] != 0) {
				for (int i = 0; i < NumAnimatedMaterials; i++) {
					if (pAnimatedMaterials[i] == material) {
						NumAnimatedMaterials--;
						pAnimatedMaterials[i] = pAnimatedMaterials[NumAnimatedMaterials];
						break;
					}
				}
			}
			material->InUse = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c10d0
void cRenderer::RegisterMaterialAnimator(unsigned char* p_name, tMaterialCallback p_callback)
{
	cMaterial* material;
	pMaterialAnimators[NumMaterialAnimators].m_Callback = p_callback;
	strcpy(pMaterialAnimators[NumMaterialAnimators].m_Name, (char*) p_name);
	NumMaterialAnimators++;
	material = GetMaterial(p_name);
	if (material != 0) {
		material->SetUpdateCallback(p_callback);
	}
}

// FUNCTION: LEGORACERS2 0x4c1150
void cRenderer::UnregisterMaterialAnimator(tMaterialCallback p_callback)
{
	for (int i = 0; i < NumMaterialAnimators; i++) {
		if (pMaterialAnimators[i].m_Callback == p_callback) {
			cMaterial* material = GetMaterial((unsigned char*) pMaterialAnimators[i].m_Name);
			if (material != 0) {
				material->RemoveUpdateCallback(p_callback);
			}
			NumMaterialAnimators--;
			if (i < NumMaterialAnimators) {
				pMaterialAnimators[i] = pMaterialAnimators[NumMaterialAnimators];
			}
			return;
		}
	}
}

// Whether all four components of a material colour are zero.
static inline int IsBlack(const sColour& p_c)
{
	return p_c.Red == 0.0f && p_c.Green == 0.0f && p_c.Blue == 0.0f && p_c.Alpha == 0.0f;
}

// Fill the description from compact parameters: colour bytes (top four bits used), diffuse * 3,
// specular * 0.75, emissive = ambient * scale (or the scale itself without an ambient colour),
// power * 192.
// FUNCTION: LEGORACERS2 0x4c11e0
void cMaterialProps::Convert(cShadeProps p_params)
{
	p_params.m_Diffuse.Red &= 0xf0;
	p_params.m_Diffuse.Green &= 0xf0;
	p_params.m_Diffuse.Blue &= 0xf0;
	p_params.m_Ambient.Red &= 0xf0;
	p_params.m_Ambient.Green &= 0xf0;
	p_params.m_Ambient.Blue &= 0xf0;
	p_params.m_Ambient.Alpha &= 0xf0;
	p_params.m_Specular.Red &= 0xf0;
	p_params.m_Specular.Green &= 0xf0;
	p_params.m_Specular.Blue &= 0xf0;
	p_params.m_Specular.Alpha &= 0xf0;
	m_Diffuse.Red = (float) p_params.m_Diffuse.Red * (1.0f / 255.0f);
	m_Diffuse.Green = (float) p_params.m_Diffuse.Green * (1.0f / 255.0f);
	m_Diffuse.Blue = (float) p_params.m_Diffuse.Blue * (1.0f / 255.0f);
	sColour* ambient = &m_Ambient;
	ambient->Red = (float) p_params.m_Ambient.Red * (1.0f / 255.0f);
	ambient->Green = (float) p_params.m_Ambient.Green * (1.0f / 255.0f);
	ambient->Blue = (float) p_params.m_Ambient.Blue * (1.0f / 255.0f);
	ambient->Alpha = (float) p_params.m_Ambient.Alpha * (1.0f / 255.0f);
	sColour* specular = &m_Specular;
	specular->Red = (float) p_params.m_Specular.Red * (1.0f / 255.0f);
	specular->Green = (float) p_params.m_Specular.Green * (1.0f / 255.0f);
	specular->Blue = (float) p_params.m_Specular.Blue * (1.0f / 255.0f);
	specular->Alpha = (float) p_params.m_Specular.Alpha * (1.0f / 255.0f);
	m_Power = p_params.m_Power;
	m_Transparency = p_params.m_Opacity;
	m_TransparencyType = p_params.m_Blend;
	m_Specular.Alpha = 0.0f;
	m_Ambient.Alpha = 0.0f;
	m_Diffuse.Alpha = 0.0f;
	if (IsBlack(m_Ambient)) {
		m_Emissive.Red = p_params.m_Emissive;
		m_Emissive.Green = p_params.m_Emissive;
		m_Emissive.Blue = p_params.m_Emissive;
		m_Emissive.Alpha = p_params.m_Emissive;
	}
	else {
		sColour* emissive = &m_Emissive;
		*emissive = m_Ambient;
		m_Emissive.Red = p_params.m_Emissive * m_Emissive.Red;
		m_Emissive.Green = p_params.m_Emissive * m_Emissive.Green;
		m_Emissive.Blue = p_params.m_Emissive * m_Emissive.Blue;
		m_Emissive.Alpha = p_params.m_Emissive * m_Emissive.Alpha;
	}
	m_Diffuse.Red *= 3.0f;
	m_Diffuse.Alpha = 0.0f;
	m_Specular.Alpha = 0.0f;
	m_Diffuse.Green *= 3.0f;
	m_Diffuse.Blue *= 3.0f;
	m_Specular.Red *= 0.75f;
	m_Specular.Green *= 0.75f;
	m_Specular.Blue *= 0.75f;
	m_Power = p_params.m_Power * 192.0f;
	if (IsBlack(m_Specular)) {
		m_Power = 0.0f;
	}
	if (p_params.m_Opacity == 0.0f && p_params.m_Blend == tAdditiveAlpha) {
		m_TransparencyType = tNotTransparent;
	}
	m_AnimName[0] = 0;
	m_pCallback = 0;
}

// FUNCTION: LEGORACERS2 0x4c14f0
void cRenderer::SetDelayedTextureLoading(int p_flag)
{
	int i;
	DelayedTextureLoading = p_flag;
	if (p_flag == 0 && (i = 0, 0 < NumBaseTextures)) {
		do {
			cBaseTexture* object = pBaseTextures[i].m_pObject;
			if (object->m_delayed == 1) {
				object->Load();
			}
			i++;
		} while (i < NumBaseTextures);
	}
}

// Look up the six sky box faces ("..._RT.", "_LF.", ...) among the textures of p_resources; all six
// found: DefaultSkyBox = 1 and DefaultEnvironmentMap = p_value.
// FUNCTION: LEGORACERS2 0x4c1540
void cRenderer::SetDefaultEnvironmentMap(const cModelResources& p_resources, int p_value)
{
	// 0x54a524 (PS2 pSuffixes$, Textures.cpp): the sky box face name endings
	static char* pSuffixes[6] = {"_RT.", "_LF.", "_DN.", "_UP.", "_BK.", "_FR."};

	for (int face = 0; face < 6; face++) {
		int i;
		for (i = 0; i < p_resources.NumTextureIndices; i++) {
			cBaseTexture* texture = GetTexture(p_resources.GetTexture(i));
			if (texture != 0) {
				char* end = texture->m_Name;
				int len = strlen(end);
				end += len;
				if (len > 7) {
					int j;
					for (j = 0; j < 4; j++) {
						if (end[j - 7] != pSuffixes[face][j]) {
							break;
						}
					}
					if (j == 4) {
						DefaultSkyBoxTextures[face] = p_resources.GetTexture(i);
						break;
					}
				}
			}
		}
		if (i == p_resources.NumTextureIndices) {
			DefaultSkyBox = 0;
			return;
		}
	}
	DefaultSkyBox = 1;
	DefaultEnvironmentMap = p_value;
}

// STAND-IN, size fitted: PS2 cTexture::LoadNormalMapFile is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cTexture::LoadNormalMapFile(const char*, cTGABitmap&)
{
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cProceduralTexture {
public:
	void Initialise();
};

// STAND-IN, size fitted: PS2 cRenderer::AddTexture is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (96 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cRenderer::AddTexture(cBaseTexture* p_texture, int p_index)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cRenderer::UnloadAllTextures is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cRenderer::UnloadAllTextures()
{
	rand(); rand();
}

// STAND-IN, size fitted: PS2 cProceduralTexture::Initialise is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cProceduralTexture::Initialise()
{
	volatile int fill;

	rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++;
}
