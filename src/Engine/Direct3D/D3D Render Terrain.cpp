#include "Engine/Core/Speed Conversion.h"
#include "gfx/Vr.h" // PLUS
#include "Engine/Direct3D/D3D Render Terrain.h"
#include "Engine/Core/Math Macros.h"

#include "Game Code/Load World.h"
#include "Engine/Render/Camera.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Terrain/Terrain Generic.h"

#include <string.h>

// The thunk at 0x4ea530 and the 2 pi initialiser at 0x4ea540 are compiler-generated.

// One terrain vertex, 0x24 bytes.
struct sTerrainVertex {
	float m_x;           // 0x00
	float m_y;           // 0x04
	float m_z;           // 0x08
	float m_nx;          // 0x0c
	float m_ny;          // 0x10
	float m_nz;          // 0x14
	unsigned int m_diffuse; // 0x18
	float m_u;           // 0x1c
	float m_v;           // 0x20
};

// GLOBAL: LEGORACERS2 0x54b07c
static unsigned int g_greyColorsA[16] = {0xff000000, 0xff101010, 0xff202020, 0xff303030, 0xff404040, 0xff505050,
										0xff606060, 0xff707070, 0xff808080, 0xff909090, 0xffa0a0a0, 0xffb0b0b0,
										0xffc0c0c0, 0xffd0d0d0, 0xffe0e0e0, 0xfff0f0f0};

// GLOBAL: LEGORACERS2 0x54b0bc
static unsigned int g_greyColorsB[16] = {0xff000000, 0xff101010, 0xff202020, 0xff303030, 0xff404040, 0xff505050,
										0xff606060, 0xff707070, 0xff808080, 0xff909090, 0xffa0a0a0, 0xffb0b0b0,
										0xffc0c0c0, 0xffd0d0d0, 0xffe0e0e0, 0xfff0f0f0};

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4518
float g_vertexScaleX = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e451c
float g_vertexScaleY = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4520
float g_vertexScaleZ = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4524
float g_vertexOffsetZ = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4528
float g_texScaleU = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e452c
float g_texScaleV = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4530
float g_texOffsetU = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4534
float g_texOffsetV = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4538
float g_normalScaleX = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e453c
float g_normalScaleY = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4540
float g_normalScaleZ = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4544
float g_normalOffset = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4548
float g_tileOffsetX = 0.0f;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e454c
float g_tileOffsetZ = 0.0f;

// STAND-IN: 4 zero bytes at 0x6e4550 that nothing refers to, between this unit's last variable and Mouse Device.cpp's first.
// They may equally be Mouse Device.cpp's; put here because this unit's variables are floats with an explicit 0 in this order.
// UNSURE-NAME, UNSURE-TYPE
float g_unusedTileOffset = 0.0f;

// FUNCTION: LEGORACERS2 0x4ea550
void MarkCoarserNeighbours(cTerrain2* p_terrain)
{
	int x = 0;
	int rows = p_terrain->m_TilesY;
	sTerrainTile* tile = p_terrain->m_pTiles;
	int tilesY = rows;
	sTerrainEdgeFlags flags;

	if (0 < p_terrain->m_TilesX) {
		do {
			int y = 0;

			if (0 < rows) {
				do {
					int lod = tile->m_Lod;

					if (lod != -1 && lod < p_terrain->m_numLodLevels - 1) {
						int other;

						memset(&flags, 0, sizeof(flags));

						if (0 < x) {
							other = tile[-tilesY].m_Lod;

							if (other != -1 && other > lod) {
								flags.m_minX = 1;
							}
						}

						if (x < p_terrain->m_TilesX - 1) {
							other = tile[tilesY].m_Lod;

							if (other != -1 && other > lod) {
								flags.m_maxX = 1;
							}
						}

						if (0 < y) {
							other = tile[-1].m_Lod;

							if (other != -1 && other > lod) {
								flags.m_minZ = 1;
							}
						}

						if (y < rows - 1) {
							other = tile[1].m_Lod;

							if (other != -1 && other > lod) {
								flags.m_maxZ = 1;
							}
						}

						tile->m_Mip[lod].SetMipEdges((signed char*) &flags);
					}

					rows = p_terrain->m_TilesY;
					y++;
					tile++;
				} while (y < rows);
			}

			x++;
		} while (x < p_terrain->m_TilesX);
	}
}

// Binds the Direct3D texture of the cDisplay texture slot p_index to stage 0, unless it is already bound.
inline void cDisplay::BindTexture(int p_slot)
{
	int* stage = &m_StageTextures[0];
	if (*stage != p_slot) {
		*stage = p_slot;
		gfx::GetDevice()->SetTexture(0, m_Textures[p_slot].D3dTextures[1]);
	}
}

// Sets the vertex scale of the terrain vertex set-up. The floats must stay by-value parameters.
inline void SetVertexScale(float p_x, float p_y, float p_z)
{
	g_vertexScaleX = p_x;
	g_vertexScaleY = p_y;
	g_vertexScaleZ = p_z;
}

// Draws the visible tiles of the terrain: chooses a level of detail for each tile, then batches the tiles
// that share a texture layer into the vertex and index buffers and draws them once per layer.
// FUNCTION: LEGORACERS2 0x4ea690
void cDisplay::RenderTerrain(cTerrain2* p_terrain)
{
	sFloat4 saved = m_AmbientValues;
	cActiveLights light;
	float diffuse[4];
	int layerIds[16];
	sTerrainTile* batch[32];
	int i;

	diffuse[3] = 1.0f;
	diffuse[0] = (float) p_terrain->m_Material.m_Diffuse.Red * 0.003921569f;
	diffuse[1] = (float) p_terrain->m_Material.m_Diffuse.Green * 0.003921569f;
	diffuse[2] = (float) p_terrain->m_Material.m_Diffuse.Blue * 0.003921569f;

	Vector* pos = p_terrain->cObject::pPhysicsObject->GetPosition();
	Matrix* rot = p_terrain->cObject::pPhysicsObject->GetRotationMat();
	SetWorldMatrix(rot, pos);
	CalculateMatrices();
	ApplyMaterial(m_TerrainMaterial);
	SetAmbientColour(diffuse);
	SetZBuffer(1);
	SetRenderState((D3DRENDERSTATETYPE) 0x93, 1);
	SetRenderState((D3DRENDERSTATETYPE) 0x91, 1);
	SetRenderState((D3DRENDERSTATETYPE) 0x8d, 1);
	SetVertexStream((intptr_t) m_pTerrainVertexBuffer, 0x24, 0x152);

	gfx::GetDevice()->SetIndices((gfx::IndexBuffer*) m_pTerrainIndexBuffer->GetHardwareBuffer(), 0);
	SetClampedTexture(-1);

	for (i = 0; i < 8; i++) {
		SetTextureStageState(i, (D3DTEXTURESTAGESTATETYPE) 0xd, 1);
		SetTextureStageState(i, (D3DTEXTURESTAGESTATETYPE) 0xe, 1);
	}

	cCamera* camera = gpCurrentCamera;
	Vector* eye = camera->GetPosition();
	SetupLights(eye, 1000.0f, 0, light);

	if (UsingHardwareTransformation() == 0) {
		float intensity = GetDirectionalLightIntensity();
		sColour material;

		material.Red = 1.0f;
		material.Green = 1.0f;
		material.Blue = 1.0f;
		material.Alpha = 1.0f;
		cMaterial* mat = GetMaterial(m_TerrainMaterial);

		if (intensity > 1.0f) {
			// The white material is scaled by the intensity: c2 folds 1.0 * intensity but keeps it an FPU
			// value (fld; fst x3; fstp). Plain assignments copy with integer moves.
			material.Red *= intensity;
			material.Green *= intensity;
			material.Blue *= intensity;
			material.Alpha *= intensity;
		}

		mat->m_Ambient = material;
	}

	SetVertexScale(p_terrain->m_Scale.x, p_terrain->m_Scale.y, p_terrain->m_Scale.z);
	g_vertexOffsetZ = 0;
	int width = p_terrain->m_TileW;
	int height = p_terrain->m_TileH;
	g_texScaleU = 1.0f / (float) (width - 1);
	g_texScaleV = 1.0f / (float) (height - 1);
	g_texOffsetU = 0;
	g_texOffsetV = 0;
	g_texScaleU = (p_terrain->m_TextureRect[2] - p_terrain->m_TextureRect[0]) * g_texScaleU;
	g_texScaleV = (p_terrain->m_TextureRect[3] - p_terrain->m_TextureRect[1]) * g_texScaleV;
	g_normalScaleX = 0.007874016f;
	g_normalScaleY = 0.007874016f;
	g_normalScaleZ = 0.007874016f;
	g_normalOffset = 0;

	int visible = 0;
	int lodBias = 0;
	int indexLimit = m_pTerrainIndexBuffer->m_maxIndices;
	sTerrainTile* cursor = p_terrain->m_pTiles;
	float bias = p_terrain->m_NegTileRadius;
	float depthBias = m_Transforms.m_Matrices[5].m_M[14] - bias;
	int maxLod = p_terrain->m_numLodLevels - 1;
	float* thresholds = &p_terrain->m_MipDistsSq[maxLod - 1];
	sTerrainVisibility* grid = (sTerrainVisibility*) p_terrain->m_pOcclusion;

	p_terrain->SetupDynamicMipDists();

	if (DetailLevel <= 3) {
		maxLod--;
		thresholds--;
		lodBias = 1;
		indexLimit = indexLimit >> 3;
	}

	i = 0;
	if (0 < p_terrain->m_TileCount) {
		do {
			float depth;
			// original hand-written asm: view-space Z dot product + depthBias (same g_display matrix 5 idiom as cDisplay::TransformVector)
#ifdef __i386__
			__asm {
				mov edx, cursor
				fld dword ptr [edx]
				fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x08]
				fld dword ptr [edx + 4]
				fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x18]
				fld dword ptr [edx + 8]
				fmul dword ptr [g_display.m_Transforms.m_Matrices + 5 * 0x40 + 0x28]
				fxch st(1)
				faddp st(2), st
				faddp st(1), st
				fadd depthBias
				fstp depth
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const float* m = g_display.m_Transforms.m_Matrices[5].m_M;
				const float* p = (const float*) cursor;
				depth = ((p[0] * m[2] + p[1] * m[6]) + p[2] * m[10]) + depthBias;
			}
#endif

			if ((*(unsigned int*) &depth & 0x80000000) == 0 || Vr::Wanted()) { // PLUS: a head turns: what is behind is drawn too
				if ((grid->GetTerrainGridVisibility(i >> grid->m_Log2Height, grid->m_HeightMask & i) & 7) == 0) {
					float distance[3];
					int lod = maxLod;
					float* f = thresholds;

					TransformVector(&cursor->m_Centre.x, distance);
					float distSq = (distance[2] * distance[2] + distance[1] * distance[1]) + distance[0] * distance[0];

					while (distSq < *f) {
						lod--;
						f--;

						if (lod <= 0) {
							break;
						}
					}

					signed char level = (signed char) (lodBias + lod);
					signed char maxLevel = cursor->m_Level;

					if (level >= maxLevel) {
						level = maxLevel;
					}

					cursor->m_Lod = level;
					visible++;
				}
				else {
					cursor->m_Lod = -1;
				}
			}
			else {
				cursor->m_Lod = -1;
			}

			i++;
			cursor++;
		} while (i < p_terrain->m_TileCount);

		if (0 < visible) {
			MarkCoarserNeighbours(p_terrain);

			int halfWidth = p_terrain->m_Width >> 1;
			int halfHeight = p_terrain->m_Height >> 1;
			int mode = -1;
			int count = 0;
			int indexPos = 0;
			int vertexBase = 0;
			int vertexCount = 0;
			int tileCount = p_terrain->m_TileCount;
			int maxVertices = m_numVertices - 0x121;
			sTerrainTile** list = p_terrain->m_ppTextureOrder;

			if (0 < p_terrain->m_numTexLayers) {
				memcpy(layerIds, p_terrain->m_LayerIds, p_terrain->m_numTexLayers * 4);
			}

			i = 0;
			if (tileCount >= 0) {
				do {
					if (i < tileCount) {
						cursor = list[i];

						if (cursor->m_Lod < 0) {
							mode = mode & cursor->m_Same;
							goto next;
						}

						if (mode == -1) {
							mode = cursor->m_Same;
						}

						if (mode == 0 || count == 0x20 || vertexCount > maxVertices) {
							goto flush;
						}

						goto add;
					}

				flush:
					if (0 < count) {
						int layerCount = (signed char) batch[0]->m_LayerCount;
						sTerrainTile** batchEnd = batch + count;
						sTerrainTile** it;

						if (m_pTerrainIndexBuffer->Open(0, indexLimit, 1) == 1) {
							BindTexture(m_TextureRedirection[layerIds[batch[0]->m_Layers[0]]]);
							char* data;
							char* write;

							if (gfx::GetDevice()->LockVertexBuffer(m_pTerrainVertexBuffer, 0, vertexCount * 0x24, (BYTE**) &data, 0x2800) == 0) {
								write = data;

								for (it = batch; it < batchEnd; it++) {
									sTerrainTile* t = *it;

									g_tileOffsetX = (float) (t->m_OriginX - halfWidth);
									g_tileOffsetZ = (float) (t->m_OriginY - halfHeight);
									WriteTerrainTile(&write, &t->m_Mip[t->m_Lod], t->m_Lod, &indexPos, &vertexBase,
												 t->m_Level);
								}

								gfx::GetDevice()->UnlockVertexBuffer(m_pTerrainVertexBuffer);
							}

							m_pTerrainIndexBuffer->Close(1, 1);
							int primitives = indexPos - 3;

							if (0 < primitives) {
								int k;
								// Named by the two hand-written shade loops below (kept in memory by the original).
								sHMapPoint* point;
								int shift;

								if (UsingHardwareTransformation() == 1) {
									SetRenderState((D3DRENDERSTATETYPE) 0x1b, 0);
									gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertexBase, 0, primitives);
									SetRenderState((D3DRENDERSTATETYPE) 0x1b, 1);

									for (k = 1; k < layerCount; k++) {
										// The nibble shift of this layer, read by the asm shade loop.
										shift = k * 4;
										BindTexture(m_TextureRedirection[layerIds[batch[0]->m_Layers[k]]]);

										if (gfx::GetDevice()->LockVertexBuffer(m_pTerrainVertexBuffer, 0, vertexCount * 0x24, (BYTE**) &data, 0x800) == 0) {
											write = data;

											for (it = batch; it < batchEnd; it++) {
												sMapGrid* mip = &(*it)->m_Mip[(*it)->m_Lod];
												point = mip->m_pData;
												char* end = write + mip->m_Height * mip->m_Width * 0x24;

												while (write < end) {
													char* vertex = write;
													// original hand-written asm: diffuse = shade table[(nibbles >> shift) & 0xf]
#ifdef __i386__
													__asm {
														mov edx, point
														mov ecx, shift
														mov ax, word ptr [edx + 6]
														mov edx, vertex
														shr eax, cl
														and eax, 0xf
														mov eax, dword ptr g_greyColorsA[eax * 4]
														mov dword ptr [edx + 0x18], eax
													}
#else // PORT: x86_64, the same operations in the same order
													*(unsigned int*) (vertex + 0x18) = g_greyColorsA[(point->m_Nibbles >> shift) & 0xf];
#endif
													write += 0x24;
													point++;
												}
											}

											gfx::GetDevice()->UnlockVertexBuffer(m_pTerrainVertexBuffer);
											gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertexBase, 0, primitives);
										}
									}
								}
								else {
									gfx::GetDevice()->ProcessVertices(0, 0, vertexBase, (gfx::VertexBuffer*) m_pTerrainProcessedBuffer, 0);
									SetVertexStream((intptr_t) m_pTerrainProcessedBuffer, 0x1c, 0x144);
									SetRenderState((D3DRENDERSTATETYPE) 0x14, 1);
									gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertexBase, 0, primitives);
									SetRenderState((D3DRENDERSTATETYPE) 0x14, 2);

									for (k = 1; k < layerCount; k++) {
										shift = k * 4;
										BindTexture(m_TextureRedirection[layerIds[batch[0]->m_Layers[k]]]);

										if (gfx::GetDevice()->LockVertexBuffer(m_pTerrainProcessedBuffer, 0, vertexCount * 0x1c, (BYTE**) &data, 0x800) == 0) {
											char* vertex = data;

											for (it = batch; it < batchEnd; it++) {
												sMapGrid* mip = &(*it)->m_Mip[(*it)->m_Lod];
												point = mip->m_pData;
												char* end = vertex + mip->m_Height * mip->m_Width * 0x1c;

												while (vertex < end) {
													// original hand-written asm: specular alpha byte = (nibbles >> shift) << 4
#ifdef __i386__
													__asm {
														mov edx, point
														mov ecx, shift
														mov ax, word ptr [edx + 6]
														mov edx, vertex
														shr eax, cl
														shl eax, 4
														mov byte ptr [edx + 0x13], al
													}
#else // PORT: x86_64, the same operations in the same order
													*(vertex + 0x13) = (char) ((point->m_Nibbles >> shift) << 4);
#endif
													vertex += 0x1c;
													point++;
												}
											}

											gfx::GetDevice()->UnlockVertexBuffer(m_pTerrainProcessedBuffer);
											gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertexBase, 0, primitives);
										}
									}

									SetVertexStream((intptr_t) m_pTerrainVertexBuffer, 0x24, 0x152);
								}

								if (cApplication::GetApp()->DrawLines() != 0) {
									SetRenderState((D3DRENDERSTATETYPE) 8, 2);
									// Yellow as one dword (the original pushes it from a register; a byte-wise
									// sColour4 local costs a frame slot it does not have).
									unsigned int wire = 0xff00ffff;
									SetMaterialColourOverride(*(sColour4*) &wire);
									ApplyMaterial(m_TerrainMaterial);
									SetRenderState((D3DRENDERSTATETYPE) 0x1b, 0);
									BindTexture(m_WhiteTexture);
									SetZBufferBias(2);
									gfx::GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertexBase, 0, primitives);
									SetZBufferBias(0);
									RemoveMaterialColourOverride();
									ApplyMaterial(m_TerrainMaterial);
									SetRenderState((D3DRENDERSTATETYPE) 0x8d, 1);
									SetZBuffer(1);
									SetRenderState((D3DRENDERSTATETYPE) 8, m_FillMode);
								}
							}
						}

						count = 0;
						vertexCount = 0;
						vertexBase = 0;
						indexPos = 0;
					}

					mode = -1;

				add:
					batch[count] = cursor;
					count++;
					vertexCount += cursor->m_Mip[cursor->m_Lod].GetNumPoints();

				next:
					i++;
				} while (i <= tileCount);
			}
		}
	}

	SetTransparency(tNotTransparent);
	SetRenderState((D3DRENDERSTATETYPE) 0x93, 0);
	SetRenderState((D3DRENDERSTATETYPE) 0x91, 0);
	SetRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
	SetAmbientColour(saved.m_V);
}

// One vertex from one height-field point: u and x from the column, y from the height, the normal from
// the three signed bytes, diffuse from the 16-entry colour table (index = low nibble).
// original hand-written asm (x87 interleaved with fxch; the only `fild word` users in the game).
inline void TerrainVertexTable(sTerrainVertex* p_v, sHMapPoint* p_point, int p_col)
{
	int nx;
	int ny;
	int nz;

#ifdef __i386__
	__asm {
		mov ecx, p_point
		fild word ptr [ecx]
		movsx eax, byte ptr [ecx + 2]
		fmul g_vertexScaleY
		mov nx, eax
		fild p_col
		movsx eax, byte ptr [ecx + 3]
		mov edx, p_v
		mov ny, eax
		fld st(0)
		fadd g_tileOffsetX
		fxch st(1)
		fmul g_texScaleU
		fxch st(1)
		fmul g_vertexScaleZ
		fxch st(1)
		fstp dword ptr [edx + 0x1c]
		movsx eax, byte ptr [ecx + 4]
		fstp dword ptr [edx]
		mov nz, eax
		fstp dword ptr [edx + 4]
		mov ax, word ptr [ecx + 6]
		fild nx
		fmul g_normalScaleX
		fild ny
		fmul g_normalScaleY
		fild nz
		fmul g_normalScaleZ
		fxch st(1)
		fstp dword ptr [edx + 0x10]
		and eax, 0xf
		fstp dword ptr [edx + 0x14]
		mov eax, dword ptr g_greyColorsB[eax * 4]
		fstp dword ptr [edx + 0xc]
		mov dword ptr [edx + 0x18], eax
	}
#else // PORT: x86_64, the same operations in the same order
	char* v = (char*) p_v;
	float y = (short) p_point->m_Height * g_vertexScaleY;
	float column = (float) p_col;
	*(float*) (v + 0x1c) = column * g_texScaleU;
	*(float*) (v + 0x00) = (column + g_tileOffsetX) * g_vertexScaleZ;
	*(float*) (v + 0x04) = y;
	*(float*) (v + 0x0c) = (signed char) p_point->m_NormalX * g_normalScaleX;
	*(float*) (v + 0x10) = (signed char) p_point->m_NormalY * g_normalScaleY;
	*(float*) (v + 0x14) = (signed char) p_point->m_NormalZ * g_normalScaleZ;
	*(unsigned int*) (v + 0x18) = g_greyColorsB[p_point->m_Nibbles & 0xf];
#endif
}

// The same with the nibble as alpha over white (no hardware transform and lighting).
// original hand-written asm
inline void TerrainVertexAlpha(sTerrainVertex* p_v, sHMapPoint* p_point, int p_col)
{
	int nx;
	int ny;
	int nz;

#ifdef __i386__
	__asm {
		mov ecx, p_point
		fild word ptr [ecx]
		movsx eax, byte ptr [ecx + 2]
		fmul g_vertexScaleY
		mov nx, eax
		fild p_col
		movsx eax, byte ptr [ecx + 3]
		mov edx, p_v
		mov ny, eax
		fld st(0)
		fadd g_tileOffsetX
		fxch st(1)
		fmul g_texScaleU
		fxch st(1)
		fmul g_vertexScaleZ
		fxch st(1)
		fstp dword ptr [edx + 0x1c]
		movsx eax, byte ptr [ecx + 4]
		fstp dword ptr [edx]
		mov nz, eax
		fstp dword ptr [edx + 4]
		mov ax, word ptr [ecx + 6]
		fild nx
		fmul g_normalScaleX
		fild ny
		fmul g_normalScaleY
		fild nz
		fmul g_normalScaleZ
		fxch st(1)
		fstp dword ptr [edx + 0x10]
		shl eax, 0x1c
		fstp dword ptr [edx + 0x14]
		or eax, 0xffffff
		fstp dword ptr [edx + 0xc]
		mov dword ptr [edx + 0x18], eax
	}
#else // PORT: x86_64, the same operations in the same order
	char* v = (char*) p_v;
	float y = (short) p_point->m_Height * g_vertexScaleY;
	float column = (float) p_col;
	*(float*) (v + 0x1c) = column * g_texScaleU;
	*(float*) (v + 0x00) = (column + g_tileOffsetX) * g_vertexScaleZ;
	*(float*) (v + 0x04) = y;
	*(float*) (v + 0x0c) = (signed char) p_point->m_NormalX * g_normalScaleX;
	*(float*) (v + 0x10) = (signed char) p_point->m_NormalY * g_normalScaleY;
	*(float*) (v + 0x14) = (signed char) p_point->m_NormalZ * g_normalScaleZ;
	*(unsigned int*) (v + 0x18) = ((unsigned int) p_point->m_Nibbles << 28) | 0xffffff;
#endif
}

// The per-row values shared by a row of terrain vertices (depth and v coordinate).
// original hand-written asm
inline void TerrainRow(sTerrainVertex* p_v, int p_row)
{
#ifdef __i386__
	__asm {
		fild p_row
		mov edx, p_v
		fld st(0)
		fadd g_tileOffsetZ
		fxch st(1)
		fmul g_texScaleV
		fxch st(1)
		fmul g_vertexScaleZ
		fxch st(1)
		fstp dword ptr [edx + 0x20]
		fstp dword ptr [edx + 8]
	}
#else // PORT: x86_64, the same operations in the same order
	char* v = (char*) p_v;
	float row = (float) p_row;
	*(float*) (v + 0x20) = row * g_texScaleV;
	*(float*) (v + 0x08) = (row + g_tileOffsetZ) * g_vertexScaleZ;
#endif
}

// Writes the vertices and the triangle strip indices of one terrain tile (level p_level) at the write
// cursors; p_mode is the tile's flag byte shifted right once (7 = regular grid strip).
// FUNCTION: LEGORACERS2 0x4eb530
void cDisplay::WriteTerrainTile(char** p_cursor, sMapGrid* p_mip, int p_level, int* p_indexPos, int* p_vertexBase, int p_mode)
{
	int width = p_mip->m_Width;
	int height = p_mip->m_Height;
	int count = height * width;
	int lastRow = height - 1;
	unsigned short base = (unsigned short) *p_vertexBase;
	unsigned short next = width + base;
	unsigned short* indices = m_pTerrainIndexBuffer->m_pVertexIndices + *p_indexPos;
	sHMapPoint* point = p_mip->m_pData;
	int step = 1 << p_level;
	int rows = height << p_level;
	int cols = width << p_level;
	sTerrainVertex rowVertex;
	int row;
	int col;

	if (UsingHardwareTransformation() == 1) {
		for (row = 0; row < rows; row += step) {
			TerrainRow(&rowVertex, row);

			for (col = 0; col < cols; col += step, *p_cursor += 0x24, point++) {
				TerrainVertexTable((sTerrainVertex*) *p_cursor, point, col);








				((sTerrainVertex*) *p_cursor)->m_z = rowVertex.m_z;
				((sTerrainVertex*) *p_cursor)->m_v = rowVertex.m_v;
			}
		}
	}
	else {
		for (row = 0; row < rows; row += step) {
			TerrainRow(&rowVertex, row);

			for (col = 0; col < cols; col += step, *p_cursor += 0x24, point++) {
				TerrainVertexAlpha((sTerrainVertex*) *p_cursor, point, col);








				((sTerrainVertex*) *p_cursor)->m_z = rowVertex.m_z;
				((sTerrainVertex*) *p_cursor)->m_v = rowVertex.m_v;
			}
		}
	}

	int prefix;

	if (*p_indexPos != 0) {
		*indices = indices[-1];
		indices++;
		*indices++ = base;
		prefix = 2;
	}
	else {
		prefix = 0;
	}

	if (p_mode != 7) {
		// Triangle strip over the cells, skipping the cells whose flag (bit 7 of byte 5) is set: a run of
		// skipped cells is bridged with degenerate triangles.
		unsigned short* limit;

		if (prefix == 0) {
			limit = indices;
		}
		else {
			limit = indices - 1;
		}

		unsigned short* start = indices;
		sHMapPoint* cell = p_mip->m_pData + width + 1;
		unsigned int prev = cell->m_Flags >> 7;

		for (int y = 0; y < lastRow; y++) {
			for (int x = 0; x < width - 1; x++) {
				unsigned int flag = cell->m_Flags >> 7;

				if (prev != (cell->m_Flags >> 7)) {
					prev = flag;

					if (prev == 0) {
						if (indices > limit) {
							*indices = indices[-1];
							indices++;
							*indices++ = base;
							*indices++ = base;
							*indices++ = base;
						}
					}
					else {
						*indices++ = base;
						*indices++ = next;
					}
			}

			if (prev == 0) {
				*indices++ = base;
				*indices++ = next;
			}

			cell++;
			base++;
			next++;
			}

			if (prev == 0) {
				*indices++ = base;
				*indices++ = next;
			}

			cell++;
			base++;
			prev = 1;
			next++;
		}

		int emitted = indices - start;

		if (emitted > 0) {
			*indices = indices[-1];
			indices++;
			*indices = indices[-1];
			prefix += emitted + 2;
		}
		else {
			prefix = 0;
		}
	}
	else {
		// Regular grid: one strip, a row pair at a time (forward, then back), written as dword pairs.
		prefix += (width * 2 + 1) * lastRow;
#ifdef __i386__
		__asm {
			movzx eax, base
			movzx ebx, next
			mov edi, indices
			mov edx, lastRow
			shr edx, 1
			mov ecx, width
		forward:
			mov dword ptr [edi], eax
			mov dword ptr [edi + 2], ebx
			add edi, 4
			inc eax
			inc ebx
			dec ecx
			jne forward
			dec ebx
			mov ecx, width
			mov dword ptr [edi], ebx
			add edi, 2
			mov eax, ebx
			add ebx, ecx
		back:
			mov dword ptr [edi], eax
			mov dword ptr [edi + 2], ebx
			add edi, 4
			dec eax
			dec ebx
			dec ecx
			jne back
			inc ebx
			mov ecx, width
			mov dword ptr [edi], ebx
			add edi, 2
			mov eax, ebx
			add ebx, ecx
			dec edx
			jne forward
		}
#else // PORT: x86_64, the same operations in the same order
		{
			unsigned char* out = (unsigned char*) indices;
			unsigned int a = (unsigned short) base;
			unsigned int b = (unsigned short) next;
			int rows = lastRow >> 1;
			do {
				int n = width;
				do {
					memcpy(out, &a, 4);
					memcpy(out + 2, &b, 4);
					out += 4;
					a++;
					b++;
				} while (--n);
				b--;
				memcpy(out, &b, 4);
				out += 2;
				a = b;
				b += width;
				n = width;
				do {
					memcpy(out, &a, 4);
					memcpy(out + 2, &b, 4);
					out += 4;
					a--;
					b--;
				} while (--n);
				b++;
				memcpy(out, &b, 4);
				out += 2;
				a = b;
				b += width;
			} while (--rows);
		}
#endif
	}

	*p_indexPos += prefix;
	*p_vertexBase += count;
}

// Moves a world-space point into the terrain's own space (the name is unknown).
static inline void TerrainLocal(cTerrain2* p_terrain, Vector& p_v)
{
	if (p_terrain->m_Rotated == 1) {
		Vector* pos = p_terrain->cObject::pPhysicsObject->GetPosition();

		p_v -= *pos;
		p_v *= p_terrain->m_Matrix;
	}

	p_v -= p_terrain->m_Origin;
}

// Builds a triangle list of the terrain cells under the bounding box of p_count points into the vertex
// and index buffers of p_group, and returns in p_out the point of the terrain below the box's centre.
// Small helpers of GetTerrainGeometry. They must stay inline calls (not written out).
// Appends one index to a triangle list.
static inline void AppendIndex(unsigned short*& p_out, int p_index)
{
	*p_out++ = (unsigned short) p_index;
}

// Lowers p_min / raises p_max to p_v.
static inline void LowerTo(float& p_min, float p_v)
{
	if (p_min > p_v) {
		p_min = p_v;
	}
}

static inline void RaiseTo(float& p_max, float p_v)
{
	if (p_max < p_v) {
		p_max = p_v;
	}
}

// Moves a point into the terrain's grid space (x and z only).
static inline void SubOffsetXZ(Vector& p_v, const Vector& p_offset)
{
	p_v.x -= p_offset.x;
	p_v.z -= p_offset.z;
}

// FUNCTION: LEGORACERS2 0x4eb9d0
void cDisplay::GetTerrainGeometry(cTerrain2* p_terrain, Vector* p_out, const Vector* p_points, int p_count, cRenderGroup& p_group, int p_mode)
{
	int vertexCount = 0;
	int halfWidth = p_terrain->m_Width >> 1;
	int halfHeight = p_terrain->m_Height >> 1;
	Vector min;
	Vector max;

	min.x = 2147483648.0f;
	min.y = 2147483648.0f;
	min.z = 2147483648.0f;
	max.x = -2147483648.0f;
	max.y = -2147483648.0f;
	max.z = -2147483648.0f;

	Vector scale = p_terrain->m_Scale;
	cVertexBuffer* source = p_group.pVertexBuffer;
	cPrimitiveBuffer* indexObject = p_group.pPrimitiveBuffer;
	int capacity = source->GetNumVertices();
	int stride = source->GetVertexSize();

	p_group.NumFaces = 0;
	p_group.NumVertices = 0;

	unsigned short* out = indexObject->m_pVertexIndices;
	unsigned short* indices = out;
	sTerrainTile* origin = p_terrain->GetGridInfo(0, 0);
	float invX = 1.0f / (origin->m_Corner[2].m_Pos.m_X - origin->m_Corner[0].m_Pos.m_X);
	float invZ = 1.0f / (origin->m_Corner[4].m_Pos.m_Z - origin->m_Corner[0].m_Pos.m_Z);

	Vector v;

	for (int i = 0; i < p_count; i++) {
		{
			v = p_points[i];
			TerrainLocal(p_terrain, v);

			LowerTo(min.x, v.x);

			LowerTo(min.y, v.y);

			LowerTo(min.z, v.z);

			RaiseTo(max.x, v.x);

			RaiseTo(max.y, v.y);

			RaiseTo(max.z, v.z);
		}
	}

	int lowInside = 1;
	int x0 = FloatToInt(min.x * p_terrain->m_invTileSizeX - 0.5f);
	int z0 = FloatToInt(min.z * p_terrain->m_invTileSizeZ - 0.5f);

	if (x0 < 0) {
		x0 = 0;
		lowInside = 0;
	}
	else if (x0 >= p_terrain->m_TilesX) {
		x0 = p_terrain->m_TilesX - 1;
		lowInside = 0;
	}

	if (z0 < 0) {
		z0 = 0;
		lowInside = 0;
	}
	else if (z0 >= p_terrain->m_TilesY) {
		z0 = p_terrain->m_TilesY - 1;
		lowInside = 0;
	}

	int highInside = 1;
	int x1 = FloatToInt(max.x * p_terrain->m_invTileSizeX - 0.5f);
	// The height lift of the centre point: 0.01 once a tile is processed; when none is (all hidden)
	// the original reads the stack slot it shares with this conversion's argument.
	float lift;
	int z1 = FloatToInt(max.z * p_terrain->m_invTileSizeZ - 0.5f);
	// PORT: the original reads that argument when no tile is processed; here the variable was left unset.
	lift = max.z * p_terrain->m_invTileSizeZ - 0.5f;

	if (x1 < 0) {
		x1 = 0;
		highInside = 0;
	}
	else if (x1 >= p_terrain->m_TilesX) {
		x1 = p_terrain->m_TilesX - 1;
		highInside = 0;
	}

	if (z1 < 0) {
		z1 = 0;
		highInside = 0;
	}
	else if (z1 >= p_terrain->m_TilesY) {
		z1 = p_terrain->m_TilesY - 1;
		highInside = 0;
	}

	if (highInside | lowInside) {
		Vector centre = min;
		sTerrainTile* tile;
		sHMapPoint* point;
		int lastX;
		int lastZ;
		int cx0;
		int cz0;
		float ox;
		float oy;
		float vz;

		centre.x = max.x + centre.x;
		centre.z += max.z;
		centre.x *= 0.5f;
		centre.z *= 0.5f;
		SubOffsetXZ(min, p_terrain->m_Offset);
		SubOffsetXZ(max, p_terrain->m_Offset);

		for (int tz = z0; tz <= z1; tz++) {
			for (int tx = x0; tx <= x1; tx++) {
				tile = p_terrain->GetGridInfo(tx, tz);
				int level;

				if (p_mode == 1) {
					level = 0;
				}
				else {
					level = tile->m_Lod;

					if (level <= -1) {
						continue;
					}
				}

				sMapGrid* mip = &tile->m_Mip[level];
				lastX = mip->m_Width - 1;
				lastZ = mip->m_Height - 1;
				cx0 = FloatToInt((((min.x - tile->m_Corner[0].m_Pos.m_X) * invX) * (float) lastX) - 0.5f);
				cz0 = FloatToInt((((min.z - tile->m_Corner[0].m_Pos.m_Z) * invZ) * (float) lastZ) - 0.5f);
				int cx1 = FloatToInt((((max.x - tile->m_Corner[0].m_Pos.m_X) * invX) * (float) lastX) + 0.5f);
				int cz1 = FloatToInt((((max.z - tile->m_Corner[0].m_Pos.m_Z) * invZ) * (float) lastZ) + 0.5f);

				lift = 0.01f;

				ox = (float) (tile->m_OriginX - halfWidth);
				oy = (float) (tile->m_OriginY - halfHeight);

				if (cx0 < 0) {
					cx0 = 0;
				}

				if (cz0 < 0) {
					cz0 = 0;
				}

				if (cx1 > lastX) {
					cx1 = lastX;
				}

				if (cz1 > lastZ) {
					cz1 = lastZ;
				}

				// PORT: original bug: a single point exactly on a grid line got no cell (both roundings go to the even line). The
				// camera then counted as under the ground (cOcclusionDeterminer::SetViewpoint), and most of the terrain was not
				// drawn for that frame.
				if (p_count == 1) {
					if (cx0 == cx1) {
						if (cx1 < lastX) {
							cx1++;
						}
						else {
							cx0--;
						}
					}
					if (cz0 == cz1) {
						if (cz1 < lastZ) {
							cz1++;
						}
						else {
							cz0--;
						}
					}
				}

				int dx = cx1 - cx0;
				int needed = ((cz1 - cz0) + 1) * ((cx1 - cx0) + 1) + vertexCount;

				if (needed <= capacity) {
					Vector* vertex = source->GetVector(vertexCount);
					int step = 1 << level;
					int xFirst = cx0 << level;
					int xLast = cx1 << level;

					source->SetVertex(vertexCount);

					int z;

					for (z = cz0; z <= cz1; z++) {
						point = mip->GetPoint(cx0, z);
						int t;

						// original hand-written asm: one row of vertices (x, height + lift, z).
#ifdef __i386__
						__asm {
							mov eax, z
							mov ecx, level
							shl eax, cl
							mov t, eax
							fild t
							fadd oy
							fmul scale.z
							fstp vz
							mov edx, vertex
							mov ebx, xFirst
							mov ecx, point
						nextVertex:
							mov t, ebx
							mov eax, vz
							fild t
							fadd ox
							fild word ptr [ecx]
							fmul scale.y
							fadd lift
							fstp dword ptr [edx + 4]
							fmul scale.x
							fstp dword ptr [edx]
							mov dword ptr [edx + 8], eax
							add ebx, step
							add edx, stride
							add ecx, 8
							cmp ebx, xLast
							jle nextVertex
							mov vertex, edx
						}
#else // PORT: x86_64, the same operations in the same order
						{
							t = z << level;
							vz = ((float) t + oy) * scale.z;
							char* out = (char*) vertex;
							const sHMapPoint* in = point;
							t = xFirst;
							do {
								((float*) out)[1] = (short) in->m_Height * scale.y + lift;
								((float*) out)[0] = ((float) t + ox) * scale.x;
								((float*) out)[2] = vz;
								t += step;
								out += stride;
								in++;
							} while (t <= xLast);
							vertex = (Vector*) out;
						}
#endif
					}

					if ((tile->m_Flags & 0xfe) != 0xe) {
						for (z = cz0; z < cz1; ) {
							int w = dx + 1;
							int a = (z - cz0) * w + vertexCount;
							int b = w + a;
							int zn = z + 1;

							sHMapPoint* next = mip->GetPoint(cx0, zn) + 1;

							if (cx0 < cx1) {
								int a1 = a + 1;

								for (int x = cx0; x < cx1; x++) {
									if ((next->m_Flags & 0x80) == 0) {
										AppendIndex(out, a);
										AppendIndex(out, b);
										AppendIndex(out, a1);
										AppendIndex(out, b);
										AppendIndex(out, (b + 1));
										AppendIndex(out, a1);
									}

									a++;
									a1++;
									b++;
									next++;
								}
							}

							z = zn;
						}
					}
					else {
						for (z = cz0; z < cz1; z++) {
							int w = dx + 1;
							int a = (z - cz0) * w + vertexCount;
							int b = w + a;

							if (z & 1) {
								if (cx0 < cx1) {
									for (int x = cx0; x < cx1; x++) {
										AppendIndex(out, a);
										AppendIndex(out, b);
										b++;
										AppendIndex(out, b);
										AppendIndex(out, a);
										a++;
										AppendIndex(out, b);
										AppendIndex(out, a);
									}
								}
							}
							else if (cx0 < cx1) {
								for (int x = cx0; x < cx1; x++) {
									AppendIndex(out, a);
									a++;
									AppendIndex(out, b);
									AppendIndex(out, a);
									AppendIndex(out, b);
									b++;
									AppendIndex(out, b);
									AppendIndex(out, a);
								}
							}
						}
					}

					vertexCount = needed;
				}
			}
		}

		p_group.NumFaces = (unsigned short) ((out - indices) / 3);
		p_group.NumVertices = (unsigned short) vertexCount;

		int cx = FloatToInt(centre.x * p_terrain->m_invTileSizeX - 0.5f);
		int cz = FloatToInt(centre.z * p_terrain->m_invTileSizeZ - 0.5f);

		if (cx < 0) {
			cx = 0;
		}
		else if (cx >= p_terrain->m_TilesX) {
			cx = p_terrain->m_TilesX - 1;
		}

		if (cz < 0) {
			cz = 0;
		}
		else if (cz >= p_terrain->m_TilesY) {
			cz = p_terrain->m_TilesY - 1;
		}

		tile = p_terrain->GetGridInfo(cx, cz);
		SubOffsetXZ(centre, p_terrain->m_Offset);
		lastX = tile->m_Mip[0].m_Width - 1;
		lastZ = tile->m_Mip[0].m_Height - 1;
		cx0 = FloatToInt(((centre.x - tile->m_Corner[0].m_Pos.m_X) * invX) * (float) lastX);
		cz0 = FloatToInt(((centre.z - tile->m_Corner[0].m_Pos.m_Z) * invZ) * (float) lastZ);
		ox = (float) (tile->m_OriginX - halfWidth);
		oy = (float) (tile->m_OriginY - halfHeight);

		if (cx0 < 0) {
			cx0 = 0;
		}

		if (cz0 < 0) {
			cz0 = 0;
		}

		if (cx0 > lastX) {
			cx0 = lastX;
		}

		if (cz0 > lastZ) {
			cz0 = lastZ;
		}

		point = tile->m_Mip[0].GetPoint(cx0, cz0);

		// original hand-written asm: the same vertex code for the one centre point.
#ifdef __i386__
		__asm {
			fild cz0
			fadd oy
			fmul scale.z
			fstp vz
			mov edx, p_out
			mov ecx, point
			mov eax, vz
			fild cx0
			fadd ox
			fild word ptr [ecx]
			fmul scale.y
			fadd lift
			fstp dword ptr [edx + 4]
			fmul scale.x
			fstp dword ptr [edx]
			mov dword ptr [edx + 8], eax
		}
#else // PORT: x86_64, the same operations in the same order
		{
			vz = ((float) cz0 + oy) * scale.z;
			((float*) p_out)[1] = (short) point->m_Height * scale.y + lift;
			((float*) p_out)[0] = ((float) cx0 + ox) * scale.x;
			((float*) p_out)[2] = vz;
		}
#endif
	}
}

// FUNCTION: LEGORACERS2 0x4ec2c0
void cDisplay::SetupTerrainResources(int p_value)
{
	if (p_value == 1) {
		cMaterialProps material; // the inline constructor clears 0x48, 0x54 and 0x4c
		cShadeProps params;

		unsigned char black = FloatToInt(0.0f);
		params.m_Diffuse.Alpha = black;
		params.m_Diffuse.Blue = black;
		params.m_Diffuse.Green = black;
		params.m_Diffuse.Red = black;
		*(int*) &params.m_Ambient = -1;
		params.m_Emissive = 0.0f;
		params.m_Power = 0.0f;
		black = FloatToInt(0.0f);
		params.m_Specular.Alpha = black;
		params.m_Specular.Blue = black;
		params.m_Specular.Green = black;
		params.m_Specular.Red = black;
		params.m_Opacity = 0.0f;
		params.m_Blend = (UsingHardwareTransformation() == 1) ? tSaturativeColour : tSaturativeAlpha;
		material.Convert(params);
		m_TerrainMaterial = LoadMaterial(material, 0);
		m_numVertices = 0x2420;
		m_pTerrainIndexBuffer = CreatePrimitiveBuffer(tTriangleStripPrimitive, 0x4a60);
		m_pTerrainIndexBuffer->SetDirectAccess(1);
	}
	else {
		m_pTerrainIndexBuffer->SetDirectAccess(0);
		m_pTerrainIndexBuffer->Delete();
	}
}
