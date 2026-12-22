#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Terrain/Sea.h"
#include "Engine/Render/Primitive Buffer.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain Oclusion.h"

#include "Engine/Core/Memory.h"
#include "Engine/Render/Texture UV.h"
#include <math.h>


// VC6 leaks the variable of a for loop into the enclosing scope.
#define for if (0) {} else for

// Compilation unit 0x4fdd20 - 0x4ff8f0. 0x4fdd10 / 0x4fdd20 (the TWOPI initialiser from maths.h),
// 0x4ff840 (destructor of the static in CreateRequiredGrids) and 0x4ff850 / 0x4ff860 (initialiser of
// gRegisterSea) are compiler-generated and not annotated.


// Writes one vertex at the write cursor: position, colour, texture coordinates. The caller advances the cursor.
static inline void AddVertex(cSea* p_sea, const Vector& p_pos, const cTextureUV& p_uv)
{
	*(Vector*) p_sea->m_pVertexCursor = p_pos;
	cBGRA* colour = (cBGRA*) (p_sea->m_pVertexCursor + p_sea->m_ColourOffset);
	*colour = p_sea->m_VertexColour;
	cTextureUV* uv = (cTextureUV*) (p_sea->m_pVertexCursor + p_sea->m_UvOffset);
	*uv = p_uv;
}

// FUNCTION: LEGORACERS2 0x4fdd30
cSea::cSea(sInitSea* p_desc)
	: cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
	m_pCells = 0;
	m_CellCount = 0;
	m_pRenderGroup = 0;
	m_pTerrain = 0;
}

// FUNCTION: LEGORACERS2 0x4fde10
void cSea::InitialiseObject()
{
	cMaterialProps material;

	cObject::InitialiseObject();
	m_WavePhase = 0.0f;
	m_FadeDepth = 2.0f;
	m_VertexColour.FUN_inline_SetRGBA(m_Desc.m_Colour);
	m_VertexColour.Alpha = 0xff;
	m_DepthFadeEnabled = 1;
	m_OuterGrid.m_Columns = 3;
	m_OuterGrid.m_Rows = 3;
	if (gpRenderer->GetDetailLevel() <= 2) {
		m_InnerGrid.m_Columns = 3;
		m_InnerGrid.m_Rows = 3;
		m_DepthFadeEnabled = 0;
	}
	else {
		m_InnerGrid.m_Columns = 9;
		m_InnerGrid.m_Rows = 9;
	}

	m_OuterGrid.m_Vertices = m_OuterGrid.m_Columns * m_OuterGrid.m_Rows;
	m_InnerGrid.m_Vertices = m_InnerGrid.m_Columns * m_InnerGrid.m_Rows;
	m_OuterGrid.m_Indices = (m_OuterGrid.m_Columns * 2 + 1) * (m_OuterGrid.m_Rows - 1);
	m_InnerGrid.m_Indices = (m_InnerGrid.m_Columns * 2 + 1) * (m_InnerGrid.m_Rows - 1);
	m_OuterGrid.m_Step =
		sPoint(1.0f / (float) (m_OuterGrid.m_Columns - 1), 1.0f / (float) (m_OuterGrid.m_Rows - 1));
	m_InnerGrid.m_Step =
		sPoint(1.0f / (float) (m_InnerGrid.m_Columns - 1), 1.0f / (float) (m_InnerGrid.m_Rows - 1));
	m_numBatchVertices = 0;
	m_maxBatchVertices = m_InnerGrid.m_Vertices * 16;
	m_numBatchIndices = 0;
	m_maxBatchIndices = m_InnerGrid.m_Indices * 16;
	m_TextureScale = 0.015625f;
	CreateRequiredGrids();

	material.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.0f; // PORT: unset in the original; zero draws as it does
	material.m_TransparencyType = tAdditiveAlpha;
	cRenderer* renderer;
	m_MaterialIndex = gpRenderer->LoadMaterial(material, 1);
	m_Texture2Index = -1;
	m_TextureIndex = -1;
	m_TextureIndex = gpRenderer->LoadTexture(m_Desc.m_Texture.Name, tMapTypeBase, -1, 1, 1);
	if (m_Desc.m_Texture2.Name[0]) {
		m_Texture2Index = gpRenderer->LoadTexture(m_Desc.m_Texture2.Name, tMapTypeAdd, m_TextureIndex, 1, 1);
	}

	m_pRenderGroup = new cRenderGroup;
	m_pRenderGroup->FUN_inline_SetMaterial(m_MaterialIndex);
	m_pRenderGroup->FUN_inline_SetNumPrims(0);
	m_pRenderGroup->FUN_inline_SetNumVertices(0);
	renderer = gpRenderer;
	m_pRenderGroup->FUN_inline_SetVertices(renderer->CreateVertexBuffer(0xd, m_maxBatchVertices, 1, 1));
	renderer = gpRenderer;
	m_pRenderGroup->FUN_inline_SetIndices(renderer->CreatePrimitiveBuffer(tTriangleStripPrimitive, m_maxBatchIndices));
	m_pRenderGroup->FUN_inline_GetLayers()->FUN_inline_Reset(1);
	m_pRenderGroup->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, m_TextureIndex, 0, 3);
	if (m_Texture2Index != -1) {
		m_pRenderGroup->FUN_inline_GetLayers()->FUN_inline_AddLayer(4, m_Texture2Index, 0, 3);
	}

	m_pRenderGroup->FUN_inline_SetFlag(0x40);
	renderer = gpRenderer;
	renderer->FinaliseRenderGroup(*m_pRenderGroup);
	m_pVertexBuffer = m_pRenderGroup->FUN_inline_GetVertices();
	m_pIndexBuffer = m_pRenderGroup->FUN_inline_GetIndices();
	cVertexBuffer* vb = m_pVertexBuffer;
	int colourEnd = vb->GetColourOffset();
	int start = vb->GetVectorOffset();
	vb = m_pVertexBuffer;
	m_ColourOffset = colourEnd - start;
	int uvEnd = vb->GetTextureCoordsOffset();
	start = vb->GetVectorOffset();
	m_UvOffset = uvEnd - start;
	m_VertexSize = m_pVertexBuffer->GetVertexSize();
	if (m_pVertexBuffer->Open(0, 1, 0, 0) == 1) {
		m_pVertexBuffer->SetVertex(0);
		m_pVertexBuffer->SetColour(m_VertexColour);
		m_VertexColour = *m_pVertexBuffer->GetColour();
		m_pVertexBuffer->Close(0);
	}

	UpdateObject(0.0f);
}

// FUNCTION: LEGORACERS2 0x4fe320
void cSea::ShutDownObject()
{
	cRenderGroup* mesh = m_pRenderGroup;
	if (mesh) {
		delete mesh;
		m_pRenderGroup = 0;
	}

	gpRenderer->UnloadTexture(m_Texture2Index, 1);
	gpRenderer->UnloadTexture(m_TextureIndex, 1);
	gpRenderer->UnloadMaterial(m_MaterialIndex);
	if (m_pCells) {
		delete m_pCells;
		m_pCells = 0;
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4fe3b0
int cSea::UpdateObject(float p_time)
{
	float phase = cAtomPhysics::Physics30FPSRatio * 0.02f + m_WavePhase;
	m_WavePhase = phase;
	if (phase > g_pi + g_pi) {
		m_WavePhase = phase - (g_pi + g_pi);
	}

	m_WaveHeight = (float) (sin((double) m_WavePhase) * m_Desc.m_Depth);
	m_TextureScroll.m_X = sinf(m_WavePhase) * 0.075f;
	m_TextureScroll.m_Y = sinf(m_WavePhase + 1.0f) * 0.15f;
	return 0;
}

// FUNCTION: LEGORACERS2 0x4fe440
void cSea::Render()
{
	if (m_pTerrain) {
		cRenderCache* sub = gpRenderer->Caches[0];
		cRenderer* renderer = gpRenderer;
		renderer->Caches[0]->Add(tGenericObject, 0, this, (sub->m_TableSize - 3) << sub->m_Shift);
	}
}

// FUNCTION: LEGORACERS2 0x4fe480
void cSea::RenderDirectly(void* p_a)
{
	cTerrain2* terrain = m_pTerrain;
	sTerrainFreed* shell = terrain->m_pOcclusion;
	m_numBatchVertices = 0;
	m_numBatchIndices = 0;
	m_pVertexBuffer->SetDirectAccess(1);
	m_pIndexBuffer->SetDirectAccess(1);
	m_pVertexBuffer->Open(0, 0, 1, 0);
	m_pIndexBuffer->Open(0, 0, 1);
	cVertexBuffer* vb = m_pVertexBuffer;
	m_pVertexCursor = vb->GetVertexOffset(0) + vb->GetVectorOffset();
	m_pIndexCursor = m_pIndexBuffer->m_pVertexIndices;
	if (shell) {
		cSeaGrid* cell;
		int i;
		for (i = 0, cell = m_pCells; i < m_numCells; i++, cell++) {
			unsigned int hidden = 0xffffffff;
			if (cell->m_flags & 0x20) {
				for (int j = 0; j < 4; j++) {
					hidden &= shell->GetTerrainGridVisibility((j & 1) + cell->m_tileX, (j >> 1) + cell->m_tileY);
				}

				if ((hidden & 6) == 0) {
					RenderGrid(cell);
				}
			}
			else {
				RenderGrid(cell);
			}
		}
	}
	else {
		cSeaGrid* cell;
		int i;
		for (i = 0, cell = m_pCells; i < m_numCells; i++, cell++) {
			RenderGrid(cell);
		}
	}

	FlushVertexBatch();
	m_pIndexBuffer->Close(1, 0);
	m_pVertexBuffer->Close(1);
	m_pIndexBuffer->SetDirectAccess(0);
	m_pVertexBuffer->SetDirectAccess(0);
}

// FUNCTION: LEGORACERS2 0x4fe600
void cSea::FlushVertexBatch()
{
	if (m_numBatchIndices > 0) {
		m_pIndexBuffer->Close(1, 0);
		m_pVertexBuffer->Close(1);
		m_pRenderGroup->FUN_inline_SetNumVertices(m_numBatchVertices);
		m_pRenderGroup->FUN_inline_SetNumPrims(m_numBatchIndices - 3);
		Matrix* matrix = m_pTerrain->cObject::pPhysicsObject->GetRotationMat();
		gpRenderer->SetWorldMatrix(matrix, m_pTerrain->GetPosition());
		gpRenderer->ProcessAndRenderGeometry(*m_pRenderGroup);
		m_pVertexBuffer->Open(0, 0, 1, 0);
		m_pIndexBuffer->Open(0, 0, 1);
	}

	m_numBatchVertices = 0;
	m_numBatchIndices = 0;
	m_pVertexCursor = m_pVertexBuffer->GetVertexOffset(0) + m_pVertexBuffer->GetVectorOffset();
	m_pIndexCursor = m_pIndexBuffer->m_pVertexIndices;
}

// FUNCTION: LEGORACERS2 0x4fe700
void cSea::RenderGrid(cSeaGrid* p_cell)
{
	int type = p_cell->m_type;
	sSeaGrid* grid;
	int row;
	int column;
	int alpha;
	if (type == 0) {
		grid = &m_InnerGrid;
	}
	else {
		grid = &m_OuterGrid;
	}

	if (m_numBatchVertices + grid->m_Vertices > m_maxBatchVertices) {
		FlushVertexBatch();
	}
	else if (m_numBatchIndices + 2 + grid->m_Indices > m_maxBatchIndices) {
		FlushVertexBatch();
	}

	Vector pos;
	Vector step;
	int columns = grid->m_Columns;
	int addIndices = grid->m_Indices;
	int addVertices = grid->m_Vertices;
	pos.y = m_WaveHeight + m_Desc.m_Level;
	pos.z = p_cell->m_pos.m_Z;
	cTextureUV cellUv = p_cell->m_uv;
	step.x = p_cell->m_size.m_X * grid->m_Step.m_X;
	step.y = p_cell->m_size.m_Z * grid->m_Step.m_Y;
	cellUv.U += m_TextureScroll.m_X;
	cTextureUV uv;
	uv.V = cellUv.V + m_TextureScroll.m_Y;
	cTextureUV duv;
	duv.U = step.x * m_TextureScale;
	duv.V = step.y * m_TextureScale;
	if (type < 2) {
		if (p_cell->m_flags & 0x10) {
			int tileX = p_cell->m_tileX;
			int tileY = p_cell->m_tileY;
			int halfColumns = columns >> 1;
			int halfRows = grid->m_Rows >> 1;
			int stride = m_pTerrain->GetGridInfo(0, 0)->m_Mip[2].m_Width;
			for (int pass = 0; pass < 2; pass++) {
				sHMapPoint* heights[2];
				sMapGrid* mip = &m_pTerrain->GetGridInfo(tileX, tileY + pass)->m_Mip[2];
				heights[0] = (sHMapPoint*) mip->m_pData;
				mip = &m_pTerrain->GetGridInfo(tileX + 1, tileY + pass)->m_Mip[2];
				heights[1] = (sHMapPoint*) mip->m_pData;
				for (row = 0; row < halfRows; row++) {
					pos.x = p_cell->m_pos.m_X;
					uv.U = cellUv.U;
					for (int half = 0; half < 2; half++, halfColumns++) {
						sHMapPoint* line = &heights[half][row * stride];
						for (column = halfColumns; column > 0; column--, line++) {
							float depth = pos.y - (float) line->m_Height * m_TerrainHeightScale;
							if (((unsigned int&) depth & 0x80000000) != 0) {
								m_VertexColour.Alpha = 0x40;
							}
							else if (depth > m_FadeDepth) {
								m_VertexColour.Alpha = 0xff;
							}
							else {
								// Keep the literal: it is shared with Overlay.cpp's pulse constant.
								float scaled = depth * 95.0f;
								alpha = FloatToInt(scaled);
								m_VertexColour.Alpha = (char) alpha + 0x40;
							}

							AddVertex(this, pos, uv);
							pos.x += step.x;
							uv.U += duv.U;
							m_pVertexCursor += m_VertexSize;
						}
					}

					halfColumns -= 2;
					pos.z += step.y;
					uv.V += duv.V;
				}

				halfRows++;
			}
		}
		else {
			m_VertexColour.Alpha = 0xff;
			for (row = grid->m_Rows; row > 0; row--) {
				pos.x = p_cell->m_pos.m_X;
				uv.U = cellUv.U;
				for (column = columns; column > 0; column--) {
					AddVertex(this, pos, uv);
					pos.x += step.x;
					uv.U += duv.U;
					m_pVertexCursor += m_VertexSize;
				}

				pos.z += step.y;
				uv.V += duv.V;
			}
		}
	}
	else {
		int left = p_cell->m_colour[0] << 16;
		int right = p_cell->m_colour[1] << 16;
		int dLeft = FloatToInt((float) ((p_cell->m_colour[2] - p_cell->m_colour[0]) << 16) * grid->m_Step.m_Y);
		int dRight = FloatToInt((float) ((p_cell->m_colour[3] - p_cell->m_colour[1]) << 16) * grid->m_Step.m_Y);
		for (row = grid->m_Rows; row > 0; row--) {
			pos.x = p_cell->m_pos.m_X;
			uv.U = cellUv.U;
			alpha = left;
			int dAlpha = FloatToInt((float) (right - left) * grid->m_Step.m_X);
			for (column = columns; column > 0; column--) {
				m_VertexColour.Alpha = (unsigned char) (alpha >> 16);
				AddVertex(this, pos, uv);
				pos.x += step.x;
				alpha += dAlpha;
				uv.U += duv.U;
				m_pVertexCursor += m_VertexSize;
			}

			pos.z += step.y;
			left += dLeft;
			right += dRight;
			uv.V += duv.V;
		}
	}

	unsigned short index = (unsigned short) m_numBatchVertices;
	unsigned short other = columns + index;
	if (m_numBatchIndices != 0) {
		*m_pIndexCursor = m_pIndexCursor[-1];
		m_pIndexCursor++;
		*m_pIndexCursor = index;
		m_pIndexCursor++;
		addIndices += 2;
	}

	for (int strips = (grid->m_Rows - 1) >> 1; strips > 0; strips--) {
		for (column = columns; column > 0; column--) {
			*m_pIndexCursor = index;
			m_pIndexCursor++;
			index++;
			*m_pIndexCursor = other;
			m_pIndexCursor++;
			other++;
		}

		*m_pIndexCursor = m_pIndexCursor[-1];
		m_pIndexCursor++;
		unsigned short top = other - 1;
		unsigned short back = columns + top;
		for (column = columns; column > 0; column--) {
			*m_pIndexCursor = top;
			m_pIndexCursor++;
			top--;
			*m_pIndexCursor = back;
			m_pIndexCursor++;
			back--;
		}

		*m_pIndexCursor = m_pIndexCursor[-1];
		m_pIndexCursor++;
		index = back + 1;
		other = columns + index;
	}

	m_numBatchVertices += addVertices;
	m_numBatchIndices += addIndices;
}

// FUNCTION: LEGORACERS2 0x4fed90
void cSea::CreateRequiredGrids()
{
	float low = m_Desc.m_Level - m_Desc.m_Depth;
	m_numSkirtCells = 0;
	m_numEdgeCells = 0;
	float top = m_Desc.m_Depth + m_Desc.m_Level;
	m_numInnerCells = 0;
	m_numCells = 0;
	if (m_Desc.m_TerrainName.Name[0]) {
		m_pTerrain = (cTerrain2*) cObject::GetcObject(m_Desc.m_TerrainName, 1, 0);
		if (m_pTerrain) {
			int tilesX = m_pTerrain->m_TilesX >> 1;
			int tilesY = m_pTerrain->m_TilesY >> 1;
			unsigned int* list =
				(unsigned int*) cMemorySystem::GetMemorySys()->GetMemoryHigh(tilesY * tilesX * 4, "Sea level testing");
			sTerrainFreed* shell = m_pTerrain->m_pOcclusion;
			float seaTop = top + m_pTerrain->GetPosition()->y;
			sTerrainTile* tile;
			m_TerrainHeightScale = m_pTerrain->m_Scale.y;

			// The tiles (in steps of two) that have a corner below the top of the waves.
			int i;
			int j;
			for (j = 0; j < m_pTerrain->m_TilesY; j += 2) {
				for (i = 0; i < m_pTerrain->m_TilesX; i += 2) {
					int found = 0;
					for (int dy = 0; dy < 2; dy++) {
						for (int dx = 0; dx < 2; dx++) {
							tile = m_pTerrain->GetGridInfo(dx + i, dy + j);
							for (int k = 0; k < 8; k++) {
								if (tile->m_Corner[k].m_Pos.m_Y < top) {
									list[m_numInnerCells] = j << 16 | i;
									m_numInnerCells++;
									found = 1;
									break;
								}
							}

							if (found) {
								break;
							}
						}

						if (found) {
							break;
						}
					}
				}
			}

			tilesY += 4;
			m_numEdgeCells += tilesX * 4;
			m_numEdgeCells += tilesY * 4;
			m_numSkirtCells += (tilesX + 4) * 2;
			m_numSkirtCells += tilesY * 2;
			m_numSkirtCells += 4;
			m_numCells += m_numInnerCells;
			m_numCells += m_numEdgeCells;
			m_numCells += m_numSkirtCells;
			m_pCells = new cSeaGrid[m_numCells];
			cSeaGrid* cells = m_pCells;
			j = 0;
			sSeaVec2 size;
			size = sSeaVec2(tile->m_Corner[6].m_Pos.m_X, tile->m_Corner[6].m_Pos.m_Z);
			size -= sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			size *= 2.0f; // a cell spans two tiles
			for (; j < m_numInnerCells; j++) {
				unsigned int entry = list[j];
				int tx = entry & 0xffff;
				int ty = (int) entry >> 16;
				tile = m_pTerrain->GetGridInfo(tx, ty);
				cells->m_pos = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
				cells->m_size = size;
				for (i = 0; i < 4; i++) {
					if (low - m_pTerrain->GetGridInfo((i & 1) + tx, (i >> 1) + ty)->m_Corner[1].m_Pos.m_Y <
						m_FadeDepth) {
						break;
					}
				}

				cells->m_flags = i < 4 && m_DepthFadeEnabled == 1 ? 0x10 : 0;

				if (shell != 0) {
					float highest = -2.1474836e+09f;
					static Vector GridVectors[8];
					for (i = 0; i < 4; i++) {
						shell->GetWorldGridCoordinates((i & 1) + tx, (i >> 1) + ty, GridVectors);
						for (int e = 0; e < 8; e++) {
							if (highest < GridVectors[e].y) {
								highest = GridVectors[e].y;
							}
						}
					}

					if (seaTop < highest) {
						cells->m_flags |= 0x20;
					}
				}

				cells->m_tileY = ty;
				cells->m_tileX = tx;
				cells->m_type = 0;
				cells++;
			}

			cMemorySystem::GetMemorySys()->FreeMemory(list);
			tilesX = m_pTerrain->m_TilesX >> 1;
			tilesY = m_pTerrain->m_TilesY >> 1;

			// The rim of the terrain: two rows / columns of cells outside each side.
			tile = m_pTerrain->GetGridInfo(0, 0);
			sSeaVec2 pos(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			sSeaVec2 start = pos;
			pos.m_Z -= size.m_Z;
			for (int row = 0; row < 2; row++) {
				pos.m_X = start.m_X;
				for (i = 0; i < tilesX; i++) {
					cells->m_pos = pos;
					pos.m_X += size.m_X;
					cells->m_size = size;
					cells->m_tileX = -1;
					cells->m_type = 1;
					cells->m_flags = 3;
					cells++;
				}

				pos.m_Z -= size.m_Z;
			}

			tile = m_pTerrain->GetGridInfo(0, tilesY * 2 - 2);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_Z += size.m_Z;
			pos.m_Z = start.m_Z;
			for (int row = 0; row < 2; row++) {
				pos.m_X = start.m_X;
				for (i = 0; i < tilesX; i++) {
					cells->m_pos = pos;
					pos.m_X += size.m_X;
					cells->m_size = size;
					cells->m_tileX = -1;
					cells->m_type = 1;
					cells->m_flags = 0xc;
					cells++;
				}

				pos.m_Z += size.m_Z;
			}

			tilesY += 4;
			tile = m_pTerrain->GetGridInfo(0, 0);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_X -= size.m_X;
			start.m_Z = start.m_Z - size.m_Z - size.m_Z;
			pos.m_X = start.m_X;
			for (int column = 0; column < 2; column++) {
				pos.m_Z = start.m_Z;
				for (i = 0; i < tilesY; i++) {
					cells->m_pos = pos;
					pos.m_Z += size.m_Z;
					cells->m_size = size;
					cells->m_tileX = -1;
					cells->m_type = 1;
					cells->m_flags = 5;
					cells++;
				}

				pos.m_X -= size.m_X;
			}

			tile = m_pTerrain->GetGridInfo(tilesX * 2 - 2, 0);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_X += size.m_X;
			start.m_Z = start.m_Z - size.m_Z - size.m_Z;
			pos.m_X = start.m_X;
			for (int column = 0; column < 2; column++) {
				pos.m_Z = start.m_Z;
				for (i = 0; i < tilesY; i++) {
					cells->m_pos = pos;
					pos.m_Z += size.m_Z;
					cells->m_size = size;
					cells->m_tileX = -1;
					cells->m_type = 1;
					cells->m_flags = 10;
					cells++;
				}

				pos.m_X += size.m_X;
			}

			// The skirt: a border of m_desc.m_border around the rim that fades out.
			tilesX += 4;
			tile = m_pTerrain->GetGridInfo(0, 0);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			float twoWidth = size.m_X + size.m_X;
			start.m_X = start.m_X - twoWidth;
			float twoDepth = size.m_Z + size.m_Z;
			start.m_Z -= twoDepth;
			start.m_Z -= m_Desc.m_Border;
			sSeaVec2 corner0 = start;
			corner0.m_X -= m_Desc.m_Border;
			for (i = 0; i < tilesX; i++) {
				cells->m_pos = start;
				cells->m_size = sSeaVec2(size.m_X, m_Desc.m_Border);
				cells->m_tileX = -1;
				cells->m_type = 2;
				cells->m_flags = 0x13;
				cells->m_colour[0] = 0;
				cells->m_colour[1] = 0;
				cells->m_colour[2] = 0xff;
				cells->m_colour[3] = 0xff;
				start.m_X += size.m_X;
				cells++;
			}

			sSeaVec2 corner1 = start;
			int rows = m_pTerrain->m_TilesY;
			tile = m_pTerrain->GetGridInfo(0, rows - 2);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_X = start.m_X - twoWidth;
			start.m_Z = size.m_Z * 3.0f + start.m_Z;
			sSeaVec2 corner2 = start;
			corner2.m_X = start.m_X - m_Desc.m_Border;
			for (i = 0; i < tilesX; i++) {
				cells->m_pos = start;
				cells->m_size = sSeaVec2(size.m_X, m_Desc.m_Border);
				cells->m_tileX = -1;
				cells->m_type = 2;
				cells->m_flags = 0x1c;
				cells->m_colour[0] = 0xff;
				cells->m_colour[1] = 0xff;
				cells->m_colour[2] = 0;
				cells->m_colour[3] = 0;
				start.m_X += size.m_X;
				cells++;
			}

			sSeaVec2 corner3 = start;
			tile = m_pTerrain->GetGridInfo(0, 0);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_X = start.m_X - twoWidth - m_Desc.m_Border;
			start.m_Z = start.m_Z - twoDepth;
			for (i = 0; i < tilesY; i++) {
				cells->m_pos = start;
				cells->m_size = sSeaVec2(m_Desc.m_Border, size.m_Z);
				cells->m_tileX = -1;
				cells->m_type = 2;
				cells->m_flags = 0x15;
				cells->m_colour[0] = 0;
				cells->m_colour[1] = 0xff;
				cells->m_colour[2] = 0;
				cells->m_colour[3] = 0xff;
				start.m_Z += size.m_Z;
				cells++;
			}

			int cols = m_pTerrain->m_TilesX;
			tile = m_pTerrain->GetGridInfo(cols - 2, 0);
			start = sSeaVec2(tile->m_Corner[0].m_Pos.m_X, tile->m_Corner[0].m_Pos.m_Z);
			start.m_X = size.m_X * 3.0f + start.m_X;
			start.m_Z = start.m_Z - twoDepth;
			for (i = 0; i < tilesY; i++) {
				cells->m_pos = start;
				cells->m_size = sSeaVec2(m_Desc.m_Border, size.m_Z);
				cells->m_tileX = -1;
				cells->m_type = 2;
				cells->m_flags = 0x1a;
				cells->m_colour[0] = 0xff;
				cells->m_colour[1] = 0;
				cells->m_colour[2] = 0xff;
				cells->m_colour[3] = 0;
				start.m_Z += size.m_Z;
				cells++;
			}

			// The four corners of the skirt.
			cells->m_pos = corner0;
			cells->m_size = sSeaVec2(m_Desc.m_Border, m_Desc.m_Border);
			cells->m_tileX = -1;
			cells->m_type = 2;
			cells->m_flags = 0x10;
			cells->m_colour[0] = 0;
			cells->m_colour[1] = 0;
			cells->m_colour[2] = 0;
			cells->m_colour[3] = 0xff;
			cells++;
			cells->m_pos = corner1;
			cells->m_size = sSeaVec2(m_Desc.m_Border, m_Desc.m_Border);
			cells->m_tileX = -1;
			cells->m_type = 2;
			cells->m_flags = 0x10;
			cells->m_colour[0] = 0;
			cells->m_colour[1] = 0;
			cells->m_colour[2] = 0xff;
			cells->m_colour[3] = 0;
			cells++;
			cells->m_pos = corner2;
			cells->m_size = sSeaVec2(m_Desc.m_Border, m_Desc.m_Border);
			cells->m_tileX = -1;
			cells->m_type = 2;
			cells->m_flags = 0x10;
			cells->m_colour[0] = 0;
			cells->m_colour[1] = 0xff;
			cells->m_colour[2] = 0;
			cells->m_colour[3] = 0;
			cells++;
			cells->m_pos = corner3;
			cells->m_size = sSeaVec2(m_Desc.m_Border, m_Desc.m_Border);
			cells->m_tileX = -1;
			cells->m_type = 2;
			cells->m_flags = 0x10;
			cells->m_colour[0] = 0xff;
			cells->m_colour[1] = 0;
			cells->m_colour[2] = 0;
			cells->m_colour[3] = 0;

			// Texture coordinates of every cell: its corner in 1/65536 units.
			cells = m_pCells;
			for (i = 0; i < m_numCells; i++, cells++) {
				short u = (short) FloatToInt(m_TextureScale * cells->m_pos.m_X * 65536.0f);
				short w = (short) FloatToInt(cells->m_pos.m_Z * m_TextureScale * 65536.0f);
				cells->m_uv.U = (float) u * 1.52587890625e-05f;
				cells->m_uv.V = (float) w * 1.52587890625e-05f;
			}
		}
	}
}

// GLOBAL: LEGORACERS2 0x6f9ac0
cRegisterSea gRegisterSea = cRegisterSea("cSea");

// GLOBAL: LEGORACERS2 0x54b9ac
cObjectFactory* pRegisterSea = &gRegisterSea;

