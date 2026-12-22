#include "Engine/Core/Speed Conversion.h"
#include "Engine/Terrain/Terrain Generic.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/Load World.h"
#include "Engine/Core/Misc.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Core/Asm Memory.h"
#include "Engine/Render/TGA RGBA.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Engine/Physics/Physical Surface Properties.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Windows/Platform Support.h"

// The terrain object: loading or building the tiles, their mip levels and meshes, and surface queries.

// GLOBAL: LEGORACERS2 0x67b670
cRegisterTerrain2 RegisterTerrain2 = cRegisterTerrain2("cTerrain2");

// FUNCTION: LEGORACERS2 0x4c81e0
cTerrain2::cTerrain2(sInitTerrain2* p_desc)
	: cObject(tGeneral, (sObjectDesc*) p_desc, this), cAtomPhysics(this, &p_desc->m_Placement), m_minHeight(-1), m_maxHeight(-1), m_HoleMaxLevel(-1),
	  m_unk0x4a08(0), m_MaterialId(-1), m_MipMaterialId(-1), m_unk0x4a14(-1), m_RockTextureId(-1), m_pCollisionShell(0), m_pOcclusion(0),
	  m_pHeightMods(0), m_pPreOffsetHeights(0), m_unk0x4ad0(0), m_unk0x4ad4(0), m_unk0x4ad8(0)
{

	cAtomPhysics::SetPosition(p_desc->m_Placement.Pos);
	cAtomPhysics::SetOrientation(p_desc->m_Placement.Q);

	m_Scale = p_desc->m_Scale;
	m_invScale = Vector(1.0f / m_Scale.x, 1.0f / m_Scale.y, 1.0f / m_Scale.z);
	m_TilesX = p_desc->m_TilesX;
	m_TilesY = p_desc->m_TilesY;
	m_TileCount = m_TilesY * m_TilesX;
	memcpy(m_TextureRect, p_desc->m_unk0xf4, sizeof(m_TextureRect));
	m_Dir = p_desc->m_Dir;
	m_Material = p_desc->m_Material;
	m_Material.m_Blend = (eTransparencyType) (m_Material.m_Opacity != 0.0f);
	m_UseTempModData = p_desc->m_Flags & 1;
	m_UseTempHoles = (p_desc->m_Flags >> 2) & 1;
	for (int i = 0; i < 16; i++) {
		m_SurfacePropsCoverage[i] = p_desc->m_unk0x124[i];
	}
}

// Identity position and rotation; the terrain is placed by its own matrix.

inline cRenderTerrain::cRenderTerrain(cObject* p_owner, const char* p_name)
	: cRenderObject(p_owner, sFileName(p_name), &Vector(0.0f, 0.0f, 0.0f), &Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0), m_pTerrain(p_owner)
{
}

// FUNCTION: LEGORACERS2 0x4c84c0
void cTerrain2::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		sFileName path;
		char name[0x80];
		pRenderObject = new cRenderTerrain(this, "");

		m_MaterialId = cRenderer::Instance()->LoadMaterial(m_Material, 1);
		m_unk0x4a08 = new cRenderGroup;
		m_unk0x4a08->FUN_inline_SetMaterial(m_MaterialId);

		int load = 1;
		if (cApplication::GetApp()->IsEditor()) {
			load = 0;
		}

		if (!DataFileExists()) {
			load = 0;
		}

		if (load) {
			ReadTerrainData();
		} else {
			int found = 1;
			m_numTexLayers = 0;
			while (found) {
				sprintf(name, "Texture%i.tga", m_numTexLayers + 1);
				m_Dir.GetFileName(path, name);
				cFile(path.Name, tFileRead, &found);

				if (!found) {
					break;
				}

				sprintf(name, "Alpha%i.tga", m_numTexLayers + 1);
				m_Dir.GetFileName(path, name);
				cFile(path.Name, tFileRead, &found);

				if (!found) {
					break;
				}

				m_numTexLayers++;
			}

			if (m_numTexLayers < 1) {
				Fatal("NumTexLayers < 1");
			}
		}

		m_Dir.GetFileName(path, "DRILLER_ROCK.TGA");
		m_RockTextureId = cRenderer::Instance()->LoadTexture(path.Name, tMapTypeBase, -1, 1, 1);

		for (int i = 0; i < m_numTexLayers; i++) {
			sprintf(name, "Texture%i.tga", i + 1);
			m_Dir.GetFileName(path, name);
			m_LayerIds[i] = cRenderer::Instance()->LoadTexture(path.Name, tMapTypeBase, -1, 1, 1);
		}

		m_unk0x4a08->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, m_LayerIds[0], 0, 0);

		cAtomPhysics* body;
		if (load != 0) {
			m_pCollisionShell = cCollisionSystem::AddTerrain(this);
			body = pPhysicsObject;
			body->pCollObject = cCollisionSystem::Add(m_pCollisionShell, body);
			UpdateCollObjectPosition();

			sFileName occName;
			m_Dir.GetFileName(occName, "Occlusion Data");
			m_pOcclusion = new cOcclusionDeterminer(occName.Name, *this, 0x20, 0);
			SetupMipDists();
		}
		else {
			cTGABitmap tga;
			sFileName mapName;
			m_Dir.GetFileName(mapName, "HeightMap.tga");
			tga.LoadFile(mapName.Name, 1);
			m_Width = tga.GetWidth();
			m_Height = tga.GetHeight();
			m_HalfWidth = (float) (m_Width >> 1);
			m_HalfHeight = (float) (m_Height >> 1);
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			m_pPoints = (sHMapPoint*) mm->GetMemoryHigh(m_Height * m_Width * 8, "Terrain Height Data");

			unsigned char* pixels = tga.GetMipMapData(0);
			int x;
			for (x = 0; x < m_Width; x++) {
				int y;
				for (y = 0; y < m_Height; y++) {
					int sum = 0;
					int dx;
					for (dx = -1; dx < 2; dx++) {
						int cx = dx + x;
						if (cx < 0) {
							cx = 0;
						}
						if (cx >= m_Width) {
							cx = m_Width - 1;
						}

						int dy;
						for (dy = -1; dy < 2; dy++) {
							int cy = dy + y;
							if (cy < 0) {
								cy = 0;
							}
							if (cy >= m_Height) {
								cy = m_Height - 1;
							}

							sum += pixels[cy * m_Height + cx];
						}
					}

					GetPoint(x, y)->m_Height = FloatToInt((float) sum * 7.138562f) + 0x1fff;
				}
			}

			m_BaseScale = m_Scale;
			m_Scale.y *= 0.015564915f;
			m_invScale.y = 1.0f / m_Scale.y;
			ApplyOffsetHeights();

			Vector normal;
			for (x = 0; x < m_Width; x++) {
				int y;
				for (y = 0; y < m_Height; y++) {
					CalcSurfaceNormal(normal, x, y);
					normal *= 127.0f;
					sHMapPoint* point = GetPoint(x, y);
					point->m_NormalX = (char) normal.x;
					point->m_NormalY = (char) normal.y;
					point->m_NormalZ = (char) normal.z;
				}
			}

			GetTerrainHoles();

			unsigned char* levels[16];
			int size = m_Height * m_Width;
			int k;
			for (k = 0; k < 16; k++) {
				levels[k] = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "Temp Alpha Levels");
			}

			CreateLayerAlphaTempInf(levels);
			CreateGridInfo(levels);
			m_numLodLevels = 1;
			eInitEditorData();

			for (k = 15; k >= 0; k--) {
				mm = cMemorySystem::GetMemorySys();
				mm->FreeMemory(levels[k]);
			}

			mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_pPoints);
			m_pPoints = 0;
			SetupMipDists();
			CreateMipLevels();
			CreateMipEdges();
			CreateMip4Accels(0);

			m_pCollisionShell = cCollisionSystem::AddTerrain(this);
			body = pPhysicsObject;
			body->pCollObject = cCollisionSystem::Add(m_pCollisionShell, body);
			UpdateCollObjectPosition();

			sFileName occName;
			m_Dir.GetFileName(occName, "Occlusion Data");
			m_pOcclusion = new cOcclusionDeterminer(occName.Name, *this, 0x20, 0);
			WriteTerrainData();
		}

		m_invTileSizeX = 1.0f / ((float) (m_TileW - 1) * m_Scale.x);
		m_invTileSizeZ = 1.0f / ((float) (m_TileH - 1) * m_Scale.z);
		m_Matrix.Transpose(*pPhysicsObject->FUN_inline_GetRotationMat());
		m_Offset.y = 0.0f;
		m_Offset.x = (float) (m_TileW - 1) * m_TilesX * m_Scale.x * 0.5f;
		m_Offset.z = (float) (m_TileH - 1) * m_TilesY * m_Scale.z * 0.5f;

		m_Rotated = !(*pPhysicsObject->FUN_inline_GetQuaternion() == Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f));
		if (m_Rotated == 1) {
			m_Origin = m_Offset;
			cRenderer::Instance()->AddTerrainToShadowList(this);
		} else {
			m_Origin = *pPhysicsObject->FUN_inline_GetPosition();
			m_Origin -= m_Offset;
			cRenderer::Instance()->AddTerrainToShadowList(this);
		}
	}

	cObject::InitialiseObject();
	cCollisionSystem::EnableCollisions(GetCollisionObject());
	m_minHeight = 10000000;
	m_maxHeight = 0xff676980;
	int x;
	for (x = 0; x < m_Width; x++) {
		int y;
		for (y = 0; y < m_Height; y++) {
			sHMapPoint* point = GetHeightmapPoint(x, y);
			if (point->m_Height < m_minHeight) {
				m_minHeight = point->m_Height;
			}
			if (point->m_Height > m_maxHeight) {
				m_maxHeight = point->m_Height;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c8fe0
void cTerrain2::ShutDownObject()
{
	cObject::ShutDownObject();
	if (!GetControl().GetNeedsIniting()) {
		cRenderer::Instance()->RemoveTerrainFromShadowList(this);
		sTerrainFreed* shell = m_pOcclusion;
		if (shell != 0) {
			delete shell;
			m_pOcclusion = 0;
		}

		if (m_pCollisionShell == 0) {
			Fatal("Terrain should have a collision shell.");
		}

		cCollisionSystem::Delete(cObject::pPhysicsObject->pCollObject);
		cCollisionSystem::FreeMemory(m_pCollisionShell);
		int i;
		for (i = 1; i < 0x100; i++) {
			m_Meshes[i].m_Mesh.pPrimitiveBuffer = 0;
		}

		for (i = 0xff; i >= 0; i--) {
			m_Meshes[i].m_Mesh.pVertexBuffer->Delete();
			m_Meshes[i].m_Mesh.pVertexBuffer = 0;
		}

		cRenderer::Instance()->UnloadMaterial(m_MipMaterialId);
		m_Meshes[0].m_Mesh.pPrimitiveBuffer->Delete();
		m_Meshes[0].m_Mesh.pPrimitiveBuffer = 0;
		int& cnt = m_numEdgeMips; // UNSURE-REF: reference local reproduces original order; author intent unverified
		for (i = cnt - 1; i >= 0; i--) {
			sMapGrid* mip = &m_pTiles->m_Mip[i];
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(mip->m_pEdges);
		}

		for (i = m_numMips - 1; i >= 1; i--) {
			cMemorySystem::GetMemorySys()->FreeMemory(m_pTiles->m_Mip[i].m_pData);
		}

		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_ppTextureOrder);
		mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pMip0Data);
		delete[] m_pTiles;
		for (i = m_numTexLayers - 1; i >= 0; i--) {
			cRenderer::Instance()->UnloadTexture(m_LayerIds[i], 1);
		}

		cRenderer::Instance()->UnloadTexture(m_RockTextureId, 1);
		if (m_pPreOffsetHeights != 0) {
			if (m_unk0x4ad8 != 0) {
				eWriteDataToDisk(0);
			}

			mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_pPreOffsetHeights);
			m_pPreOffsetHeights = 0;
		}

		if (m_pHeightMods != 0) {
			mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_pHeightMods);
			m_pHeightMods = 0;
		}

		cRenderGroup* mesh = m_unk0x4a08;
		if (mesh != 0) {
			delete mesh;
		}

		cRenderer::Instance()->UnloadMaterial(m_MaterialId);
	}

	DeleteRenderObject();
}

// FUNCTION: LEGORACERS2 0x4c9210
cTerrain2::~cTerrain2()
{
}

// FUNCTION: LEGORACERS2 0x4c9260
void cTerrain2::CalcSurfaceNormal(Vector& p_out, int p_x, int p_y)
{
	sHMapPoint* point = m_pPoints + (m_Width * p_y + p_x);
	unsigned int centre = point->m_Height;
	unsigned int left;
	unsigned int up;
	unsigned int right;

	if (p_x == 0) {
		left = centre;
	}
	else {
		left = point[-1].m_Height;
	}

	if (p_y == 0) {
		up = centre;
	}
	else {
		up = point[-m_Height].m_Height;
	}

	if (p_x == m_Width - 1) {
		right = centre;
	}
	else {
		right = point[1].m_Height;
	}

	// A separate `down` local, like left / up / right (reassigning centre changes register allocation).
	unsigned int down;
	if (p_y == m_Height - 1) {
		down = centre;
	}
	else {
		down = point[m_Height].m_Height;
	}

	int dz = down - up;
	int dx = right - left;
	// The edge along x is built before the edge along z (the order affects the cross product's load order).
	Vector edgeX(m_Scale.x + m_Scale.x, (float) dx * m_Scale.y, 0.0f);
	Vector edgeZ(0.0f, (float) dz * m_Scale.y, m_Scale.z + m_Scale.z);
	p_out.Cross(edgeZ, edgeX);
	p_out.Normalise();
	if (p_out.y < 0.0f) {
		Fatal("Negative y?");
	}
}

// FUNCTION: LEGORACERS2 0x4c9370
void cTerrain2::CreateLayerAlphaTempInf(unsigned char** p_out)
{
	cTGABitmap layers[16];
	int i;
	for (i = 0; i < m_numTexLayers; i++) {
		char name[0x80];
		sprintf(name, "Alpha%i.tga", i + 1);
		sFileName path;
		m_Dir.GetFileName(path, name);
		layers[i].LoadFile(path.Name, 1);
	}

	for (int x = 0; x < m_Width; x++) {
		for (int y = 0; y < m_Height; y++) {
			float weights[16];
			int j;
			for (j = 0; j < 16; j++) {
				weights[j] = 0.0f;
			}

			int count = m_numTexLayers;
			for (int layer = 0; layer < count; layer++) {
				// Level 0 through GetMipMapData(0): its single-level test remains as a dead compare.
				unsigned int index = layers[layer].GetMipMapData(0)[m_Width * y + x];
				unsigned char* palette = layers[layer].GetPalette();
				float value = ((float) (palette[index * 4 + 2] + palette[index * 4 + 1] + palette[index * 4]) * (1.0f / 3.0f)) * (1.0f / 255.0f);
				weights[layer] = value;
				float inv = 1.0f - value;
				for (int n = 0; n < layer; n++) {
					weights[n] = inv * weights[n];
				}
			}

			for (j = 0; j < 16; j++) {
				p_out[j][m_Width * y + x] = (unsigned char) (weights[j] * 15.5f);
			}
		}
	}
}

// Builds the tiles from the height map: bounds, per-tile texture layers, the level 0 mip data, and
// the tile order (tiles with the same layers are grouped). p_levels are the 16 alpha level buffers.
// FUNCTION: LEGORACERS2 0x4c95b0
void cTerrain2::CreateGridInfo(unsigned char** p_levels)
{
	int overflow = 0;
	int debug = 0; // DEAD-DEBUG-PAD: off switch of the texture order report at the end
	sTerrainTile* tiles = new sTerrainTile[m_TileCount];
	m_pTiles = tiles;
	int lastX = m_Width - 1;
	int lastZ = m_Height - 1;
	int cellsX = lastX / m_TilesX;
	int cellsZ = lastZ / m_TilesY;
	int index = 0;

	cTGABitmap alpha;
	char path[0x200];
	strcpy(path, m_Dir.Name);
	strcat(path, "\\alpha1.tga");
	alpha.LoadFile(path, 1);
	unsigned int i;
	for (i = 0; i <= 4; i++) {
		sMaterialColour colour;
		unsigned char value = (unsigned char) (i * 30);
		colour.Red = value;
		colour.Green = value;
		colour.Blue = value;
		colour.Alpha = 0xff;
		((sMaterialColour*) alpha.GetPalette())[i] = colour;
	}

	for (; i < 0x10; i++) {
		sMaterialColour colour;
		colour.Red = 0;
		colour.Green = 0;
		colour.Blue = (unsigned char) (i * 30);
		colour.Alpha = 0xff;
		((sMaterialColour*) alpha.GetPalette())[i] = colour;
	}

	int tileW = cellsX + 1;
	m_TileW = tileW;
	int tileH = cellsZ + 1;
	m_TileH = tileH;

	int x;
	int z;
	int cell;
	for (x = 0; x < lastX; x += cellsX) {
		for (z = 0; z < lastZ; z += cellsZ) {
			tiles[index].m_OriginX = (short) x;
			tiles[index].m_OriginY = (short) z;
			tiles[index].m_Level = 7;
			index++;
		}
	}

	sTerrainTile* tile = m_pTiles;
	unsigned int t;
	for (t = 0; t < (unsigned int) m_TileCount; t++, tile++) {
		unsigned short maxH = 0;
		unsigned short minH = 0xffff;
		for (x = tile->m_OriginX; x < tile->m_OriginX + m_TileW; x++) {
			for (z = tile->m_OriginY; z < tile->m_OriginY + m_TileH; z++) {
				cell = z * m_Width + x;
				sHMapPoint* point = &m_pPoints[cell];
				if (point->m_Height > maxH) {
					maxH = point->m_Height;
				}

				if (point->m_Height < minH) {
					minH = point->m_Height;
				}

				if (x != tile->m_OriginX && z != tile->m_OriginY && (point->m_Flags & 0x80) != 0) {
					tile->m_Level = m_HoleMaxLevel;
				}
			}
		}

		GetVertexPos(tile->m_OriginX, tile->m_OriginY, minH, *((Vector*) tile->m_Corner));
		GetVertexPos(tile->m_OriginX, tile->m_OriginY, maxH, *((Vector*) &tile->m_Corner[1]));
		GetVertexPos(tile->m_OriginX + cellsX, tile->m_OriginY, minH, *((Vector*) &tile->m_Corner[2]));
		GetVertexPos(tile->m_OriginX + cellsX, tile->m_OriginY, maxH, *((Vector*) &tile->m_Corner[3]));
		GetVertexPos(tile->m_OriginX, tile->m_OriginY + cellsZ, minH, *((Vector*) &tile->m_Corner[4]));
		GetVertexPos(tile->m_OriginX, tile->m_OriginY + cellsZ, maxH, *((Vector*) &tile->m_Corner[5]));
		GetVertexPos(tile->m_OriginX + cellsX, tile->m_OriginY + cellsZ, minH, *((Vector*) &tile->m_Corner[6]));
		GetVertexPos(tile->m_OriginX + cellsX, tile->m_OriginY + cellsZ, maxH, *((Vector*) &tile->m_Corner[7]));
		GetVertexPos(m_TileW / 2 + tile->m_OriginX, m_TileH / 2 + tile->m_OriginY, (minH + maxH) / 2, tile->m_Centre);
	}

	int cells = tileH * tileW;
	sTerrainTile* dataTile = m_pTiles;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	sHMapPoint* data = (sHMapPoint*) mm->GetMemory(cells * m_TileCount * sizeof(sHMapPoint), "Mip0 sHMapPoint Data");
	m_pMip0Data = data;
	int total = 0;
	for (t = 0; t < (unsigned int) m_TileCount; t++, dataTile++) {
		int used[16];
		memset(used, 0, sizeof(used));
		int l;
		for (x = dataTile->m_OriginX; x < dataTile->m_OriginX + m_TileW; x++) {
			for (z = dataTile->m_OriginY; z < dataTile->m_OriginY + m_TileH; z++) {
				for (l = 0; l < m_numTexLayers; l++) {
					cell = z * m_Width + x;
					if (p_levels[l][cell] > 1) {
						used[l] = 1;
					}
				}
			}
		}

		dataTile->m_LayerWord = -1;
		int count = 0;
		for (l = 0; l < m_numTexLayers; l++) {
			if (used[l] != 0) {
				if (count >= 4) {
					overflow++;
				}
				else {
					dataTile->m_Layers[count] = (signed char) l;
				}

				count++;
			}
		}

		if (count > 4) {
			MyPrintf("Too many layers in grid box %d:", t);
			for (l = 0; l < m_numTexLayers; l++) {
				if (used[l] != 0) {
					MyPrintf("\tlayer %d", l);
				}
			}
		}

		GetSurfaceProps(&alpha, t, count);
		sHMapPoint* dest = &data[t * cells];
		dataTile->m_Mip->m_pData = dest;
		total += count;
		dataTile->m_Mip->m_Width = (short) m_TileW;
		dataTile->m_Mip->m_Height = (short) m_TileH;
		for (z = dataTile->m_OriginY; z < dataTile->m_OriginY + m_TileH; z++) {
			for (x = dataTile->m_OriginX; x < dataTile->m_OriginX + m_TileW; x++) {
				cell = z * m_Width + x;
				sHMapPoint* source = &m_pPoints[cell];
				*dest = *source;
				for (lastX = 0; lastX < 4; lastX++) {		// the layer index reuses the lastX variable
					int layer = dataTile->m_Layers[lastX];
					if (layer == -1) {
						break;
					}

					cell = z * m_Width + x;
					unsigned char* pixel = p_levels[layer] + cell;
					switch (lastX) {
					case 0:
						dest->m_bits.m_N0 = *pixel;
						break;
					case 1:
						dest->m_bits.m_N1 = *pixel;
						break;
					case 2:
						dest->m_bits.m_N2 = *pixel;
						break;
					case 3:
						dest->m_bits.m_N3 = *pixel;
					}
				}

				dest++;
			}
		}
	}

	char savePath[0x200];
	strcpy(savePath, m_Dir.Name);
	strcat(savePath, "\\terrain layers.tga");
	alpha.LoadHeader(savePath);
	if (overflow > 0) {
		ShowErrorBox("Too many layers in a grid");
	}

	alpha.ReleaseBitmap();

	// Texture order: tiles with the same layers next to each other.
	tile = m_pTiles;
	mm = cMemorySystem::GetMemorySys();
	sTerrainTile** order = (sTerrainTile**) mm->GetMemory(m_TileCount * sizeof(sTerrainTile*), "Texture ordering for terrain");
	m_ppTextureOrder = order;
	order[0] = tile;
	for (i = 0; i < (unsigned int) m_TileCount; i++) {
		m_ppTextureOrder[i] = &m_pTiles[i];
	}

	unsigned int k;
	int bad = 0; // DEAD-DEBUG-PAD: result of the two texture order checks below
	for (i = 0; i < (unsigned int) m_TileCount - 1; i++) {
		sTerrainTile* previous = m_ppTextureOrder[i];
		unsigned int b;
		for (b = i + 1; b < (unsigned int) m_TileCount; b++) {
			sTerrainTile* other = m_ppTextureOrder[b];
			for (k = 0; k < 4; k++) {
				if (previous->m_Layers[k] != other->m_Layers[k]) {
					break;
				}
			}

			if (k == 4) {
				break;
			}
		}

		// DEAD-DEBUG-PAD: texture order check, the same tile is listed twice. Leaves no code.
		if (i > 1 && (&m_ppTextureOrder[i])[-2] == previous) {
			bad = 1;
		}

		unsigned int n = i + 1;
		if (b < (unsigned int) m_TileCount && b != n) {
			sTerrainTile* swap = m_ppTextureOrder[n];
			m_ppTextureOrder[n] = m_ppTextureOrder[b];
			m_ppTextureOrder[b] = swap;
		}
	}

	tile = m_ppTextureOrder[0];
	tile->m_Same = 0;
	for (k = 0; k < 4; k++) {
		// DEAD-DEBUG-PAD: layer list check, no layer after this one (reads one past the list at k == 3). Leaves no code.
		if (tile->m_Layers[k + 1] == -1) {
			bad = 1;
		}

		if (tile->m_Layers[k] == -1) {
			break;
		}
	}
	tile->m_LayerCount = (unsigned char) k;

	for (i = 1; i < (unsigned int) m_TileCount; i++) {
		sTerrainTile* previous = m_ppTextureOrder[i - 1];
		sTerrainTile* current = m_ppTextureOrder[i];
		for (k = 0; k < 4; k++) {
			if (previous->m_Layers[k] != current->m_Layers[k]) {
				break;
			}
		}
		current->m_Same = k == 4 ? -1 : 0;
		for (k = 0; k < 4; k++) {
			if (current->m_Layers[k] == -1) {
				break;
			}
		}
		current->m_LayerCount = (unsigned char) k;
	}

	// DEAD-DEBUG-PAD: stands for a compiled-out report on the layers and the texture order. The original also sums
	// the layer counts (total) and never reads the sum. RECONSTRUCTION: the bytes do not tell which checks it made.
	if (debug) {
		MyPrintf("%d", bad);
	}
}

// A material colour from its four channels.
inline sMaterialColour MakeMaterialColour(unsigned char p_r, unsigned char p_g, unsigned char p_b, unsigned char p_a)
{
	sMaterialColour c;
	c.Red = p_r;
	c.Green = p_g;
	c.Blue = p_b;
	c.Alpha = p_a;
	return c;
}

// FUNCTION: LEGORACERS2 0x4c9fa0
void cTerrain2::CreateMip4Accels(cFile* p_file)
{
	int a;
	int b;
	int sx = m_TilesX / 16;
	int sy = m_TilesY / 16;
	sTerrainMeshSlot* q = m_Meshes;
	for (a = 0; a < 16; a++) {
		for (b = 0; b < 16; b++) {
			q->m_Rect[0] = a * sx;
			q->m_Rect[1] = sy * b;
			q->m_Rect[2] = q->m_Rect[0] + sx;
			q->m_Rect[3] = q->m_Rect[1] + sy;
			q++;
		}
	}

	int cols = ((m_Width / 16) / 8) + 1;
	int rows = ((m_Height / 16) / 8) + 1;
	sTerrainMeshSlot* slot = m_Meshes;
	int indexCount = (cols * 2 + 1) * (rows - 1) - 1;
	cPrimitiveBuffer* ib = cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleStripPrimitive, indexCount);
	unsigned short* indices = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(indexCount * 2, "Temp Mip4Accel PrimBuffer");

	int v0 = 0;
	int v1 = cols;
	int written = 0;
	unsigned short* p = indices;
	for (a = rows >> 1; a > 0; a--) {
		for (int i = 0; i < cols; i++) {
			*p++ = (short) v0;
			v0++;
			*p++ = (short) v1;
			v1++;
			written += 2;
		}

		*p = p[-1];
		p++;
		written++;
		v0 = (unsigned short) (v1 - 1);
		v1 = (unsigned short) (v0 + cols);
		for (int j = 0; j < cols; j++) {
			*p++ = (short) v0;
			v0--;
			*p++ = (short) v1;
			v1--;
			written += 2;
		}

		if (a == 1) {
			*p = p[-1];
			p++;
			written++;
		}

		v0 = (unsigned short) (v1 + 1);
		v1 = (unsigned short) (v0 + cols);
	}

	if (written != indexCount) {
		Fatal("Wrong amount of indices allocated");
	}

	ib->Open(0, 0, 1);
	ib->FUN_inline_AddIndices(indices, indexCount);
	ib->Close(1, 1);
	cMemorySystem::GetMemorySys()->FreeMemory(indices);

	cShadeProps params;
	params.m_Blend = tNotTransparent;
	params.m_Diffuse = MakeMaterialColour(0, 0, 0, 0);
	params.m_Ambient = MakeMaterialColour(0x70, 0x70, 0x70, 0x70);
	params.m_Specular = MakeMaterialColour(0, 0, 0, 0);
	params.m_Emissive = 0.0f;
	params.m_Power = 0.0f;
	params.m_Opacity = 0.0f;
	m_MipMaterialId = cRenderer::Instance()->LoadMaterial(params, 0);

	char fileName[0x80];
	strcpy(fileName, "TerrainMipped.tga");
	sFileName path;
	m_Dir.GetFileName(path, fileName);

	char* cursor = 0;
	char* data = 0;
	if (p_file != 0) {
		int size = rows * cols << 13;
		cursor = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "Temporary file Mip4 data");
		p_file->Read(cursor, size, 1);
		data = cursor;
	}

	int vertexCount = rows * cols;
	int quadCount = indexCount - 2;
	for (int i = 0; i < 0x100; i++) {
		slot->m_Mesh.NumVertices = (short) vertexCount;
		slot->m_Mesh.NumFaces = (short) quadCount;
		int material = m_MipMaterialId;
		slot->m_Mesh.Material = material;
		cRenderGroup* mesh = &slot->m_Mesh;
		mesh->pVertexBuffer = cRenderer::Instance()->CreateVertexBuffer(0xb, mesh->FUN_inline_GetNumVertices(), 1, 0);
		mesh->pPrimitiveBuffer = ib;
		mesh->FUN_inline_GetLayers()->Effects = 0;
		mesh->FUN_inline_GetLayers()->NumEffects = 0;
		mesh->FUN_inline_GetLayers()->NumCoords = 1;
		mesh->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, m_unk0x4a14, 0, 0);

		cVertexBuffer* vb = mesh->pVertexBuffer;
		vb->Open(0, 0, 1, 0);
		vb->SetVertex(0);
		for (int ci = 0; ci < cols; ci++) {
			for (int ri = 0; ri < rows; ri++) {
				if (p_file == 0) {
					int tx = slot->m_Rect[0];
					int tz = slot->m_Rect[1];
					int xi = ci;
					int zi = ri;
					sTerrainTile* tile;
					int ok;
					while (1) {
						tile = GetGridInfo(tx, tz);
						int w = tile->m_Mip[3].m_Width;
						ok = 1;
						if (xi >= w) {
							tx++;
							xi += 1 - w;
							ok = 0;
						}

						int h = tile->m_Mip[3].m_Height;
						if (zi >= h) {
							tz++;
							zi += 1 - h;
							continue;
						}

						if (ok == 0) {
							continue;
						}

						break;
					}

					sHMapPoint* point = tile->m_Mip[3].m_pData + tile->m_Mip[3].m_Width * zi + xi;
					int x = tile->m_OriginX + xi * 8;
					int z = tile->m_OriginY + zi * 8;
					Vector pos;
					GetVertexPos(x, z, point->m_Height, pos);
					vb->SetVector(pos);
					Vector normal;
					normal.x = (float) point->m_NormalX * 127.0f;
					normal.y = (float) point->m_NormalY * 127.0f;
					normal.z = (float) point->m_NormalZ * 127.0f;
					normal.Normalise();
					vb->SetNormal(normal);
					cTextureUV uv;
					uv.U = (float) x / m_Width;
					uv.V = (float) z / m_Height;
					vb->SetTextureCoord(0, uv);
				} else {
					Vector pos;
					Vector normal;
					cTextureUV uv;
					fmemcpy(&pos, cursor, sizeof(Vector));
					cursor += sizeof(Vector);
					fmemcpy(&normal, cursor, sizeof(Vector));
					cursor += sizeof(Vector);
					fmemcpy(&uv, cursor, sizeof(cTextureUV));
					cursor += sizeof(cTextureUV);
					vb->SetVector(pos);
					vb->SetNormal(normal);
					vb->SetTextureCoord(0, uv);
				}

				vb->SetNextVertex();
			}
		}

		vb->Close(1);
		cRenderer::Instance()->FinaliseRenderGroup(*mesh);
		slot++;
	}

	if (p_file != 0) {
		cMemorySystem::GetMemorySys()->FreeMemory(data);
	}
}

// FUNCTION: LEGORACERS2 0x4ca630
void cTerrain2::GetVertexPos(int p_x, int p_y, unsigned short p_height, Vector& p_out)
{
	p_out.x = (float) (p_x - (m_Width >> 1));
	p_out.z = (float) (p_y - (m_Height >> 1));
	p_out.y = (float) p_height;
	p_out.x = m_Scale.x * p_out.x;
	p_out.y = (float) p_height * m_Scale.y;
	p_out.z = m_Scale.z * p_out.z;
}

// FUNCTION: LEGORACERS2 0x4ca6a0
void cTerrain2::CreateMipLevels()
{
	int level;
	for (level = 1; level < 4; level++) {
		sMapGrid* prev = &m_pTiles[0].m_Mip[level - 1];
		if ((prev->m_Width - 1) * (prev->m_Height - 1) <= 4) {
			m_numMips = level;
			return;
		}

		if (level >= m_numLodLevels) {
			m_numLodLevels = level + 1;
		}

		int mipWidth = (prev->m_Width - 1) / 2 + 1;
		int mipHeight = (prev->m_Height - 1) / 2 + 1;
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		sHMapPoint* data = (sHMapPoint*) mm->GetMemory(mipHeight * mipWidth * m_TileCount * 8, "MipX sHMapPoint Data");
		sTerrainTile* tile = m_pTiles;
		for (int tileIndex = 0; tileIndex < m_TileCount; tileIndex++, tile++) {
			sMapGrid* mip = &tile->m_Mip[level];
			mip->m_pData = &data[tileIndex * mipHeight * mipWidth];
			sMapGrid* src = &tile->m_Mip[level - 1];
			mip->m_Width = (short) mipWidth;
			mip->m_Height = (short) mipHeight;
			mip->m_pEdges = 0;
			for (int edge = 0; edge < 4; edge++) {
				(&mip->m_minXCoarseEdge)[edge] = 0;
				(&mip->m_minXEdge)[edge] = 0;
			}
			for (int x = 0; x < mipWidth; x++) {
				for (int y = 0; y < mipHeight; y++) {
					CreateMipVertex(mip, src, x, y);
				}
			}
		}
	}

	m_numMips = level;
}

// FUNCTION: LEGORACERS2 0x4ca850
sTerrainTile* cTerrain2::GetGridInfo(int p_x, int p_y)
{
	return &m_pTiles[m_TilesY * p_x + p_y];
}

// FUNCTION: LEGORACERS2 0x4ca880
void cTerrain2::GetGridVertices(cSourceVertexBuffer* p_out, int p_level, int p_x, int p_y, int& p_width, int& p_height)
{
	// Writes the positions of one tile's height points (or, for level -1, of its four corners) into p_out.
	sTerrainTile* tile = GetGridInfo(p_x, p_y);
	unsigned int level = p_level & ((p_level < 0) - 1);
	sMapGrid* mip = &tile->m_Mip[level];
	int originX = tile->m_OriginX - (m_Width >> 1);
	sHMapPoint* points = mip->m_pData;
	int originZ = tile->m_OriginY - (m_Height >> 1);
	p_width = mip->m_Width;
	p_height = mip->m_Height;
	p_out->m_pCursor = p_out->m_pData;
	if (p_level == -1) {
		*p_out->GetVector() = Vector((float) originX * m_Scale.x, (float) mip->m_pData[0].m_Height * m_Scale.y, (float) originZ * m_Scale.z);
		p_out->m_pCursor += p_out->m_Stride;

		*p_out->GetVector() = Vector(
			(float) (originX - 1 + p_width) * m_Scale.x,
			(float) mip->m_pData[p_width - 1].m_Height * m_Scale.y,
			(float) originZ * m_Scale.z
		);
		p_out->m_pCursor += p_out->m_Stride;

		*p_out->GetVector() = Vector(
			(float) originX * m_Scale.x,
			(float) mip->m_pData[(p_height - 1) * p_width].m_Height * m_Scale.y,
			(float) (p_height - 1 + originZ) * m_Scale.z
		);
		p_out->m_pCursor += p_out->m_Stride;

		*p_out->GetVector() = Vector(
			(float) (p_width - 1 + originX) * m_Scale.x,
			(float) mip->m_pData[p_height * p_width - 1].m_Height * m_Scale.y,
			(float) (p_height - 1 + originZ) * m_Scale.z
		);
		return;
	}

	for (int z = 0; z < p_height; z++) {
		for (int x = 0; x < p_width; x++, points++) {
			unsigned short height = points->m_Height;
			*p_out->GetVector() = Vector((float) ((x << level) + originX) * m_Scale.x, (float) height * m_Scale.y, (float) ((z << level) + originZ) * m_Scale.z);
			p_out->m_pCursor += p_out->m_Stride;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4cab90
void CreateMipVertex(sMapGrid* p_dst, sMapGrid* p_src, int p_x, int p_y)
{
	int kernel[9];
	int weights[9];
	sHMapPoint* points[9];
	int count = 0;
	int centre;

	kernel[0] = 1;
	kernel[1] = 2;
	kernel[2] = 1;
	kernel[3] = 2;
	kernel[4] = 4;
	kernel[5] = 2;
	kernel[6] = 1;
	kernel[7] = 2;
	kernel[8] = 1;
	centre = 1;
	int dx;
	int dy;
	for (dx = 0; dx < 3; dx++) {
		for (dy = 0; dy < 3; dy++) {
			int px = dx + -1 + p_x * 2;
			int py = dy + -1 + p_y * 2;
			if (px >= 0 && py >= 0 && px < p_src->m_Width && py < p_src->m_Height
				&& ((p_x != 0 && p_x != p_dst->m_Width - 1) || dx == 1)
				&& ((p_y != 0 && p_y != p_dst->m_Height - 1) || dy == 1)) {
				if (dx == 1 && dy == 1) {
					centre = count;
				}

				points[count] = &p_src->m_pData[p_src->m_Width * py + px];
				weights[count] = kernel[dy + dx * 3];
				count++;
			}

		}
	}

	InterpolateHMapPoints(&p_dst->m_pData[p_dst->m_Width * p_y + p_x], points, weights, count, centre);
}

// FUNCTION: LEGORACERS2 0x4cace0
void InterpolateHMapPoints(sHMapPoint* p_out, sHMapPoint** p_points, int* p_weights, int p_count, int p_centre)
{
	int sumHeight = 0;
	int total = 0;
	int sum2 = 0;
	int sum3 = 0;
	int sum4 = 0;
	int weighted0 = 0;
	int weighted1 = 0;
	int weighted2 = 0;
	int weighted3 = 0;

	for (int i = 0; i < p_count; i++) {
		int weight = p_weights[i];
		sHMapPoint* pt = p_points[i];
		total += weight;
		sumHeight += pt->m_Height * weight;
		sum2 += pt->m_NormalX * weight;
		sum3 += pt->m_NormalY * weight;
		sum4 += pt->m_NormalZ * weight;
		weighted0 += pt->m_bits.m_N0 * weight;
		weighted1 += pt->m_bits.m_N1 * weight;
		weighted2 += pt->m_bits.m_N2 * weight;
		weighted3 += pt->m_bits.m_N3 * weight;
	}

	p_out->m_Height = (unsigned short) (sumHeight / total);
	p_out->m_NormalX = (char) (sum2 / total);
	p_out->m_NormalY = (char) (sum3 / total);
	p_out->m_NormalZ = (char) (sum4 / total);
	p_out->m_bits.m_N0 = weighted0 / total;
	p_out->m_bits.m_N1 = weighted1 / total;
	p_out->m_bits.m_N2 = weighted2 / total;
	p_out->m_bits.m_N3 = weighted3 / total;
	p_out->m_Flags = (p_points[p_centre]->m_Flags ^ p_out->m_Flags) & 0x7f ^ p_points[p_centre]->m_Flags;
}

// FUNCTION: LEGORACERS2 0x4cae70
void InterpolateHMapHeights(unsigned short* p_out, const unsigned short* p_in, const int* p_weights, int p_count, int p_centre)
{
	int sum = 0;
	int total = 0;

	if (p_count > 0) {
		do {
			total += *p_weights;
			sum += *p_in * *p_weights;
			p_in++;
			p_weights++;
			p_count--;
		} while (p_count != 0);
	}

	*p_out = (unsigned short) (sum / total);
}

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x67b68c
sTerrainEdgeFlags g_TerrainNoEdges;

// FUNCTION: LEGORACERS2 0x4caeb0
void cTerrain2::CreateMipEdges()
{
	int i;
	for (i = 0; i < 4; i++) {
		sTerrainTile* tiles = m_pTiles;
		if (i + 1 >= m_numLodLevels) {
			break;
		}

		int width = tiles->m_Mip[i].m_Width;
		int height = tiles->m_Mip[i].m_Height;
		// Each tile's edge buffer holds four runs: the X edge (height entries), the Z edge (width entries) and the
		// same two again for the next mip. The Z edge starts at height; the fine pair (level entries) and the coarse pair
		// are width + height entries each, size in all.
		int level = width + height;
		int count = m_TileCount;
		int total = (width + height) * 2;
		int bytes = count * total * 2;
		int last = total - 1;
		int size = last + 1; // UNSURE-FORM: equals total; read back from the last index

		unsigned short* edges =
			(unsigned short*) cMemorySystem::GetMemorySys()->GetMemory(bytes, "Terrain Edge Mip Data");
		int tileIndex = 0;
		for (int x = 0; x < m_TilesX; x++) {
			for (int y = 0; y < m_TilesY; y++, tileIndex++) {
				sTerrainTile* tile = &m_pTiles[tileIndex];
				GetGridInfo(x, y);
				int lastEntry = tileIndex * size + last; // UNSURE-FORM: leftover local, never read
				sMapGrid* left = 0;
				sMapGrid* up = 0;
				if (x > 0) {
					left = &GetGridInfo(x - 1, y)->m_Mip[i];
				}

				if (y > 0) {
					up = &GetGridInfo(x, y - 1)->m_Mip[i];
				}

				sMapGrid* mip = &tile->m_Mip[i];
				mip->m_minZCoarseEdge = -1;
				mip->m_minXCoarseEdge = -1;
				mip->m_minZEdge = -1;
				mip->m_minXEdge = -1;
				mip->m_pEdges = &edges[tileIndex * size];
				mip->m_maxXEdge = 0;
				mip->m_maxZEdge = height;
				mip->m_maxXCoarseEdge = level;
				mip->m_maxZCoarseEdge = level + height;
				if (left) {
					mip->m_minXEdge = &left->m_pEdges[left->m_maxXEdge] - mip->m_pEdges;
					mip->m_minXCoarseEdge = &left->m_pEdges[left->m_maxXCoarseEdge] - mip->m_pEdges;
				}

				if (up) {
					mip->m_minZEdge = &up->m_pEdges[up->m_maxZEdge] - mip->m_pEdges;
					mip->m_minZCoarseEdge = &up->m_pEdges[up->m_maxZCoarseEdge] - mip->m_pEdges;
				}

				mip->CreateMipEdgeData(&tile->m_Mip[i + 1]);
			}
		}
	}

	m_numEdgeMips = i;
}

// FUNCTION: LEGORACERS2 0x4cb100
void sMapGrid::CreateMipEdgeData(sMapGrid* p_next)
{
	int i = 0;
	m_Flags.m_maxZ = 0;
	m_Flags.m_maxX = 0;
	m_Flags.m_minZ = 0;
	m_Flags.m_minX = 0;
	for (i = 0; i < m_Height; i++) {
		m_pEdges[m_maxXEdge + i] = m_pData[m_Width * (i + 1) - 1].m_Height;
	}

	for (i = 0; i < m_Width; i++) {
		m_pEdges[m_maxZEdge + i] = m_pData[(m_Height - 1) * m_Width + i].m_Height;
	}

	unsigned short* edge = m_pEdges + m_maxXCoarseEdge;
	for (i = 0; i < m_Height; i += 2) {
		short value = p_next->m_pData[(i / 2 + 1) * p_next->m_Width - 1].m_Height;
		edge[i] = value;
		if (i != 0 && i + 2 < m_Height) {
			edge[i] = value + 1;
		}
	}

	for (i = 1; i < m_Height; i += 2) {
		int weights[2];
		unsigned short pair[2];
		weights[0] = 1;
		weights[1] = 1;
		pair[0] = p_next->m_pData[(i / 2 + 1) * p_next->m_Width - 1].m_Height;
		pair[1] = p_next->m_pData[((i + 1) / 2 + 1) * p_next->m_Width - 1].m_Height;
		InterpolateHMapHeights(&edge[i], pair, weights, 2, 1);
		edge[i] = edge[i] + 1;
	}

	unsigned short* edge2 = m_pEdges + m_maxZCoarseEdge;
	for (i = 0; i < m_Width; i += 2) {
		short value = p_next->m_pData[(p_next->m_Height - 1) * p_next->m_Width + i / 2].m_Height;
		edge2[i] = value;
		if (i != 0 && i + 2 < m_Width) {
			edge2[i] = value + 1;
		}
	}

	for (i = 1; i < m_Width; i += 2) {
		int weights[2];
		unsigned short pair[2];
		int row = (p_next->m_Height - 1) * p_next->m_Width;
		weights[0] = 1;
		weights[1] = 1;
		pair[0] = p_next->m_pData[i / 2 + row].m_Height;
		pair[1] = p_next->m_pData[(i + 1) / 2 + row].m_Height;
		InterpolateHMapHeights(&edge2[i], pair, weights, 2, 1);
		edge2[i] = edge2[i] + 1;
	}
}

// FUNCTION: LEGORACERS2 0x4cb340
void sMapGrid::SetMipEdges(signed char* p_edges)
{
	sTerrainEdgeFlags* p_flags = (sTerrainEdgeFlags*) p_edges; // UNSURE-TYPE: PS2 takes signed char* (the four side flags)
	if (p_flags->m_All != m_Flags.m_All) {
		int i;
		unsigned short* src;
		char flag;

		flag = p_flags->m_minX;
		if (flag != m_Flags.m_minX) {
			int offset = m_minXEdge;
			if (flag != 0) {
				offset = m_minXCoarseEdge;
			}
			src = m_pEdges + offset;
			m_Flags.m_minX = flag;
			for (i = 0; i < m_Height; i++, src++) {
				m_pData[m_Width * i].m_Height = *src;
			}
		}

		flag = p_flags->m_maxX;
		if (flag != m_Flags.m_maxX) {
			int offset = m_maxXEdge;
			if (flag != 0) {
				offset = m_maxXCoarseEdge;
			}
			src = m_pEdges + offset;
			m_Flags.m_maxX = flag;
			for (i = 0; i < m_Height; i++, src++) {
				m_pData[m_Width * (i + 1) - 1].m_Height = *src;
			}
		}

		flag = p_flags->m_minZ;
		if (flag != m_Flags.m_minZ) {
			int offset = m_minZEdge;
			if (flag != 0) {
				offset = m_minZCoarseEdge;
			}
			src = m_pEdges + offset;
			m_Flags.m_minZ = flag;
			for (i = 0; i < m_Width; i++, src++) {
				m_pData[i].m_Height = *src;
			}
		}

		flag = p_flags->m_maxZ;
		if (flag != m_Flags.m_maxZ) {
			int offset = m_maxZEdge;
			if (flag != 0) {
				offset = m_maxZCoarseEdge;
			}
			src = m_pEdges + offset;
			m_Flags.m_maxZ = flag;
			for (i = 0; i < m_Width; i++, src++) {
				m_pData[(m_Height - 1) * m_Width + i].m_Height = *src;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4cb470
void cTerrain2::SetupMipDists()
{
	int count = m_TileCount;
	float diagonal = 0.0f;
	float flat = 0.0f;
	for (int i = 0; i < count; i++) {
		Vector d(
			m_pTiles[i].m_Corner[7].m_Pos.m_X - m_pTiles[i].m_Corner[0].m_Pos.m_X,
			m_pTiles[i].m_Corner[7].m_Pos.m_Y - m_pTiles[i].m_Corner[0].m_Pos.m_Y,
			m_pTiles[i].m_Corner[7].m_Pos.m_Z - m_pTiles[i].m_Corner[0].m_Pos.m_Z);
		float len = d.GetLength();
		if (diagonal < len) {
			diagonal = len;
		}

		d.y = 0.0f;
		len = d.GetLength();
		if (flat < len) {
			flat = len;
		}
	}

	m_unk0x1f4 = flat;
	float half = diagonal * 0.5f;
	m_TileDiagonal = diagonal;
	m_NegTileRadius = -half;
	SetupDynamicMipDists();
}

// FUNCTION: LEGORACERS2 0x4cb530
void cTerrain2::SetupDynamicMipDists()
{
	float size = cRenderer::Instance()->GetProjectedSize(max(m_Scale.x, m_Scale.z), 1.0f);
	int detail = cRenderer::Instance()->GetDetailLevel();
	float scale;
	if (detail >= 8) {
		scale = (detail - 8) * 30.0f + 68.0f; // 0x53156c (Lego Car.cpp)
	}
	else {
		scale = 68.0f - (8 - detail) * 8.0f;
	}

	float result = size / (2.0f / scale);
	float minimum = m_TileDiagonal * 0.5f;
	minimum = minimum * 1.1f;
	if (minimum > result) {
		result = minimum;
	}

	m_MipDistsSq[0] = result;
	float* dist = &m_MipDistsSq[1];
	int i = 3;
	do {
		i--;
		*dist = dist[-1] + dist[-1];
		dist++;
	} while (i != 0);

	i = 4;
	dist = m_MipDistsSq;
	do {
		i--;
		*dist = *dist * *dist;
		dist++;
	} while (i != 0);
}

// FUNCTION: LEGORACERS2 0x4cb630
sHMapPoint* cTerrain2::GetHeightmapPoint(int p_x, int p_y) const
{
	sTerrainTile* tile = GetHeightMapGrid(p_x, p_y);
	sMapGrid* mip = &tile->m_Mip[0];
	int dx = p_x - tile->m_OriginX;
	int dy = p_y - tile->m_OriginY;
	mip->SetMipEdges((signed char*) &g_TerrainNoEdges);
	return &mip->m_pData[mip->m_Width * dy + dx];
}

// FUNCTION: LEGORACERS2 0x4cb680
sTerrainTile* cTerrain2::GetHeightMapGrid(int p_x, int p_y) const
{
	int tx = m_TilesX * p_x / m_Width;
	return &m_pTiles[tx * m_TilesY + m_TilesY * p_y / m_Height];
}

// The surface under a sphere, blended from the texture layers of the cells it covers (cAtomPhysics virtual).
// FUNCTION: LEGORACERS2 0x4cb6d0
void cTerrain2::GetSurfacePropsAtPos(sPhysicalSurfaceProps& p_out, const Vector& p_pos, float p_radius)
{
	Vector local = p_pos;
	Vector* origin = cObject::pPhysicsObject->GetPosition();
	local.x = local.x - origin->x;
	local.y = local.y - origin->y;
	local.z = local.z - origin->z;
	local.TransposedMatMul(*cObject::pPhysicsObject->GetRotationMat());
	int xMin, zMin, xMax, zMax;
	if (GetTerrainCoverage(local, p_radius, xMin, zMin, xMax, zMax) != 0) {
		GetSurfacePropsCoverage(xMin, zMin, xMax, zMax, p_out);
	}
}

// FUNCTION: LEGORACERS2 0x4cb780
void cTerrain2::GetSurfacePropsCoverage(int p_xMin, int p_zMin, int p_xMax, int p_zMax, sPhysicalSurfaceProps& p_out)
{
	float nx = 0.0f;
	float ny = 0.0f;
	float nz = 0.0f;
	float red = 0.0f;
	float green = 0.0f;
	float blue = 0.0f;
	int bestId = 0;
	float flagSet0 = 0.0f;
	float flagSet1 = 0.0f;
	float flagClear0 = 0.0f;
	float flagClear1 = 0.0f;
	float total = 0.0f;
	float best = -1.0f;
	for (int x = p_xMin; x <= p_xMax; x++) {
		for (int z = p_zMin; z <= p_zMax; z++) {
			sHMapPoint* point = GetHeightmapPoint(x, z);
			sTerrainTile* tile = GetHeightMapGrid(x, z);
			for (int i = 0; i < 4; i++) {
				int layer = tile->m_Layers[i];
				if (layer == -1) {
					break;
				}

				unsigned int nibble;
				switch (i) {
				case 0:
					nibble = point->m_bits.m_N0;
					break;
				case 1:
					nibble = point->m_bits.m_N1;
					break;
				case 2:
					nibble = point->m_bits.m_N2;
					break;
				case 3:
					nibble = point->m_bits.m_N3;
				}

				float weight = (float) (int) nibble;
				total = weight + total;
				sPhysicalSurfaceProps* surface = ((cSurfaceManagerBase*) cSurfaceManagerBase::pSurfaceManager)->GetpSurface(m_SurfacePropsCoverage[layer]);
				nx = weight * surface->m_Grip + nx;
				ny = weight * surface->m_unk0x04 + ny;
				nz = weight * surface->m_EffectScale + nz;
				red = (float) surface->m_Colour.Red * weight + red;
				green = (float) surface->m_Colour.Green * weight + green;
				blue = (float) surface->m_Colour.Blue * weight + blue;
				if (surface->m_FlagsWord & 1) {
					flagSet0 = weight + flagSet0;
				}
				else {
					flagClear0 = weight + flagClear0;
				}

				if (surface->m_FlagsWord & 2) {
					flagSet1 = weight + flagSet1;
				}
				else {
					flagClear1 = weight + flagClear1;
				}

				if (weight > best) {
					best = weight;
					bestId = surface->m_Type;
				}
			}
		}
	}

	if (total < 0.0001f) {
		p_out = sPhysicalSurfaceProps();
		return;
	}

	float inv = 1.0f / total;
	p_out.m_Grip = inv * nx;
	p_out.m_unk0x04 = inv * ny;
	p_out.m_EffectScale = inv * nz;
	p_out.m_Colour.Red = (unsigned char) FloatToInt(inv * red);
	p_out.m_Colour.Green = (unsigned char) FloatToInt(inv * green);
	p_out.m_Colour.Blue = (unsigned char) FloatToInt(inv * blue);
	p_out.m_Type = (short) bestId;
	p_out.m_flags.m_Bit0 = (flagSet0 > flagClear0);
	p_out.m_flags.m_Bit1 = (flagSet1 > flagClear1);
}

// FUNCTION: LEGORACERS2 0x4cbaa0
void cTerrain2::GetSurfaceProps(cTGABitmap* p_image, int p_index, int p_value)
{
	int tilesX = m_TilesX;
	int width = p_image->GetWidth();
	int cellWidth = (width - 1) / tilesX;
	int cellHeight = (p_image->GetHeight() - 1) / m_TilesY;
	int col = p_index % tilesX;
	int row = p_index / tilesX;
	// GetMipMapData(0): its single-level test remains as a dead compare.
	unsigned char* dst = p_image->GetMipMapData(0) + p_image->GetWidth() * col * cellHeight + row * cellWidth;
	for (int y = 0; y < cellHeight; y++) {
		if (cellWidth > 0) {
			memset(dst, p_value, cellWidth);
		}
		dst += p_image->GetWidth();
	}
}

// FUNCTION: LEGORACERS2 0x4cbb50
int AddHeightAndOffset(const unsigned short& p_height, short p_offset)
{
	int sum = p_height + p_offset;
	if (sum < 0) {
		return 0;
	}

	if (sum > 0xffff) {
		sum = 0xffff;
	}

	return sum;
}

// FUNCTION: LEGORACERS2 0x4cbb80
void cTerrain2::ApplyOffsetHeights()
{
	sFileName path;
	m_Dir.GetFileName(path, "ModData.hmd");
	if (m_UseTempModData != 0) {
		path.MakeNameTemporary();
	}

	int size = m_Width * m_Height * 2;
	m_pHeightMods = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemory(size, "Terrain Mod Data");
	int result = 1;
	cFile file(path.Name, tFileRead, &result);
	if (result != 0) {
		file.Read(m_pHeightMods, size, 1);
		int x = 0;
		if (m_Width > 0) {
			do {
				int y = 0;
				if (m_Height > 0) {
					do {
						unsigned short* point;
						point = &m_pPoints[m_Width * y + x].m_Height;
						unsigned short value = m_pHeightMods[m_Width * y + x];
						*point = (unsigned short) AddHeightAndOffset(*point, value);
						y++;
					} while (y < m_Height);
				}

				x++;
			} while (x < m_Width);
		}
	}
	else {
		if (cApplication::GetApp()->IsEditor()) {
			unsigned short* p = m_pHeightMods;
			int x = 0;
			if (m_Width > 0) {
				do {
					int y = 0;
					if (m_Height > 0) {
						do {
							*p = 0;
							p++;
							y++;
						} while (y < m_Height);
					}

					x++;
				} while (x < m_Width);
			}
		}
	}

	if (!cApplication::GetApp()->IsEditor()) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pHeightMods);
		m_pHeightMods = 0;
	}
}

// Brightness (mean of the colour channels) scaled by alpha, 0..1.
inline float Coverage(const sTgaRgba& p_colour)
{
	return ((float) (p_colour.m_B + p_colour.m_G + p_colour.m_R) * (1.0f / 765.0f)) * ((float) p_colour.m_A * (1.0f / 255.0f));
}

// FUNCTION: LEGORACERS2 0x4cbd10
void cTerrain2::GetTerrainHoles()
{
	sFileName path;
	m_Dir.GetFileName(path, "newholes.tga");
	if (m_UseTempHoles != 0) {
		path.MakeNameTemporary();
	}

	cTGABitmap image;
	if (image.LoadFile(path.Name, 0) == 0) {
		int x = 0;
		if (m_Width > 0) {
			do {
				int y = 0;
				if (m_Height > 0) {
					do {
						sHMapPoint* point = &m_pPoints[m_Width * y + x];
						point->m_Flags &= 0x7e;
						y++;
					} while (y < m_Height);
				}

				x++;
			} while (x < m_Width);
		}
	}
	else {
		int gridWidth = m_Width;
		int xScale = (gridWidth - 1) / image.GetWidth();
		int gridHeight = m_Height;
		int yScale = (gridHeight - 1) / image.GetHeight();
		if (xScale == 8) {
			m_HoleMaxLevel = 3;
		}
		else if (xScale == 4) {
			m_HoleMaxLevel = 2;
		}
		else if (xScale == 2) {
			m_HoleMaxLevel = 1;
		}

		int x = 0;
		if (gridWidth > 0) {
			do {
				int y = 0;
				if (gridHeight > 0) {
					do {
						sHMapPoint* point = &m_pPoints[m_Width * y + x];
						if (x == 0 || y == 0) {
							point->m_Flags &= 0x7e;
						}
						else {
							if (Coverage(image.GetPixelRGBA((x - 1) / xScale, (y - 1) / yScale)) < 0.5f) {
								point->m_Flags &= 0x7e;
							}
							else {
								point->m_Flags |= 0x81;
							}
						}

						gridHeight = m_Height;
						y++;
					} while (y < gridHeight);
				}

				x++;
			} while (x < m_Width);
		}
	}
}

// Writes TerrData.tdf: the pre-computed terrain (mip data, tile table, vertex buffers).
// FUNCTION: LEGORACERS2 0x4cbf30
void cTerrain2::WriteTerrainData()
{
	int levelData[4];
	sFileName path;
	m_Dir.GetFileName(path, "TerrData.tdf");
	cFile file(path.Name, tFileWrite, 0);

	int magic = 0x31464454;
	file.Write(&magic, 4);
	file.Write(&m_numTexLayers, 4);
	file.Write(&m_Width, 4);
	file.Write(&m_Height, 4);
	float ratio = m_Scale.y / m_BaseScale.y;
	file.Write(&ratio, 4);
	file.Write(&m_numMips, 4);
	file.Write(&m_numLodLevels, 4);
	file.Write(&m_numEdgeMips, 4);

	memset(levelData, 0, sizeof(levelData));
	levelData[0] = (int) m_pMip0Data;
	file.Write(m_pMip0Data, ((m_Height / m_TilesY) + 1) * ((m_Width / m_TilesX) + 1) * m_TileCount * 8);

	int i;
	for (i = 1; i < m_numMips; i++) {
		sMapGrid* prev = &m_pTiles->m_Mip[i - 1];
		void* data = m_pTiles->m_Mip[i].m_pData;
		levelData[i] = (int) data;
		file.Write(data, (((prev->m_Height - 1) / 2 + 1) * ((prev->m_Width - 1) / 2 + 1)) * m_TileCount * 8);
	}

	int edgeData[4];
	memset(edgeData, 0, sizeof(edgeData));
	for (i = 0; i < 4; i++) {
		if (i + 1 >= m_numLodLevels) {
			break;
		}

		sTerrainTile* tiles = m_pTiles;
		edgeData[i] = (int) tiles->m_Mip[i].m_pEdges;
		file.Write(tiles->m_Mip[i].m_pEdges, (tiles->m_Mip[i].m_Height + tiles->m_Mip[i].m_Width) * m_TileCount * 4);
	}

	int j;
	int t;
	for (j = 0; j < m_numLodLevels; j++) {
		int edges = edgeData[j];
		int data = levelData[j];
		sTerrainTile* tiles = m_pTiles;
		for (t = 0; t < m_TileCount; t++) {
			sMapGrid& mip = tiles[t].m_Mip[j]; // UNSURE-REF: reference local reproduces original order; author intent unverified
			*(int*) &mip.m_pData -= data;
			*(int*) &mip.m_pEdges -= edges;
		}
	}

	file.Write(m_pTiles, m_TileCount * 0x120);

	for (j = 0; j < m_numLodLevels; j++) {
		int edges = edgeData[j];
		int data = levelData[j];
		sTerrainTile* tiles = m_pTiles;
		for (t = 0; t < m_TileCount; t++) {
			sMapGrid& mip = tiles[t].m_Mip[j]; // UNSURE-REF: reference local reproduces original order; author intent unverified
			*(int*) &mip.m_pData += data;
			*(int*) &mip.m_pEdges += edges;
		}
	}

	int base = (int) m_pTiles;
	for (j = 0; j < m_TileCount; j++) {
		((int*) m_ppTextureOrder)[j] -= base;
	}

	file.Write(m_ppTextureOrder, m_TileCount << 2);

	base = (int) m_pTiles;
	for (j = 0; j < m_TileCount; j++) {
		((int*) m_ppTextureOrder)[j] += base;
	}

	sTerrainMeshSlot* slot = m_Meshes;
	for (j = 0x100; j != 0; j--) {
		cVertexBuffer* vb = slot->m_Mesh.pVertexBuffer;
		vb->SetVertex(0);
		int v = 0;
		if (vb->GetNumVertices() > 0) {
			do {
				file.Write(vb->GetVector(), 0xc);
				file.Write(vb->GetNormal(), 0xc);
				file.Write(vb->GetTextureCoord(0), 8);
				vb->SetNextVertex();
				v++;
			} while (v < vb->GetNumVertices());
		}

		slot++;
	}
}

// Loads TerrData.tdf (the file written by WriteTerrainData) and builds the tiles and the meshes from it.
// FUNCTION: LEGORACERS2 0x4cc300
void cTerrain2::ReadTerrainData()
{
	int levelData[4];
	int k;
	for (k = 0; k < 4; k++) {
		levelData[k] = 0;
	}
	sFileName path;
	m_Dir.GetFileName(path, "TerrData.tdf");
	cFile file(path.Name, tFileRead, 0);

	int magic = 0;
	file.Read(&magic, 4, 1);
	file.Read(&m_numTexLayers, 4, 1);
	file.Read(&m_Width, 4, 1);
	file.Read(&m_Height, 4, 1);
	m_HalfWidth = (float) (m_Width >> 1);
	m_HalfHeight = (float) (m_Height >> 1);
	m_TileW = (m_Width - 1) / m_TilesX + 1;
	m_TileH = (m_Height - 1) / m_TilesY + 1;
	float ratio;
	file.Read(&ratio, 4, 1);
	m_BaseScale = m_Scale;
	m_Scale.y = ratio * m_Scale.y;
	m_invScale.y = 1.0f / m_Scale.y;
	file.Read(&m_numMips, 4, 1);
	file.Read(&m_numLodLevels, 4, 1);
	file.Read(&m_numEdgeMips, 4, 1);

	int tilesSize = m_TileCount * 0x120;
	m_pTiles = new sTerrainTile[m_TileCount];

	int mip0Size = ((m_Height / m_TilesY) + 1) * ((m_Width / m_TilesX) + 1) * m_TileCount * 8;
	m_pMip0Data = cMemorySystem::GetMemorySys()->GetMemory(mip0Size, "Mip0 sHMapPoint Data - loaded");
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_ppTextureOrder = (sTerrainTile**) mm->GetMemory(m_TileCount * 4, "Texture ordering for terrain - loaded");

	int w = m_Width / m_TilesX + 1;
	int h = m_Height / m_TilesY + 1;
	for (k = 1; k < m_numMips; k++) {
		w = (w - 1) / 2 + 1;
		h = (h - 1) / 2 + 1;
		int size = m_TileCount * h * w * 8;
		levelData[k] = (int) cMemorySystem::GetMemorySys()->GetMemory(size, "MipX sHMapPoint Data - loaded");
	}

	levelData[0] = (int) m_pMip0Data;
	file.Read(m_pMip0Data, mip0Size, 1);

	w = m_Width / m_TilesX + 1;
	h = m_Height / m_TilesY + 1;
	for (k = 1; k < m_numMips; k++) {
		w = (w - 1) / 2 + 1;
		h = (h - 1) / 2 + 1;
		file.Read((void*) levelData[k], m_TileCount * h * w * 8, 1);
	}

	int edgeData[4];
	for (k = 0; k < 4; k++) {
		edgeData[k] = 0;
	}
	w = m_Width / m_TilesX;
	h = m_Height / m_TilesY;
	w++;
	h++;
	for (k = 0; k < 4; k++) {
		if (k + 1 >= m_numLodLevels) {
			break;
		}
		int size = (w + h) * m_TileCount * 4;
		void* edges = cMemorySystem::GetMemorySys()->GetMemory(size, "Terrain Edge Mip Data - loaded");
		edgeData[k] = (int) edges;
		file.Read(edges, size, 1);
		w = (w - 1) / 2 + 1;
		h = (h - 1) / 2 + 1;
	}

	file.Read(m_pTiles, tilesSize, 1);

	int j;
	for (j = 0; j < m_numLodLevels; j++) {
		int edges = edgeData[j];
		int data = levelData[j];
		sTerrainTile* tile = m_pTiles;
		for (int t = 0; t < m_TileCount; t++) {
			sMapGrid* mip = &tile[t].m_Mip[j];
			*(int*) &mip->m_pData += data;
			*(int*) &mip->m_pEdges += edges;
		}
	}

	file.Read(m_ppTextureOrder, m_TileCount * 4, 1);
	int base = (int) m_pTiles;
	for (j = 0; j < m_TileCount; j++) {
		((int*) m_ppTextureOrder)[j] += base;
	}

	CreateMip4Accels(&file);
}

// FUNCTION: LEGORACERS2 0x4cc7b0
int cTerrain2::DataFileExists()
{
	sFileName path;
	m_Dir.GetFileName(path, "TerrData.tdf");
	return cFile::FileExists(path.Name);
}
