#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/Unique Blocks.h"

#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/Brick Collision.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Game Objects/Plus Chop.h"
#include "Game Code/Game Objects/Plus Vehicle.h" // PLUS
#include "Engine/Core/File Support.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Game Code/Overlay/Loading Screens.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Slot.h"

#include <math.h>
#include <string.h>

// Unit 0x404a30 - 0x405f50: the second half of cLegoUniqueBlocks (Unique Blocks.cpp is the first): it loads
// the models of the bricks, makes the turned copies and works out each copy's bounding box and its
// offset from the grid. 0x404a20 (jmp thunk) / 0x404a30 is the maths.h 2 pi initialiser (not
// annotated; the TWOPI copy at 0x553a4c). 0x405f40 onward are the initialisers of the next unit.


// Loads the models of the bricks that are used (the mask is made from the world's lists and the
// lists of the cLegoUniqueBlocks description), makes the turned copies of the ones that can turn and
// reports the progress. p_turn: make the copies.
// FUNCTION: LEGORACERS2 0x404a40
void cLegoUniqueBlocks::InitialiseUniqueModelBlocks(int p_turn)
{
	// One word per brick: bit 0 = used, bit n = used turned by n quarter turns; 0xf = all.
	static int BlockMask[0x200];

	float range = FDIFF(m_ProgressEnd, m_ProgressStart);
	cLoadingScreensManager* progress = 0;
	if (m_ProgressStart >= 0.0f && m_ProgressEnd >= 0.0f) {
		progress = gTheGameManager.pLoadingScreensManager;
	}

	for (int n = 0; n < m_Count; n++) {
		BlockMask[n] = 0;
	}
	SetUniqueBlockMask(m_GenericList, BlockMask, -1);
	SetUniqueBlockMask(m_WorldList, BlockMask, -1);
	PlusSpecial::MarkBricks(BlockMask, m_Count, m_ppCars, m_numCars, m_numGarageCars > 0); // PLUS
	if (m_numGarageCars > 0 && PlusSpecial::Kinds()) { // the front end
		PlusVehicle::HoldPictures(); // PLUS
		PlusChop::HoldPictures();
	}

	int i;
	if (m_numGarageCars + m_numCars != 0) {
		for (i = 0; i < m_numGarageCars + m_numCars; i++) {
			sBrickCreationWrapper** list;
			int index;
			if (i < m_numCars) {
				list = m_ppCars;
				index = i;
			}
			else {
				list = m_ppGarageCars;
				index = i - m_numCars;
			}
			sBrickCreationWrapper* car = list[index];
			for (int k = 0; k < car->ActiveBricks; k++) {
				BlockMask[car->BrickData[k].UniqueID] |= 1;
				BlockMask[car->BrickData[k].UniqueID] |= 1 << car->BrickData[k].UniqueRotation;
			}
		}
	}

	int count = m_Count;
	m_numModels = count;
	float step = 0.8f / (float) count;
	for (i = 0; i < m_Count; i++) {
		if (progress) {
			progress->SetLoadingProgress((float) (i + 1) * step * range + m_ProgressStart);
			progress->Update(0);
		}
		sUniqueBlockData* brick = &m_Bricks[i];

		if (BlockMask[i] == 0) {
			brick->m_InUse = 0;
			for (int v = 0; v < 4; v++) {
				brick->m_Variants[v].m_pModel = 0;
			}
			continue;
		}

		tBrickType category;
		brick->m_InUse = 1;
		brick->m_Variants[0].m_pModel = cModel::Read((const char*) GetName(i, category), 1, 0, 1);
		brick->m_Id = i;
		CentreUniqueModel(brick);
		cModel* model = brick->m_Variants[0].m_pModel;
		for (int v = 1; v < 4; v++) {
			if (p_turn && (BlockMask[i] & (1 << v)) && category) {
				brick->m_Variants[v].m_Min = brick->m_Variants[0].m_Min;
				brick->m_Variants[v].m_Max = brick->m_Variants[0].m_Max;
				cModel* copy = new cModel;
				brick->m_Variants[v].m_pModel = copy;
				*copy = *model;
				RotateUniqueModel(brick, v);
				GridAlignUniqueModel(brick, v);
			}
			else {
				brick->m_Variants[v].m_pModel = 0;
			}
		}
		GridAlignUniqueModel(brick, 0);
	}

	if (progress) {
		progress->SetLoadingProgress(range * 0.9f + m_ProgressStart);
		progress->Update(0);
	}
	if (m_UseCollision) {
		m_pCollision->ReadBrickCollisionData();
	}
	if (progress) {
		progress->SetLoadingProgress(range + m_ProgressStart);
		progress->Update(0);
	}
}

// Frees the models, last brick and last rotation first.
// FUNCTION: LEGORACERS2 0x404e00
void cLegoUniqueBlocks::ShutDownUniqueModelBlocks()
{
	if (m_numGarageCars > 0 && PlusSpecial::Kinds()) {
		PlusChop::ReleasePictures(); // PLUS
		PlusVehicle::ReleasePictures();
	}
	for (int i = m_Count - 1; i >= 0; i--) {
		sUniqueBlockData* brick = &m_Bricks[i];
		for (int variant = 3; variant >= 0; variant--) {
			cModel* model = brick->m_Variants[variant].m_pModel;
			if (model) {
				if (variant == 0) {
					ModelTracker.DeleteModel(model);
				}
				else {
					delete model;
				}
			}
		}
	}
}

// Reads a list of brick names and marks the bricks: all rotations in p_mask (when given) and the
// slot's bit in the brick's m_worldMask.
// FUNCTION: LEGORACERS2 0x404e70
int cLegoUniqueBlocks::SetUniqueBlockMask(const sFileName& p_name, int* p_mask, int p_slot)
{
	if (p_name.Name[0] == 0) {
		return 0;
	}

	cFile file(p_name.Name, tFileRead, 0);
	int size = file.Size();
	char* buffer = (char*) cMemorySystem::GetMemorySys()->GetMemory(size + 0x40, "temp buffer for Unique Blocks mask");
	file.Read(buffer, size, 1);
	file.CloseFile();

	char* end = buffer + size - 1;
	char* cursor = buffer;
	*end = 0;

	sUniqueBlockDataFromUBFile info;
	int done;
	do {
		done = ParseUniqueBricksLine(&cursor, end, &info, 1);
		if (info.m_Name.Name[0]) {
			int id = GetUniqueIDFromName(info.m_Name);
			if (id > -1) {
				if (p_mask) {
					p_mask[id] |= 0xf;
				}
				if (p_slot >= 0 && p_slot < 5) {
					m_Bricks[id].m_WorldMask |= 1 << p_slot;
				}
			}
		}
	} while (!done);

	cMemorySystem::GetMemorySys()->FreeMemory(buffer);
	return 1;
}

// Marks the bricks of the three lists of a world.
// FUNCTION: LEGORACERS2 0x404f90
void cLegoUniqueBlocks::SetWorldMask(int p_world, const sFileName& p_generic, const sFileName& p_list, const sFileName& p_extra)
{
	SetUniqueBlockMask(p_generic, 0, p_world);
	SetUniqueBlockMask(p_list, 0, p_world);
	SetUniqueBlockMask(p_extra, 0, p_world);
}

// The model of a brick in a rotation.
// FUNCTION: LEGORACERS2 0x404fd0
cModel* cLegoUniqueBlocks::GetUniqueModel(int p_brick, int p_rot)
{
	return m_Bricks[p_brick].m_Variants[p_rot].m_pModel;
}

// Turns the copy of the model by p_rot quarter turns about the vertical axis (positions, normals and
// the texture coordinates of the pin / hole meshes) and rotates the bounding box.
// FUNCTION: LEGORACERS2 0x404ff0
void cLegoUniqueBlocks::RotateUniqueModel(sUniqueBlockData* p_brick, int p_rot)
{
	cModel* model = p_brick->m_Variants[p_rot].m_pModel;
	int meshCount = model->pDetailLevels->NumRenderGroups;
	int i;

	for (i = 0; i < meshCount; i++) {
		cVertexBuffer* vb = model->pDetailLevels->pRenderGroups[i].pVertexBuffer;
		vb->Open(0, vb->GetNumVertices(), 0, 0);
		vb->SetVertex(0);
		for (int n = vb->GetNumVertices(); n > 0; n--) {
			Vector* pos = vb->GetVector();
			Vector* normal = vb->GetNormal();
			switch (p_rot) {
			case 3: {
				float oldZ = pos->z;
				pos->z = pos->x;
				pos->x = -oldZ;
				oldZ = normal->z;
				normal->z = normal->x;
				normal->x = -oldZ;
				break;
			}
			case 2:
				pos->x = -pos->x;
				pos->z = -pos->z;
				normal->x = -normal->x;
				normal->z = -normal->z;
				break;
			case 1: {
				float oldZ = pos->z;
				pos->z = -pos->x;
				pos->x = oldZ;
				oldZ = normal->z;
				normal->z = -normal->x;
				normal->x = oldZ;
				break;
			}
			}
			vb->SetNextVertex();
		}
		vb->Close(1);
	}

	for (i = 0; i < meshCount; i++) {
		cRenderGroup* mesh = &model->pDetailLevels->pRenderGroups[i];
		if (UniquePinTypeTextureExists(mesh)) {
			int set = mesh->FindLayer(0)->CoordIndex & 0xf;
			cVertexBuffer* vb = mesh->pVertexBuffer;
			vb->Open(0, vb->GetNumVertices(), 0, 0);
			vb->SetVertex(0);
			for (int n = vb->GetNumVertices(); n > 0; n--) {
				vb->GetVector();
				cTextureUV* uv = vb->GetTextureCoord(set);
				switch (p_rot) {
				case 3: {
					float oldZ = uv->V;
					uv->V = uv->U;
					uv->U = -oldZ;
					break;
				}
				case 2:
					uv->U = -uv->U;
					uv->V = -uv->V;
					break;
				case 1: {
					float oldZ = uv->V;
					uv->V = -uv->U;
					uv->U = oldZ;
					break;
				}
				}
				vb->SetNextVertex();
			}
			vb->Close(1);
		}
	}

	Vector min = p_brick->m_Variants[0].m_Min;
	Vector max = p_brick->m_Variants[0].m_Max;
	switch (p_rot) {
	case 3: {
		float oldZ = min.z;
		min.z = min.x;
		min.x = -oldZ;
		oldZ = max.z;
		max.z = max.x;
		max.x = -oldZ;
		break;
	}
	case 2:
		min.x = -min.x;
		min.z = -min.z;
		max.x = -max.x;
		max.z = -max.z;
		break;
	case 1: {
		float oldZ = min.z;
		min.z = -min.x;
		min.x = oldZ;
		oldZ = max.z;
		max.z = -max.x;
		max.x = oldZ;
		break;
	}
	}
	// The original copies the whole upper corner before ordering the two (its y is never read).
	Vector old = max;
	if (min.x > max.x) {
		max.x = min.x;
		min.x = old.x;
	}
	if (min.z > max.z) {
		max.z = min.z;
		min.z = old.z;
	}
	p_brick->m_Variants[p_rot].m_Min = min;
	p_brick->m_Variants[p_rot].m_Max = max;
}

// Snaps the rotation's box to the grid (m_gridWidth across, m_gridHeight high) around the stud / pin
// position and works out the offset of the model's origin from the grid.
// FUNCTION: LEGORACERS2 0x405330
void cLegoUniqueBlocks::GridAlignUniqueModel(sUniqueBlockData* p_brick, int p_rot)
{
	float invGrid = 1.0f / m_GridWidth;
	Vector shift;
	shift.x = 0.0f;
	shift.y = 0.0f;
	shift.z = 0.0f;
	cModel* model = p_brick->m_Variants[p_rot].m_pModel;
	int meshCount = model->pDetailLevels->NumRenderGroups;
	Vector min = p_brick->m_Variants[p_rot].m_Min;
	Vector size = p_brick->m_Variants[p_rot].m_Max;
	float invHeight = 1.0f / m_GridHeight;
	size -= min;

	// Dead in the original too (the result is never read), but the compiler kept the loop.
	int remainder[2];
	for (int axis = 0; axis < 2; axis++) {
		float comp = axis == 0 ? size.x : size.z;
		if ((float) FloatToInt(comp * invGrid) * m_GridWidth != comp) {
			remainder[axis] = 0;
		}
	}

	Vector centre = size;
	centre *= 0.5f;
	centre.y = min.y;
	centre.x += min.x;
	centre.z += min.z;

	int found = 0;
	Vector base;
	for (int meshIndex = 0; meshIndex < meshCount; meshIndex++) {
		cRenderGroup* mesh = &model->pDetailLevels->pRenderGroups[meshIndex];
		Vector pos;
		if (UniquePinTypeTextureExists(mesh) && GetPointOnGridFromRenderGroup(mesh, pos)) {
			pos.x = pos.x - centre.x;
			pos.y = pos.y - min.y;
			pos.z = pos.z - centre.z;
			float cellX = pos.x * invGrid;
			float cellY = pos.y * invHeight;
			float cellZ = pos.z * invGrid;
			int indexX = FloatToInt(cellX);
			int indexY = FloatToInt(cellY);
			int indexZ = FloatToInt(cellZ);
			float fracX = cellX - (float) indexX;
			float fracY = cellY - (float) indexY;
			float fracZ = cellZ - (float) indexZ;
			if (fracX > 0.0f) {
				fracX = fracX - 1.0f;
			}
			if (fracY > 0.4f) {
				fracY = fracY - 1.0f;
			}
			if (fracY < -0.6f) {
				fracY = fracY + 1.0f;
			}
			if (fracZ > 0.0f) {
				fracZ = fracZ - 1.0f;
			}
			shift.x = fracX * m_GridWidth;
			shift.y = fracY * m_GridHeight;
			shift.z = fracZ * m_GridWidth;
			found = 1;
			break;
		}
	}
	if (!found) {
		float sx = size.x * invGrid;
		if (FloatToInt(sx) & 1) {
			shift.x = -(m_GridWidth * 0.5f);
		}
		float sz = size.z * invGrid;
		if (FloatToInt(sz) & 1) {
			shift.z = -(m_GridWidth * 0.5f);
		}
	}

	if (p_brick->m_Category == 0 && FindSeatPosition(p_brick->m_Id, p_rot, base, 0)) {
		float height = (base.y - min.y) * invHeight;
		float rounded = (float) FloatToInt(height + 0.49f);
		shift.y = -((rounded - height) * m_GridHeight);
	}

	// The snapped box: `lo` is the new minimum corner, `pos` the new maximum corner.
	float minX;
	Vector lo = centre;
	lo.x = minX = lo.x + shift.x;
	lo.z += shift.z;
	float limit = p_brick->m_Variants[p_rot].m_Min.x + 0.01f;
	if (limit < lo.x) {
		do {
			lo.x -= m_GridWidth;
		} while (lo.x > limit);
	}
	float limitZ = p_brick->m_Variants[p_rot].m_Min.z + 0.01f;
	while (lo.z > limitZ) {
		lo.z -= m_GridWidth;
	}
	p_brick->m_Variants[p_rot].m_Min = lo;
	Vector pos = centre;
	pos.x = minX;
	pos.z += shift.z;
	float limitMaxX = p_brick->m_Variants[p_rot].m_Max.x - 0.01f;
	if (limitMaxX > pos.x) {
		do {
			pos.x += m_GridWidth;
		} while (pos.x < limitMaxX);
	}
	while (pos.y < p_brick->m_Variants[p_rot].m_Max.y) {
		pos.y += m_GridHeight;
	}
	float limitMaxZ = p_brick->m_Variants[p_rot].m_Max.z - 0.01f;
	while (pos.z < limitMaxZ) {
		pos.z += m_GridWidth;
	}
	p_brick->m_Variants[p_rot].m_Max = pos;

	int cellsX = FloatToInt((pos.x - lo.x) * invGrid);
	int cellsZ = FloatToInt((pos.z - lo.z) * invGrid);
	p_brick->m_Variants[p_rot].m_Offset = lo;
	p_brick->m_Variants[p_rot].m_Offset.x =
		(float) (cellsX >> 1) * m_GridWidth + p_brick->m_Variants[p_rot].m_Offset.x;
	p_brick->m_Variants[p_rot].m_Offset.y = shift.y + p_brick->m_Variants[p_rot].m_Offset.y;
	p_brick->m_Variants[p_rot].m_Offset.z =
		(float) (cellsZ >> 1) * m_GridWidth + p_brick->m_Variants[p_rot].m_Offset.z;
	p_brick->m_Variants[p_rot].m_Offset *= -1.0f;
}

// The bounding box of rotation 0 over every vertex of every mesh.
// FUNCTION: LEGORACERS2 0x405820
void cLegoUniqueBlocks::CentreUniqueModel(sUniqueBlockData* p_brick)
{
	Vector min;
	Vector max;
	min.x = 9999.9f;
	min.y = 9999.9f;
	min.z = 9999.9f;
	max.x = -9999.9f;
	max.y = -9999.9f;
	max.z = -9999.9f;

	cModel* model = p_brick->m_Variants[0].m_pModel;
	int meshCount = model->pDetailLevels->NumRenderGroups;
	if (meshCount > 0) {
		for (int meshIndex = 0; meshIndex < meshCount; meshIndex++) {
			cVertexBuffer* vb = model->pDetailLevels->pRenderGroups[meshIndex].pVertexBuffer;
			vb->Open(0, vb->GetNumVertices(), 0, 0);
			vb->SetVertex(0);
			for (int n = vb->GetNumVertices(); n > 0; n--) {
				{
					Vector* vertex = vb->GetVector();
					if (vertex->x < min.x) {
						min.x = vertex->x;
					}
					if (vertex->x > max.x) {
						max.x = vertex->x;
					}
					if (vertex->y < min.y) {
						min.y = vertex->y;
					}
					if (vertex->y > max.y) {
						max.y = vertex->y;
					}
					if (vertex->z < min.z) {
						min.z = vertex->z;
					}
					if (vertex->z > max.z) {
						max.z = vertex->z;
					}
					vb->SetNextVertex();
				}
			}
			vb->Close(0);
		}
	}

	sUniqueBrickVariant* variant = p_brick->m_Variants;
	variant->m_Min = min;
	variant->m_Max = max;
}

// Substring test: is p_needle in p_haystack?
// FUNCTION: LEGORACERS2 0x4059a0
int cLegoUniqueBlocks::FindStringInString(char* p_needle, char* p_haystack)
{
	int needleLength = (int) strlen(p_needle);
	int start = 0;
	int length = (int) strlen(p_haystack);
	int matched = 0;
	for (; start < length;) {
		if (p_needle[matched] == p_haystack[matched + start]) {
			matched++;
		}
		else {
			start = matched + start + 1;
			matched = 0;
		}
		if (matched == needleLength) {
			return 1;
		}
	}
	return 0;
}

// The pin / hole meshes: the ones whose layer-0 texture name has PIN (but not PINK), HOLE or UND in it.
// Returns the vertex count of the mesh.
// FUNCTION: LEGORACERS2 0x405a00
int cLegoUniqueBlocks::UniquePinTypeTextureExists(cRenderGroup* p_mesh)
{
	cTextureBlend* layer = p_mesh->FindLayer(0);
	int id = layer ? layer->TextureIndex : -1;
	char* name = gpRenderer->GetTexture(id)->m_Name;
	if ((cLegoUniqueBlocks::FindStringInString("PIN", name) && !cLegoUniqueBlocks::FindStringInString("PINK", name)) || cLegoUniqueBlocks::FindStringInString("HOLE", name) || cLegoUniqueBlocks::FindStringInString("UND", name)) {
		return p_mesh->pVertexBuffer->GetNumVertices();
	}
	return 0;
}

// The centre of a pin mesh's footprint when it is a whole number of grid cells wide (or narrower
// than one cell); writes x, the top y and z to p_out.
// FUNCTION: LEGORACERS2 0x405ab0
int cLegoUniqueBlocks::GetPointOnGridFromRenderGroup(cRenderGroup* p_mesh, Vector& p_out)
{
	cVertexBuffer* vb = p_mesh->pVertexBuffer;
	int n = vb->GetNumVertices();
	if (n != 0) {
		Vector min;
		min.x = 3.4028235e+38f;
		min.y = 3.4028235e+38f;
		min.z = 3.4028235e+38f;
		Vector max;
		max.x = -3.4028235e+38f;
		max.y = -3.4028235e+38f;
		max.z = -3.4028235e+38f;
		vb->Open(0, n, 0, 0);
		for (int i = 0; i < n; i++) {
			vb->SetVertex(i);
			Vector* vertex = vb->GetVector();
			if (vertex->x < min.x) {
				min.x = vertex->x;
			}
			if (vertex->y < min.y) {
				min.y = vertex->y;
			}
			if (vertex->z < min.z) {
				min.z = vertex->z;
			}
			if (vertex->x > max.x) {
				max.x = vertex->x;
			}
			if (vertex->y > max.y) {
				max.y = vertex->y;
			}
			if (vertex->z > max.z) {
				max.z = vertex->z;
			}
		}
		vb->Close(0);

		Vector centre = min;
		centre += max;
		centre *= 0.5f;
		Vector size = max;
		size -= min;

		float cellsX = (1.0f / m_GridWidth) * size.x;
		if (cellsX < 0.02f) {
			return 0;
		}
		if (cellsX < 0.9f) {
			p_out.x = m_GridWidth * 0.5f + centre.x;
		}
		else {
			if (fabs(cellsX - (float) FloatToInt(cellsX)) >= 0.05f) {
				return 0;
			}
			p_out.x = min.x;
		}
		p_out.y = max.y;
		float cellsZ = (1.0f / m_GridWidth) * size.z;
		if (cellsZ < 0.02f) {
			return 0;
		}
		if (cellsZ < 0.9f) {
			p_out.z = m_GridWidth * 0.5f + centre.z;
			return 1;
		}
		if (fabs(cellsZ - (float) FloatToInt(cellsZ)) >= 0.05f) {
			return 0;
		}
		p_out.z = min.z;
		return 1;
	}
	return 0;
}

// The seat position of a brick: the average x / z of the SEAT_POS mesh's vertices, y at the lowest
// float; p_flag adds the rotation's offset.
// FUNCTION: LEGORACERS2 0x405cf0
int cLegoUniqueBlocks::FindSeatPosition(int p_brick, int p_rot, Vector& p_out, int p_flag)
{
	p_out = Vector(0.0f, 0.0f, 0.0f);
	sUniqueBlockData* brick = &m_Bricks[p_brick];
	if (brick->m_Category != 0) {
		return 0;
	}

	int found = 0;
	cModel* model = brick->m_Variants[p_rot].m_pModel;
	int meshCount = model->pDetailLevels->NumRenderGroups;
	for (int meshIndex = 0; meshIndex < meshCount; meshIndex++) {
		cRenderGroup* mesh = &model->pDetailLevels->pRenderGroups[meshIndex];
		int n = UniqueSeatPosTextureExists(mesh);
		if (n) {
			cVertexBuffer* vb = mesh->pVertexBuffer;
			found = 1;
			float highest = -3.4028235e+38f;
			vb->Open(0, n, 0, 0);
			vb->SetVertex(0);
			for (int i = 0; i < n; i++) {
				Vector* vertex = vb->GetVector();
				p_out.x = p_out.x + vertex->x;
				p_out.y = p_out.y + vertex->y;
				p_out.z = vertex->z + p_out.z;
				if (vertex->y > highest) {
					highest = vertex->y;
				}
				vb->SetNextVertex();
			}
			vb->Close(0);
			float inverse = 1.0f / (float) n;
			p_out.y = highest;
			p_out.x = inverse * p_out.x;
			p_out.z = inverse * p_out.z;
			break;
		}
	}

	if (p_flag && found) {
		Vector offset = m_Bricks[p_brick].m_Variants[p_rot].m_Offset;
		p_out.x = offset.x + p_out.x;
		p_out.y = offset.y + p_out.y;
		p_out.z = offset.z + p_out.z;
	}
	return found;
}

// The vertex count of the SEAT_POS mesh (the layer-0 texture is named SEAT_POS), else 0.
// FUNCTION: LEGORACERS2 0x405ed0
int cLegoUniqueBlocks::UniqueSeatPosTextureExists(cRenderGroup* p_mesh)
{
	cTextureBlend* layer = p_mesh->FindLayer(0);
	int id = layer ? layer->TextureIndex : -1;
	char* name = gpRenderer->GetTexture(id)->m_Name;
	if (cLegoUniqueBlocks::FindStringInString("SEAT_POS", name)) {
		return p_mesh->pVertexBuffer->GetNumVertices();
	}
	return 0;
}
