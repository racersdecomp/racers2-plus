#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Terrain/Terrain Generic.h"

#include "Engine/Collision/Hull Model.h"

#include <math.h>

// Compilation unit 0x4c3f20 - 0x4c4e90 (cTerrain2 collision queries): 0x4c3f20 (jmp thunk) /
// 0x4c3f30: compiler-generated initialiser of this unit's TWOPI (from maths.h), not annotated.
// 0x4c4140, 0x4c41a0, 0x4c4200 and 0x4c4cb0 are cTerrain2 members (PS2 Terrain Collision.cpp: GetPmin,
// GetPmax, GetSupportPoint, BuildCollisionTerrain).

// Per-vertex "hole" flags of the patch built by BuildCollisionVertices, one per vertex. At most 90: this unit's
// TWOPI copy (maths.h) follows at 0x67a684.
// GLOBAL: LEGORACERS2 0x67a51c
int TerrainCollisionHollowedPoints[0x5a];

// FUNCTION: LEGORACERS2 0x4c3f40
int cTerrain2::GetCornerPoints(int p_x, int p_z, Vector* p_out)
{
	// Edge flags with nothing set, passed to sMapGrid::SetMipEdges.
	static sTerrainEdgeFlags NullMip = {0};

	if (p_x < 0) {
		return 0;
	}

	if (p_z < 0) {
		return 0;
	}

	if (p_x >= m_Width - 1) {
		return 0;
	}

	if (p_z >= m_Height - 1) {
		return 0;
	}

	sTerrainTile* tile = GetHeightMapGrid(p_x, p_z);

	if ((p_x - tile->m_OriginX) + 1 >= m_TileW || (p_z - tile->m_OriginY) + 1 >= m_TileH) {
		tile = 0;
	}

	float x0 = ((float) p_x - m_HalfWidth) * m_Scale.x;
	float x1 = x0 + m_Scale.x;
	float z0 = ((float) p_z - m_HalfHeight) * m_Scale.z;
	float z1 = z0 + m_Scale.z;
	// The four corners as ONE local array: elements 0, 2 and 3 live in registers, element 1 in its own slot;
	// the frame keeps all 16 bytes.
	sHMapPoint* corners[4];

	if (tile == 0) {
		corners[0] = GetHeightmapPoint(p_x, p_z);
		corners[1] = GetHeightmapPoint(p_x, p_z + 1);
		corners[2] = GetHeightmapPoint(p_x + 1, p_z);
		corners[3] = GetHeightmapPoint(p_x + 1, p_z + 1);
	} else {
		sMapGrid* mip = &tile->m_Mip[0];
		p_x = p_x - tile->m_OriginX;
		p_z = p_z - tile->m_OriginY;
		mip->SetMipEdges((signed char*) &NullMip);
		corners[0] = mip->GetPoint(p_x, p_z);
		corners[1] = mip->GetPoint(p_x, p_z + 1);
		corners[2] = mip->GetPoint(p_x + 1, p_z);
		corners[3] = mip->GetPoint(p_x + 1, p_z + 1);
	}

	p_out->x = x0;
	p_out->z = z0;
	p_out->y = (float) corners[0]->m_Height * m_Scale.y;
	p_out++;
	p_out->x = x0;
	p_out->z = z1;
	p_out->y = (float) corners[1]->m_Height * m_Scale.y;
	p_out++;
	p_out->x = x1;
	p_out->z = z0;
	p_out->y = (float) corners[2]->m_Height * m_Scale.y;
	p_out++;
	p_out->x = x1;
	p_out->z = z1;
	p_out->y = (float) corners[3]->m_Height * m_Scale.y;
	return !(corners[3]->m_Flags & 1);
}

// The terrain's lowest corner.
// FUNCTION: LEGORACERS2 0x4c4140
Vector cTerrain2::GetPmin() const
{
	cTerrain2* terrain = (cTerrain2*) this;
	float z = (float) -((terrain->m_Height + 1) / 2) * terrain->m_Scale.z;
	float y = (float) terrain->m_minHeight * terrain->m_Scale.y;
	float x = (float) -((terrain->m_Width + 1) / 2) * terrain->m_Scale.x;
	return Vector(x, y, z);
}

// The terrain's highest corner.
// FUNCTION: LEGORACERS2 0x4c41a0
Vector cTerrain2::GetPmax() const
{
	cTerrain2* terrain = (cTerrain2*) this;
	float z = (float) ((terrain->m_Height + 1) / 2) * terrain->m_Scale.z;
	float y = (float) terrain->m_maxHeight * terrain->m_Scale.y;
	float x = (float) ((terrain->m_Width + 1) / 2) * terrain->m_Scale.x;
	return Vector(x, y, z);
}

// The terrain surface under a point: p_a gets the point moved onto the surface, p_b the surface
// normal (both in world space); returns 1, or 0 (p_a the point itself, p_b up) off the terrain or
// over a hole.
// Back from the terrain's local frame: rotate the point and the normal, move the point.
static inline void TerrainToWorld(cTerrain2* terrain, Vector* p_a, Vector* p_b)
{
	*p_a *= *terrain->cObject::pPhysicsObject->GetRotationMat();
	*p_a += *terrain->cObject::pPhysicsObject->GetPosition();
	*p_b *= *terrain->cObject::pPhysicsObject->GetRotationMat();
}


// FUNCTION: LEGORACERS2 0x4c4200
int cTerrain2::GetSupportPoint(const Vector& p_pos, Vector& p_a, Vector& p_b)
{
	cTerrain2* terrain = this;
	Vector pos = p_pos;
	pos -= *terrain->cObject::pPhysicsObject->GetPosition();
	pos.TransposedMatMul(*terrain->cObject::pPhysicsObject->GetRotationMat());

	int xMin;
	int zMin;
	int xMax;
	int zMax;

	if (!terrain->GetTerrainCoverage(pos, 0.0f, xMin, zMin, xMax, zMax)) {
		p_a = pos;
		p_b = Vector(0.0f, 1.0f, 0.0f);
		TerrainToWorld(terrain, &p_a, &p_b);
		return 0;
	}

	sHMapPoint* points[4];
	Vector verts[4];
	sHMapPoint** pp = points;
	Vector* v = verts;

	for (int x = xMin; x <= xMin + 1; x++) {
		for (int z = zMin; z <= zMin + 1; z++) {
			sHMapPoint* point = terrain->GetHeightmapPoint(x, z);
			*pp = point;
			v->x = ((float) x - terrain->m_HalfWidth) * terrain->m_Scale.x;
			v->y = (float) point->m_Height * terrain->m_Scale.y;
			v->z = ((float) z - terrain->m_HalfHeight) * terrain->m_Scale.z;
			pp++;
			v++;
		}
	}

	if (points[3]->m_Flags & 1) {
		p_a = pos;
		p_b = Vector(0.0f, 1.0f, 0.0f);
		TerrainToWorld(terrain, &p_a, &p_b);
		return 0;
	}

	float dx = pos.x - verts[0].x;
	float dz = pos.z - verts[0].z;
	if (dx <= 0.0001f
		|| dz / dx
			<= (verts[3].z - verts[0].z) / (verts[3].x - verts[0].x)) {
		verts[1] = verts[3];
	}
	else {
		verts[2] = verts[3];
	}

	Vector a = verts[1];
	a -= verts[0];
	Vector b = verts[2];
	b -= verts[1];
	Vector n;
	n.Cross(a, b);

	Vector up(0.0f, 1.0f, 0.0f);
	float ny = n.Dot(up);
	if (AbsBits(ny) < 0.00001f) {
		return 0;
	}

	p_a = pos;
	// UNSURE-PAREN: both dot products bracketed, like the arguments of a subtraction macro
	p_a.AddScaled(up, ((n.Dot(verts[0])) - (pos.Dot(n))) / ny);
	n.Normalise();
	p_b = n;
	TerrainToWorld(terrain, &p_a, &p_b);
	return 1;
}

// Builds the vertices of the patch x0..x1, z0..z1 into the hull's mesh and the hole flags into
// TerrainCollisionHollowedPoints. Fails if the patch lies entirely below p_minY or has fewer than three open vertices.
// FUNCTION: LEGORACERS2 0x4c46e0
int cTerrain2::BuildCollisionVertices(scTerrain& p_hull, int p_x0, int p_z0, int p_x1, int p_z1, float p_minY)
{
	static sTerrainEdgeFlags NullMip = {0};

	sMapGrid* mip;
	sTerrainTile* tile;
	sTerrainTile* prevTile;
	sMapGrid* prevMip;
	float maxY = -2147483648.0f;
	int* flag = TerrainCollisionHollowedPoints;
	int open;
	scVertex* vert;
	int x;
	int z;

	p_hull.m_Mesh.m_numVerts = (p_x1 - p_x0 + 1) * (p_z1 - p_z0 + 1);
	vert = p_hull.m_Mesh.m_pVerts;
	float scaleX = m_Scale.x;
	float scaleY = m_Scale.y;
	float scaleZ = m_Scale.z;
	open = 0;
	prevTile = 0;
	prevMip = 0;
	tile = 0;
	mip = 0;

	for (x = p_x0; x <= p_x1; x++) {
		float fx = (float) x;
		for (z = p_z0; z <= p_z1; z++) {
			if (tile != 0) {
				if (x < tile->m_OriginX || x >= tile->m_OriginX + m_TileW || z < tile->m_OriginY
					|| z >= tile->m_OriginY + m_TileH) {
					// original: the second-last tile's z range is tested with the tile WIDTH (m_tileW)
					// The miss arm is written out twice (no prevTile / prevTile does not hold the point).
					if (prevTile != 0) {
						if (x >= prevTile->m_OriginX && x < prevTile->m_OriginX + m_TileW
							&& z >= prevTile->m_OriginY && z < prevTile->m_OriginY + m_TileW) {
							sTerrainTile* t = prevTile;
							prevTile = tile;
							tile = t;
							sMapGrid* m = prevMip;
							prevMip = mip;
							mip = m;
						}
						else {
							prevTile = tile;
							prevMip = mip;
							tile = 0;
						}
					}
					else {
						prevTile = tile;
						prevMip = mip;
						tile = 0;
					}
				}
			}

			if (tile == 0) {
				tile = GetHeightMapGrid(x, z);
				mip = &tile->m_Mip[0];
				mip->SetMipEdges((signed char*) &NullMip);
			}

			sHMapPoint* pt = mip->m_pData + ((z - tile->m_OriginY) * mip->m_Width - tile->m_OriginX + x);
			*flag = pt->m_Flags & 1;

			if (*flag == 0) {
				open++;
			}

			vert->m_Position.x = (fx - m_HalfWidth) * scaleX;
			vert->m_Position.y = (float) pt->m_Height * scaleY;
			vert->m_Position.z = ((float) z - m_HalfHeight) * scaleZ;
			Vector* normal = &vert->m_Normal;
			normal->x = (float) pt->m_NormalX * 0.007874016f;
			normal->y = (float) pt->m_NormalY * 0.007874016f;
			normal->z = (float) pt->m_NormalZ * 0.007874016f;

			if (vert->m_Position.y > maxY) {
				maxY = vert->m_Position.y;
			}

			vert++;
			flag++;
		}
	}

	if (p_minY > maxY) {
		return 0;
	}

	return open >= 3;
}

// Builds the two triangles of every cell of the (p_nx x p_nz) patch BuildCollisionVertices left in the
// hull's mesh, skipping the cells whose far corner is a hole.
// FUNCTION: LEGORACERS2 0x4c4970
void cTerrain2::BuildCollisionTriangles(scTerrain& p_hull, int p_nx, int p_nz, float p_unused)
{
	int stride = p_nz + 2;
	scTriangle* tri = p_hull.m_Mesh.m_pTris;
	scVertex* v00 = p_hull.m_Mesh.m_pVerts;
	scVertex* v01 = v00 + 1;
	scVertex* v11 = v01 + stride - 1;
	scVertex* v10 = v11 - 1;
	int* flag = &TerrainCollisionHollowedPoints[stride];
	p_hull.m_Mesh.m_numTris = p_nx * p_nz * 2;
	int i;
	int j;

	for (i = p_nx; i > 0; i--, v00++, v01++, v11++, v10++, flag++) {
		for (j = p_nz; j > 0; j--, v00++, v01++, v11++, v10++, flag++) {
			if (*flag != 0) {
				p_hull.m_Mesh.m_numTris -= 2;
			} else {
				float x0 = v00->m_Position.x;
				float y0 = v00->m_Position.y;
				float z0 = v00->m_Position.z;
				// Both triangles bracket every product (cross and plane distance): each bracket around a computed float
				// is one scheduler entry, and these 2 x 9 put the 81-entry window cuts where the original's are.
				float ax = v10->m_Position.x - x0;
				float ay = v10->m_Position.y - y0;
				float az = v10->m_Position.z - z0;
				float bx = v01->m_Position.x - x0;
				float by = v01->m_Position.y - y0;
				float bz = v01->m_Position.z - z0;
				float cx = v11->m_Position.x - x0;
				float cy = v11->m_Position.y - y0;
				float cz = v11->m_Position.z - z0;
				float nx;
				float ny;
				float nz;
				float inv;

				tri->m_Verts[0] = v00;
				tri->m_Verts[1] = v01;
				tri->m_Verts[2] = v11;
				nx = (cz * by) - (cy * bz);
				ny = (cx * bz) - (cz * bx);
				nz = (cy * bx) - (cx * by);
				inv = 1.0f / sqrtf((nz * nz + ny * ny) + nx * nx);
				nx = inv * nx;
				ny = inv * ny;
				nz = inv * nz;
				tri->m_D = ((nz * z0) + (ny * y0)) + (nx * x0);
				tri->m_Normal.x = nx;
				tri->m_Normal.y = ny;
				tri->m_Normal.z = nz;
				tri++;

				tri->m_Verts[0] = v00;
				tri->m_Verts[1] = v11;
				tri->m_Verts[2] = v10;
				nx = (cy * az) - (cz * ay);
				ny = (cz * ax) - (cx * az);
				nz = (cx * ay) - (cy * ax);
				inv = 1.0f / sqrtf((nz * nz + ny * ny) + nx * nx);
				nx = inv * nx;
				ny = inv * ny;
				nz = inv * nz;
				tri->m_D = ((nz * z0) + (ny * y0)) + (nx * x0);
				tri->m_Normal.x = nx;
				tri->m_Normal.y = ny;
				tri->m_Normal.z = nz;
				tri++;
			}
		}
	}
}

// Builds the triangles of the cells x0..x1, z0..z1 (at most 9 x 8 of them) into the hull's mesh.
// FUNCTION: LEGORACERS2 0x4c4bf0
void cTerrain2::BuildCollisionMesh(scTerrain& p_hull, int p_x0, int p_z0, int p_x1, int p_z1, float p_minY)
{
	p_hull.m_Mesh.m_numTris = 0;
	p_hull.m_Mesh.m_numVerts = 0;
	int nx = p_x1 - p_x0;
	int nz = p_z1 - p_z0;

	if (nx * nz > 0x48) {
		if (nx > 9) {
			nx = 9;
			p_x0 = (p_x1 + -9 + p_x0) / 2;
			p_x1 = p_x0 + 9;
		}

		if (nz > 8) {
			nz = 8;
			p_z0 = (p_z0 + -8 + p_z1) / 2;
			p_z1 = p_z0 + 8;
		}
	}

	if (!BuildCollisionVertices(p_hull, p_x0, p_z0, p_x1, p_z1, p_minY)) {
		p_hull.m_Mesh.m_numVerts = 0;
		p_hull.m_Mesh.m_numTris = 0;
		return;
	}

	BuildCollisionTriangles(p_hull, nx, nz, p_minY);
}

// Builds the terrain triangles under a sphere (p_centre, p_radius) into the hull.
// FUNCTION: LEGORACERS2 0x4c4cb0
void cTerrain2::BuildCollisionTerrain(scTerrain& p_hull, const Vector& p_centre, float p_radius)
{
	cTerrain2* terrain = this;
	const Vector* pos = &p_centre;
	float radius = p_radius;
	int xMin;
	int zMin;
	int xMax;
	int zMax;

	terrain->GetTerrainCoverage(*pos, radius, xMin, zMin, xMax, zMax);

	if (xMax > xMin && zMax > zMin) {
		terrain->BuildCollisionMesh(p_hull, xMin, zMin, xMax, zMax, pos->y - radius);
		return;
	}

	p_hull.m_Mesh.m_numVerts = 0; p_hull.m_Mesh.m_numTris = 0;
}

// The grid range (in cells, clamped to the terrain) covered by a circle around a point; false if it
// does not touch the terrain.
// FUNCTION: LEGORACERS2 0x4c4d30
int cTerrain2::GetTerrainCoverage(const Vector& p_pos, float p_radius, int& p_xMin, int& p_zMin, int& p_xMax, int& p_zMax)
{
	Vector pos = p_pos;
	float cx = (pos.x * m_invScale.x) + m_HalfWidth;
	float cz = pos.z * m_invScale.z + m_HalfHeight;
	float rx = p_radius * m_invScale.x;
	float rz = p_radius * m_invScale.z;
	int outside;

	p_xMin = FloatToInt((cx - rx) - 0.5f);
	p_xMax = FloatToInt((rx + cx) + 0.5f);
	p_zMin = FloatToInt((cz - rz) - 0.5f);
	p_zMax = FloatToInt((rz + cz) + 0.5f);

	if (p_xMax > 0 && p_zMax > 0) {
		outside = 0;
	} else {
		outside = 1;
	}

	if (p_xMin < 0) {
		p_xMin = 0;
	}

	if (p_zMin < 0) {
		p_zMin = 0;
	}

	if (p_xMax >= m_Width) {
		p_xMax = m_Width - 1;
	}

	if (p_zMax >= m_Height) {
		p_zMax = m_Height - 1;
	}

	int bad;
	if (p_xMin < m_Width - 1 && p_zMin < m_Height - 1) {
		bad = 0;
	} else {
		bad = 1;
	}

	return !(bad | outside);
}
