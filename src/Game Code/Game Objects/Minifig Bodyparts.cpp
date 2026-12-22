#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"

#include <string.h>
#include <stdio.h>

#include "Engine/Core/File Support.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Utilities/Ascii Parser.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Renderer.h"

// Unit 0x44cc60 - 0x44e320. Static initialisers: 2 pi (0x44cc60/0x44cc70, maths.h) and the
// statics of Game Statics.h (0x44cc80 - 0x44cce0).

// FUNCTION: LEGORACERS2 0x44cd00
void cBodypartManager::InitialiseObject()
{
	char path[256];
	char word[256];
	int list;

	for (list = 0; list < tListCount; list++) {
		char* buffer;
		int size;
		switch (list) {
		case tListTorsos: {
			cFile file(m_TorsosFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "torso texture names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListLegs: {
			cFile file(m_LegsFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "leg texture names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListFaces: {
			cFile file(m_FacesFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "face texture names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListAlienHeads: {
			cFile file(m_AlienHeadsFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "alienhead names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListAlienTorsos: {
			cFile file(m_AlienTorsosFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "alientorso names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListRamaHeads: {
			cFile file(m_RamaHeadsFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "Ramahead names");
			file.Read(buffer, size, 1);
			break;
		}
		case tListRamaTorsos: {
			cFile file(m_RamaTorsosFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "Ramatorso names");
			file.Read(buffer, size, 1);
			break;
		}
		default: {
			cFile file(m_HeadsFile.Name, tFileRead, 0);
			size = file.Size();
			buffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "head model names");
			file.Read(buffer, size, 1);
		}
		}

		// count the entries
		char* cursor = buffer;
		char* end = buffer + size - 1;
		int count = 0;
		unsigned int kind;
		while (cursor < end && (kind = cAsciiParser::LineChecker(cursor, end)) != tLineKindEnd) {
			if (kind == tLineKindWord) {
				count++;
			}
		}

		// the path prefix and the record array of this list
		switch (list) {
		case tListTorsos:
			strcpy(path, "game data\\characters\\bodies\\textures\\");
			m_pTorsos = new sCharTexturePart[count];
			break;
		case tListLegs:
			strcpy(path, "game data\\characters\\bodies\\textures\\");
			m_pLegs = new sCharTexturePart[count];
			break;
		case tListFaces:
			strcpy(path, "game data\\characters\\heads\\textures\\");
			m_pFaces = new sCharTexturePart[count];
			break;
		case tListAlienHeads:
			strcpy(path, "game data\\Aliens\\alien heads\\models\\");
			m_pAlienHeads = new sCharModelPart[count];
			break;
		case tListAlienTorsos:
			strcpy(path, "game data\\Aliens\\Alien Bodies\\textures\\");
			m_pAlienTorsos = new sCharTexturePart[count];
			break;
		case tListRamaHeads:
			strcpy(path, "game data\\Ramas\\Rama heads\\models\\");
			m_pRamaHeads = new sCharModelPart[count];
			break;
		case tListRamaTorsos:
			strcpy(path, "game data\\Ramas\\Rama Bodies\\textures\\");
			m_pRamaTorsos = new sCharTexturePart[count];
			break;
		default:
			strcpy(path, "game data\\characters\\heads\\models\\");
			m_pHeads = new sCharModelPart[count];
		}

		// read the entries
		cursor = buffer;
		int i;
		for (i = 0; i < count; i++) {
			int store = 0;
			cAsciiParser::GetNextString(cursor, end, word, 1, 1, 1);
			if (list == tListHeads) {
				int len = strlen(word);
				if (len > 5 && strcmp(word + len - 5, "store") == 0) { // PORT: length checked
					store = 1;
					char* p = word + len - 6;
					int found = 0;
					do {
						if (*p >= '0' && *p <= 'z') {
							p[1] = '\0';
							found = 1;
						}
						p--;
					} while (p != word && !found);
				}
			}

			cAsciiParser::PreCatString(word, path);
			switch (list) {
			case tListTorsos:
				cAsciiParser::PostCatString(word, " torso.TGA");
				m_pTorsos[i].m_Name.SetName(word);
				m_pTorsos[i].m_Texture = -1;
				break;
			case tListLegs:
				cAsciiParser::PostCatString(word, " legs.TGA");
				m_pLegs[i].m_Name.SetName(word);
				m_pLegs[i].m_Texture = -1;
				break;
			case tListFaces:
				cAsciiParser::PostCatString(word, " face.TGA");
				m_pFaces[i].m_Name.SetName(word);
				m_pFaces[i].m_Texture = -1;
				break;
			case tListAlienHeads:
				cAsciiParser::PostCatString(word, ".MD2");
				m_pAlienHeads[i].m_Name.SetName(word);
				m_pAlienHeads[i].m_Flags = 0;
				break;
			case tListAlienTorsos:
				cAsciiParser::PostCatString(word, " torso.TGA");
				m_pAlienTorsos[i].m_Name.SetName(word);
				m_pAlienTorsos[i].m_Texture = -1;
				break;
			case tListRamaHeads:
				cAsciiParser::PostCatString(word, ".MD2");
				m_pRamaHeads[i].m_Name.SetName(word);
				m_pRamaHeads[i].m_Flags = 0;
				break;
			case tListRamaTorsos:
				cAsciiParser::PostCatString(word, " torso.TGA");
				m_pRamaTorsos[i].m_Name.SetName(word);
				m_pRamaTorsos[i].m_Texture = -1;
				break;
			default:
				cAsciiParser::PostCatString(word, ".MD2");
				m_pHeads[i].m_Name.SetName(word);
				m_pHeads[i].m_Flags = 0;
				if (store) {
					m_pHeads[i].m_Flags = 1;
				}
			}
		}

		cMemorySystem::GetMemorySys()->FreeMemory(buffer);

		switch (list) {
		case tListTorsos:
			m_TorsoCount = i;
			break;
		case tListLegs:
			m_LegCount = i;
			break;
		case tListFaces:
			m_FaceGroupCount = i >> 3;
			m_FacesPerGroup = 8;
			break;
		case tListAlienHeads:
			m_AlienHeadCount = i;
			break;
		case tListAlienTorsos:
			m_AlienTorsoCount = i;
			break;
		case tListRamaHeads:
			m_RamaHeadCount = i;
			break;
		case tListRamaTorsos:
			m_RamaTorsoCount = i;
			break;
		default:
			m_HeadCount = i;
		}
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cBodypartManager::ShutDownObject()
{
	cObject::ShutDownObject();
}

// Out of line in the original: the slots point at the extern fold groups (D39).
// FUNCTION: LEGORACERS2 0x4047a0 FOLDED
int cBodypartManager::UpdateObject(float p_time)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x44d870
const sFileName* cBodypartManager::GetHeadModelName(int p_index, int p_kind)
{
	if (p_kind == tRaceAlien) {
		return &m_pAlienHeads[p_index].m_Name;
	}
	if (p_kind == tRaceRama) {
		return &m_pRamaHeads[p_index].m_Name;
	}
	return &m_pHeads[p_index].m_Name;
}

// FUNCTION: LEGORACERS2 0x44d8c0
int cBodypartManager::GetTorsoTextureID(int p_index, int p_kind)
{
	if (p_kind == tRaceAlien) {
		return m_pAlienTorsos[p_index].m_Texture;
	}
	if (p_kind == tRaceRama) {
		return m_pRamaTorsos[p_index].m_Texture;
	}
	return m_pTorsos[p_index].m_Texture;
}

// FUNCTION: LEGORACERS2 0x44d920
int cBodypartManager::GetLegTextureID(int p_index)
{
	return m_pLegs[p_index].m_Texture;
}

// FUNCTION: LEGORACERS2 0x44d940
int cBodypartManager::GetFaceTextureID(int p_group, int p_index)
{
	return m_pFaces[m_FacesPerGroup * p_group + p_index].m_Texture;
}

// FUNCTION: LEGORACERS2 0x44d970
void cBodypartManager::CacheAllHeadsThatNeedIt()
{
	for (int i = 0; i < m_HeadCount; i++) {
		if (m_pHeads[i].m_Flags & 1) {
			m_pHeads[i].m_pModel = cModel::Read(m_pHeads[i].m_Name.Name, 0, 1, 0);
			m_pHeads[i].m_Flags |= 2;
		}
	}
}

// FUNCTION: LEGORACERS2 0x44d9e0
void cBodypartManager::ClearHeadCache()
{
	for (int i = m_HeadCount - 1; i >= 0; i--) {
		if (m_pHeads[i].m_Flags & 2) {
			delete m_pHeads[i].m_pModel;
			m_pHeads[i].m_pModel = 0;
			m_pHeads[i].m_Flags &= ~2;
		}
	}
}

// FUNCTION: LEGORACERS2 0x44da70
cModel* cBodypartManager::GetHeadModel(int p_index)
{
	if (m_pHeads[p_index].m_Flags & 2) {
		return m_pHeads[p_index].m_pModel;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x44daa0
void GetSmallerName(char* p_out, const char* p_path)
{
	const char* name = strrchr(p_path, '\\');
	if (name == 0) {
		name = p_path;
	}
	else {
		name++;
	}
	strcpy(p_out, name);
	char* dot = strrchr(p_out, '.');
	if (dot) {
		*dot = '\0';
	}
}

// FUNCTION: LEGORACERS2 0x44db00
int cBodypartManager::GetHeadID(char* p_name, int& p_result)
{
	char head[64];
	char base[64];
	int i;

	sprintf(head, "%s head", p_name);
	for (i = 0; i < m_HeadCount; i++) {
		GetSmallerName(base, m_pHeads[i].m_Name.Name);
		if (strcmp(base, p_name) == 0) {
			p_result = tRaceHuman;
			return i;
		}
	}
	for (i = 0; i < m_AlienHeadCount; i++) {
		GetSmallerName(base, m_pAlienHeads[i].m_Name.Name);
		if (strcmp(base, head) == 0) {
			p_result = tRaceAlien;
			return i;
		}
	}
	for (i = 0; i < m_RamaHeadCount; i++) {
		GetSmallerName(base, m_pRamaHeads[i].m_Name.Name);
		if (strcmp(base, head) == 0) {
			p_result = tRaceRama;
			return i;
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x44dcf0
int cBodypartManager::GetTorsoID(char* p_name, int& p_result)
{
	char torso[64];
	char base[64];
	int i;

	sprintf(torso, "%s torso", p_name);
	for (i = 0; i < m_TorsoCount; i++) {
		GetSmallerName(base, m_pTorsos[i].m_Name.Name);
		if (strcmp(base, torso) == 0) {
			p_result = tRaceHuman;
			return i;
		}
	}
	for (i = 0; i < m_AlienTorsoCount; i++) {
		GetSmallerName(base, m_pAlienTorsos[i].m_Name.Name);
		if (strcmp(base, torso) == 0) {
			p_result = tRaceAlien;
			return i;
		}
	}
	for (i = 0; i < m_RamaTorsoCount; i++) {
		GetSmallerName(base, m_pRamaTorsos[i].m_Name.Name);
		if (strcmp(base, torso) == 0) {
			p_result = tRaceRama;
			return i;
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x44dec0
int cBodypartManager::GetLegsID(char* p_name)
{
	char legs[64];
	char base[64];
	int i;

	sprintf(legs, "%s legs", p_name);
	for (i = 0; i < m_LegCount; i++) {
		GetSmallerName(base, m_pLegs[i].m_Name.Name);
		if (strcmp(base, legs) == 0) {
			return i;
		}
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x44df70
void cBodypartManager::GetCharacterInfo(char* p_name, sCharacterInfo& p_info)
{
	int kind;

	p_info.HeadID = GetHeadID(p_name, kind);
	p_info.TorsoID = GetTorsoID(p_name, kind);
	if (kind == tRaceHuman) {
		p_info.LegsID = GetLegsID(p_name);
		p_info.FaceID = p_info.HeadID;
		return;
	}
	if (kind == tRaceAlien) {
		p_info.FaceID = -1;
		return;
	}
	p_info.FaceID = -2;
}

// FUNCTION: LEGORACERS2 0x44dfe0
void cBodypartManager::CacheLegs(int p_index, int p_load)
{
	if (p_load != 0) {
		m_pLegs[p_index].m_Texture = gpRenderer->LoadTexture(m_pLegs[p_index].m_Name.Name, tMapTypeBase, -1, 1, 1);
	} else {
		gpRenderer->UnloadTexture(m_pLegs[p_index].m_Texture, 1);
	}
}

// FUNCTION: LEGORACERS2 0x44e060
void cBodypartManager::CacheTorso(int p_index, int p_kind, int p_load)
{
	if (p_load != 0) {
		if (p_kind == tRaceAlien) {
			m_pAlienTorsos[p_index].m_Texture = gpRenderer->LoadTexture(m_pAlienTorsos[p_index].m_Name.Name, tMapTypeBase, -1, 1, 1);
			return;
		}
		if (p_kind == tRaceRama) {
			m_pRamaTorsos[p_index].m_Texture = gpRenderer->LoadTexture(m_pRamaTorsos[p_index].m_Name.Name, tMapTypeBase, -1, 1, 1);
			return;
		}
		m_pTorsos[p_index].m_Texture = gpRenderer->LoadTexture(m_pTorsos[p_index].m_Name.Name, tMapTypeBase, -1, 1, 1);
		return;
	}
	if (p_kind == tRaceAlien) {
		gpRenderer->UnloadTexture(m_pAlienTorsos[p_index].m_Texture, 1);
	}
	else if (p_kind == tRaceRama) {
		gpRenderer->UnloadTexture(m_pRamaTorsos[p_index].m_Texture, 1);
	}
	else {
		gpRenderer->UnloadTexture(m_pTorsos[p_index].m_Texture, 1);
	}
}

// FUNCTION: LEGORACERS2 0x44e190
void cBodypartManager::CacheFace(int p_group, int p_index, int p_load)
{
	int idx = m_FacesPerGroup * p_group + p_index;
	if (p_load != 0) {
		m_pFaces[idx].m_Texture = gpRenderer->LoadTexture(m_pFaces[idx].m_Name.Name, tMapTypeBase, -1, 1, 1);
	} else {
		gpRenderer->UnloadTexture(m_pFaces[idx].m_Texture, 1);
	}
}

// FUNCTION: LEGORACERS2 0x44e210
void cBodypartManager::CacheAllTheThingsThatNeedCaching()
{
	int i;
	int end;

	CacheAllHeadsThatNeedIt();
	end = m_TorsoCount;
	for (i = end - 9; i < end; i++) {
		CacheTorso(i, tRaceHuman, 1);
	}
	end = m_LegCount;
	for (i = end - 9; i < end; i++) {
		CacheLegs(i, 1);
	}
	end = m_FaceGroupCount;
	for (i = end - 9; i < end; i++) {
		CacheFace(i, 0, 1);
		CacheFace(i, 1, 1);
		CacheFace(i, 6, 1);
	}
}

// FUNCTION: LEGORACERS2 0x44e290
void cBodypartManager::TrashAllTheThingsThatNeedTrashing()
{
	int i;
	int end1;

	for (i = m_FaceGroupCount - 1, end1 = m_FaceGroupCount - 9; i >= end1; i--) {
		CacheFace(i, 6, 0);
		CacheFace(i, 1, 0);
		CacheFace(i, 0, 0);
	}
	for (i = m_LegCount - 1, end1 = m_LegCount - 9; i >= end1; i--) {
		CacheLegs(i, 0);
	}
	for (i = m_TorsoCount - 1, end1 = m_TorsoCount - 9; i >= end1; i--) {
		CacheTorso(i, tRaceHuman, 0);
	}
	ClearHeadCache();
}
