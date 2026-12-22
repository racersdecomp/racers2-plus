#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/Brick Builder.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/maths.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Core/Memory.h"
#include "Engine/Objects/Object Flags.h"

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Car Builder/Car Builder.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Game Objects/Lego Car.h"




// 0x401000 / 0x401010: dynamic initialiser of this unit's copy of TWOPI (maths.h).

// Unit constants (loaded, not folded, so they need to be real objects).

// 0x52f2d0 (1.0) and 0x52f2d4 (-1.0): the shared engine pool, engineconsts.h (not annotated).

// 0x401050 / 0x401060: dynamic initialiser of NoName.

// 0x401070 / 0x401080

// 0x4010a0 / 0x4010b0

// 0x4010d0 / 0x4010e0
// GLOBAL: LEGORACERS2 0x5537e8
sFileName UniqueBrickNamesGeneric = sFileName("game data\\objects\\bricks\\UniqueBricksGeneric.txt");

// 0x4010f0 / 0x401100
// GLOBAL: LEGORACERS2 0x553140
sBrickFileList UniqueBrickNamesWorldSpecific;

// 0x401150 / 0x401160
// GLOBAL: LEGORACERS2 0x5533c0
sSpecialBrickFileList UniqueBrickNamesWorldSpecificSpecial;

// Swaps x and z of a cell for an odd rotation.
inline void RotateCell(sBCDGridVector* p_out, const sBCDGridVector* p_in, int p_rot)
{
	if (p_rot & 1) {
		p_out->m_X = p_in->m_Z;
		p_out->m_Y = p_in->m_Y;
		p_out->m_Z = p_in->m_X;
	} else {
		*p_out = *p_in;
	}
}

// FloatToInt: maths.h.

inline char ToCellCoord(float p_v, float p_inv)
{
	return (char) FloatToInt(p_v * p_inv);
}

// The 36 "peg" objects are plain static objects with the wheel models (Lego Car.cpp).

// WheelData: Car Builder Entry.h (sCarBuilderEntry[41], the same 0x28-byte layout)

// A rotation from a vector part and w.

// Creates the bricks and pegs of the builder.
// FUNCTION: LEGORACERS2 0x4011b0
void cBrickManager::InitialiseObject()
{
	m_pUniqueBricks = FUN_inline_SecondaryManager()->pUniqueBlocksManager;
	for (int i = 0; i < 5; i++) {
		if (m_Worlds & (1 << i)) {
			m_pUniqueBricks->SetWorldMask(i, UniqueBrickNamesGeneric, *(&(&UniqueBrickNamesWorldSpecific.m_Sandy)[i]), sFileName(""));
		}
	}

	m_numActive = 0;
	m_numBricks = 0;
	m_Current = -1;
	m_pCurrentBrick = 0;
	m_Held = -1;
	m_pHeldBrick = 0;
	m_ppBricks = (cLegoBrickObject**) cMemorySystem::GetMemorySys()->GetMemory(36 * sizeof(cLegoBrickObject*), /* PORT: was 0x90 */ "lego brick array in brickmanager");
	m_HasSavedBricks = 0;
	int n = 0x24;
	do {
		m_ppBricks[m_numBricks] = cLegoBrickUtils::CreateALegoBrick();
		n--;
		m_numBricks++;
	} while (n != 0);

	sInitGeneralStatic desc(sInitCObject(cObjectControl(1, 1, 1, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.0f, 0));
	for (int wheel = 0; wheel < 9; wheel++) {
		AsFileName(desc.m_Model) = gLegoWheelModelFileNames[wheel];
		for (int corner = 0; corner < 4; corner++) {
			cGeneralStatic* object = new cGeneralStatic(9, &desc);
			m_Pegs[wheel][corner] = object;
			object->InitialiseObject();
			m_Pegs[wheel][corner]->GetControl().SetNoAutoDelete(1);
		}
	}

	InitialiseGrid();
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x401420
void cBrickManager::ShutDownObject()
{
	cObject::ShutDownObject();
	ShutDownGrid();
	for (int i = 8; i >= 0; i--) {
		for (int j = 3; j >= 0; j--) {
			m_Pegs[i][j]->ShutDownObject();
			delete m_Pegs[i][j];
		}
	}

	int k = 0x23;
	do {
		cLegoBrickUtils::DestroyALegoBrick(m_ppBricks[k]);
		k--;
	} while (k >= 0);

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppBricks);
}

// Snaps a cell to the best grid position for a brick and returns that position in world space
// (the inline's arguments are evaluated before the call's pushes: INLINE-ARG-PREEVAL).
static inline int FindFitAndPos(cBrickManager* p_mgr, int p_brick, int p_rot, sBCDGridVector* p_cell, int p_flag, Vector* p_pos)
{
	int fit = p_mgr->FindBestGridPos(p_brick, p_rot, *p_cell, p_flag);
	p_mgr->GetWorldPosFromGridPos(*p_pos, *p_cell);
	return fit;
}

// Per-axis difference of two grid cells.
static inline void CellDelta(const sBCDGridVector& p_a, const sBCDGridVector& p_b, int& p_x, int& p_y, int& p_z)
{
	p_x = p_a.m_X - p_b.m_X;
	p_y = p_a.m_Y - p_b.m_Y;
	p_z = p_a.m_Z - p_b.m_Z;
}

// Moves or rotates the brick being held by one step according to the controller.
// FUNCTION: LEGORACERS2 0x401490
void cBrickManager::Update(float p_time, sEdgeControlData& p_input)
{
	if (m_Current < 0 || m_Current == m_Held) {
		return;
	}

	int dx = 0;
	int dz = 0;
	int rot = 0;
	unsigned int dpad = p_input.EdgeAxesBits;
	if (dpad != 0) {
		if (dpad & 1) {
			dz = -1;
		}
		else if (dpad & 2) {
			dz = 1;
		}

		if (dpad & 4) {
			dx = -1;
		}
		else if (dpad & 8) {
			dx = 1;
		}
	}
	else if (p_input.EdgeButtons & 0x120) {
		rot = 1;
	}
	else if (p_input.EdgeButtons & 0x90) {
		rot = 3;
	}

	if ((rot | dz | dx) == 0) {
		return;
	}

	sBCDGridVector cur = m_Cells[m_Current];
	sBCDGridVector cand = cur;
	if ((dz | dx) != 0) {
		int x = cand.m_X + dx;
		int z = cand.m_Z + dz;
		if (x >= 0 && z >= 0 && x < m_Dims.m_X && z < m_Dims.m_Z) {
			cand.m_X = (unsigned char) x;
			cand.m_Z = (unsigned char) z;
		}
	}

	int turned = m_pCurrentBrick->m_Rotation + rot;
	if (turned >= 4) {
		turned -= 4;
	}

	int result = 2;
	int kind = m_pCurrentBrick->m_BrickId;
	if (FindBestGridPos(kind, turned, cand, 0) >= eBrickFit_AboveGrid) {
		// the requested step becomes the step actually taken (one variable per meaning, A3)
		int dy;
		CellDelta(cand, cur, dx, dy, dz);
		MoveSelectedBrick(dx, dy, dz);
		if (rot != 0) {
			result = 1;
			RotateSelectedBrick(rot);
		}

		if ((dz | dx) != 0) {
			result = 3;
		}

		if ((rot | dz | dx) != 0) {
			sBCDGridVector placed = cand;
			Vector pos;
			int placedFit = FindFitAndPos(this, m_pCurrentBrick->m_BrickId, m_pCurrentBrick->m_Rotation, &placed, 1, &pos);
			m_pCurrentBrick->SetNewWireframeEffectPos(*(m_pCurrentBrick->GetPosition()), pos, placedFit == eBrickFit_Supported);
		}

		if (result == -1) {
			return;
		}
	}

	cSoundVoice* sound = FUN_inline_SecondaryManager()->pSounds[result];
	if (sound) {
		sound->StartSound();
	}
}

// FUNCTION: LEGORACERS2 0x4016c0
int cBrickManager::ChangeBrickToNewUniqueBlock(int p_brick, int p_rot)
{
	if (p_brick >= m_pUniqueBricks->m_numModels) {
		return 0;
	}

	if (m_pUniqueBricks->IsBlockActive(p_brick) == 0) {
		return 0;
	}

	cLegoBrickObject* brick = m_pCurrentBrick;
	cModel* model = m_pUniqueBricks->GetUniqueModel(p_brick, p_rot);
	if (brick == m_pHeldBrick) {
		if (m_pUniqueBricks->m_Bricks[p_brick].m_Category != 0) {
			return 0;
		}
	} else if (m_pUniqueBricks->m_Bricks[p_brick].m_Category == 0) {
		return 0;
	}

	brick->ChangeBrickModel(p_brick, p_rot, model);
	Vector* offset = &brick->m_Offset;
	Vector undo = *offset;
	undo *= -1.0f;
	brick->MoveThisBrick(undo);
	undo = m_pUniqueBricks->m_Bricks[p_brick].m_Variants[p_rot].m_Offset;
	brick->MoveThisBrick(undo);
	*offset = undo;
	return 1;
}

// Takes the next free brick object and shows brick p_brick on it (rotation p_rot). When the brick
// is a chassis (category 0) the pegs under it are moved into place. Then looks for the next brick
// that can be placed (at most 0x65 tries).
// FUNCTION: LEGORACERS2 0x401830
int cBrickManager::ActivateANewBrick(int p_brick, int p_rot)
{
	int i = 0;
	cLegoBrickObject** bricks = m_ppBricks;
	for (; i < m_numBricks; i++, bricks++) {
		if (!((*bricks)->m_State & 0x10)) {
			goto found;
		}
	}
	return 0;

found:
	if (m_Current > -1) {
		m_pCurrentBrick->DeselectBrick();
	}
	m_Current = i;
	m_pCurrentBrick = m_ppBricks[i];
	m_pCurrentBrick->Activate();

	if (m_pUniqueBricks->m_Bricks[p_brick].m_Category == 0) {
		m_Held = m_Current;
		m_pHeldBrick = m_pCurrentBrick;
		tBrickType category;
		sFileName name = *m_pUniqueBricks->GetName(p_brick, category);
		int chassis = gTheGameManager.pSecondaryManager->pCarBuilder->GetChassisIndexFromChassisName(name);
		sCarBuilderEntry* info = WheelData + chassis;
		Vector base = m_pUniqueBricks->m_Bricks[p_brick].m_Variants[p_rot].m_Offset;

		for (int row = 0; row < 9; row++) {
			for (int corner = 0; corner < 4; corner++) {
				m_Pegs[row][corner]->GetControl().SetRenderSleep(1);
			}
		}

		if (info->m_Type <= 8) {
			Quaternion flipped(Vector(0.0f, 1.0f, 0.0f), 0.0f);
			Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
			for (int j = 0; j < 4; j++) {
				Vector pos;
				if (info->m_Type >= 2 && info->m_Type <= 8) {
					switch (j) {
					case 0:
						pos.x = info->m_B.x + info->m_A.x;
						pos.z = info->m_B.z + info->m_A.z;
						break;
					case 2:
						pos.x = info->m_B.x + info->m_A.x;
						pos.z = info->m_A.z - info->m_B.z;
						break;
					case 3:
						pos.x = info->m_A.x - info->m_B.x;
						pos.z = info->m_A.z - info->m_B.z;
						break;
					default:
						pos.x = info->m_A.x - info->m_B.x;
						pos.z = info->m_B.z + info->m_A.z;
						break;
					}
				}
				else {
					switch (j) {
					case 1:
						pos.x = info->m_B.x + info->m_A.x;
						pos.z = info->m_B.z + info->m_A.z;
						break;
					case 2:
						pos.x = info->m_A.x - info->m_B.x;
						pos.z = info->m_A.z - info->m_B.z;
						break;
					case 3:
						pos.x = info->m_B.x + info->m_A.x;
						pos.z = info->m_A.z - info->m_B.z;
						break;
					default:
						pos.x = info->m_A.x - info->m_B.x;
						pos.z = info->m_B.z + info->m_A.z;
						break;
					}
				}

				pos.y = info->m_A.y;
				pos += m_Origin;
				pos.x = base.x + pos.x;
				pos.y = base.y + pos.y;
				pos.z = base.z + pos.z;
				cGeneralStatic* peg = m_Pegs[info->m_Type][j];
				peg->SetPosition(pos);
				if (j & 1) {
					peg->SetOrientation(identity);
				}
				else {
					peg->SetOrientation(flipped);
				}
				peg->GetControl().SetRenderSleep(0);
			}
		}
	}

	int tries = 0;
	while (1) {
		if (ChangeBrickToNewUniqueBlock(p_brick, p_rot) != 0) {
			break;
		}
		p_brick++;
		tries++;
		if (p_brick >= m_pUniqueBricks->m_numModels) {
			p_brick = 0;
		}
		if (tries > 0x64) {
			break;
		}
	}

	m_numActive++;
	return 1;
}

// FUNCTION: LEGORACERS2 0x401b80
void cBrickManager::DeselectCurrentBrick()
{
	if (m_Current >= 0) {
		if (m_Current != m_Held) {
			m_pCurrentBrick->EndFadingWireframeEffect();
		}

		m_pCurrentBrick->DeselectBrick();
		m_Current = -1;
		m_pCurrentBrick = 0;
	}
}

// FUNCTION: LEGORACERS2 0x401bd0
int cBrickManager::DeactivateCurrentBrick()
{
	int cur = m_Current;
	if (cur < 0) {
		return 0;
	}

	if (cur == m_Held || (m_pCurrentBrick->EndFadingWireframeEffect(), cur == m_Held)) {
		if (m_numActive != 1) {
			return 0;
		}

		m_Held = -1;
		m_pHeldBrick = 0;
		for (int i = 0; i < 9; i++) {
			for (int j = 0; j < 4; j++) {
				m_Pegs[i][j]->GetControl().SetRenderSleep(1);
			}
		}
	}

	m_ppBricks[cur]->Deactivate();
	m_numActive--;
	if (m_numActive == 0) {
		m_Current = -1;
		m_pCurrentBrick = 0;
		return 1;
	}

	CycleThruActiveBricks(-1);
	return 1;
}

// FUNCTION: LEGORACERS2 0x401cb0
void cBrickManager::CycleThruActiveBricks(int p_step)
{
	if (m_numActive == 0) {
		return;
	}

	int cur = m_Current;
	if (cur > -1) {
		m_pCurrentBrick->DeselectBrick();
		if (cur != m_Held) {
			m_pCurrentBrick->EndFadingWireframeEffect();
		}
	}

	int count = m_numBricks;
	cLegoBrickObject** bricks = m_ppBricks;
	do {
		cur += p_step;
		if (cur >= count) {
			cur = 0;
		} else if (cur < 0) {
			cur = count - 1;
		}

		m_pCurrentBrick = bricks[cur];
	} while (!(m_pCurrentBrick->m_State & 0x10) || m_pCurrentBrick->m_CoverCount > 0);

	m_Current = cur;
	if (m_pUniqueBricks->m_Bricks[m_pCurrentBrick->m_BrickId].m_Category == 0) {
		m_Held = cur;
		m_pHeldBrick = m_pCurrentBrick;
	}
	else {
		Vector pos = *m_pCurrentBrick->GetPosition();
		m_pCurrentBrick->StartFadingWireframeEffect(pos, pos, 1);
	}

	m_pCurrentBrick->SelectBrick();
}

// FUNCTION: LEGORACERS2 0x401db0
void cBrickManager::PositionSelectedBrick(const Vector* p_pos, int p_offset)
{
	if (m_Current >= 0) {
		m_pCurrentBrick->PositionThisBrick(p_pos);
		if (p_offset) {
			m_pCurrentBrick->MoveThisBrick(m_pCurrentBrick->m_Offset);
		}

		GetGridPosFromWorldPos(*p_pos, m_Cells[m_Current]);
	}
}

// FUNCTION: LEGORACERS2 0x401e00
void cBrickManager::MoveSelectedBrick(int p_dx, int p_dy, int p_dz)
{
	if (m_Current >= 0 && m_Current != m_Held) {
		Vector delta;
		delta.x = p_dx * m_CellSize;
		delta.y = p_dy * m_CellHeight;
		delta.z = p_dz * m_CellSize;
		m_pCurrentBrick->MoveThisBrick(delta);
		int y = m_Cells[m_Current].m_Y + p_dy;
		int z = m_Cells[m_Current].m_Z + p_dz;
		m_Cells[m_Current].m_X += p_dx;
		m_Cells[m_Current].m_Y = y;
		m_Cells[m_Current].m_Z = z;
	}
}

// FUNCTION: LEGORACERS2 0x401e90
void cBrickManager::RotateSelectedBrick(int p_step)
{
	if (m_Current >= 0 && m_Current != m_Held) {
		cLegoBrickObject* brick = m_pCurrentBrick;
		int id = brick->m_BrickId;
		int rot = brick->m_Rotation + p_step;
		if (rot < 0) {
			rot += 4;
		}

		if (rot > 3) {
			rot -= 4;
		}

		ChangeBrickToNewUniqueBlock(id, rot);
	}
}

// FUNCTION: LEGORACERS2 0x401ee0
void cBrickManager::ClearBrickManager()
{
	int i;
	int j;
	for (i = 0; i < 0x24; i++) {
		if (m_ppBricks[i]->m_State & 0x10) {
			m_ppBricks[i]->Deactivate();
			m_numActive--;
		}
	}

	for (i = 0; i < 9; i++) {
		for (j = 0; j < 4; j++) {
			m_Pegs[i][j]->GetControl().SetRenderSleep(1);
		}
	}

	ClearGrid();
	m_Current = -1;
	m_pCurrentBrick = 0;
	m_Held = -1;
	m_pHeldBrick = 0;
	m_HasCar = 0;
}

// STAND-IN, size fitted: PS2 cBrickManager::GetCurrentChassisUniqueID is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
int cBrickManager::GetCurrentChassisUniqueID()
{
	return m_Car[0]->m_BrickId;
}

// FUNCTION: LEGORACERS2 0x401f80
int cBrickManager::GetCurrentChassisSeatPos(Vector& p_out, int p_absolute)
{
	int id;
	int rot;
	if (m_HasCar != 0) {
		id = m_Car[m_CarCount - 1]->m_BrickId;
		rot = m_Car[m_CarCount - 1]->m_Rotation;
	} else {
		if (m_Held < 0) {
			return 0;
		}

		id = m_pHeldBrick->m_BrickId;
		rot = m_pHeldBrick->m_Rotation;
	}

	int result = m_pUniqueBricks->FindSeatPosition(id, rot, p_out, 0);
	if (p_absolute != 0 && result != 0) {
		Vector* offset = &m_pUniqueBricks->m_Bricks[id].m_Variants[rot].m_Offset;
		Vector seatOffset = *offset;
		p_out += seatOffset;
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x402050
int cBrickManager::GetCurrentBrickUniqueID()
{
	if (m_Current < 0) {
		return -1;
	}

	return m_pCurrentBrick->m_BrickId;
}

// FUNCTION: LEGORACERS2 0x402070
void cBrickManager::InitialiseGrid()
{
	m_VoxelCount = m_Dims.m_Z * m_Dims.m_Y * m_Dims.m_X;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pVoxels = (unsigned char*) mm->GetMemory(m_VoxelCount, "Voxel array for brick builder collision");
	ClearGrid();
}

// FUNCTION: LEGORACERS2 0x4020c0
void cBrickManager::ClearGrid()
{
	unsigned char* voxel = m_pVoxels;
	for (int i = 0; i < m_VoxelCount; i++, voxel++) {
		*voxel = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4020f0
void cBrickManager::ShutDownGrid()
{
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pVoxels);
}

// FUNCTION: LEGORACERS2 0x402110
int cBrickManager::PlaceCurrentBrick()
{
	if (m_Current < 0) {
		return 0;
	}

	int brick = m_pCurrentBrick->m_BrickId;
	int rot = m_pCurrentBrick->m_Rotation;
	sBCDGridVector cell = m_Cells[m_Current];
	if (m_Current != m_Held) {
		if (FindBestGridPos(brick, rot, cell, 1) != eBrickFit_Supported) {
			return 0;
		}

		m_Cells[m_Current] = cell;
		Vector pos;
		GetWorldPosFromGridPos(pos, cell);
		PositionCurrentBrickInBestPos(pos, 1);
		m_pCurrentBrick->EndFadingWireframeEffect();
	}

	AddBrickToGrid(brick, rot, cell);
	FlagCoveredBricks(brick, rot, cell, 1);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4021d0
void cBrickManager::RemoveCurrentBrick()
{
	if (m_Current >= 0) {
		int brick = m_pCurrentBrick->m_BrickId;
		int rot = m_pCurrentBrick->m_Rotation;
		sBCDGridVector cell = m_Cells[m_Current];
		RemoveBrickFromGrid(brick, rot, cell);
		FlagCoveredBricks(brick, rot, cell, 0);
	}
}

// FUNCTION: LEGORACERS2 0x402220
void cBrickManager::PositionCurrentBrickInBestPos(const Vector& p_pos, int p_flag)
{
	if (m_Current >= 0) {
		Vector pos;
		if (m_Current == m_Held) {
			pos = p_pos;
		} else {
			sBCDGridVector cell;
			GetGridPosFromWorldPos(p_pos, cell);
			FindBestGridPos(m_pCurrentBrick->m_BrickId, m_pCurrentBrick->m_Rotation, cell, p_flag);
			GetWorldPosFromGridPos(pos, cell);
		}

		PositionSelectedBrick(&pos, 1);
		if (m_pCurrentBrick != m_pHeldBrick) {
			sBCDGridVector cell;
			GetGridPosFromWorldPos(p_pos, cell);
			int rot = m_pCurrentBrick->m_Rotation;
			int brick = m_pCurrentBrick->m_BrickId;
			int result = FindBestGridPos(brick, rot, cell, 1);
			Vector target;
			GetWorldPosFromGridPos(target, cell);
			m_pCurrentBrick->StartFadingWireframeEffect(*(m_pCurrentBrick->GetPosition()), target, result == eBrickFit_Supported);
		}
	}
}

// FUNCTION: LEGORACERS2 0x402350
void cBrickManager::FlagCoveredBricks(int p_brick, int p_rot, const sBCDGridVector& p_cell, int p_add)
{
	int step = (p_add != 0) ? 1 : -1;
	sBrickBounds box;
	GetBrickBounds(p_brick, p_rot, p_cell, box);
	cLegoBrickObject** bricks = m_ppBricks;
	int i = 0;
	if (i < m_numBricks) {
		sBCDGridVector* cell = m_Cells;
		do {
			if (i != m_Current) {
				cLegoBrickObject* other = *bricks;
				if (other->m_State & 0x10) {
					int id;
					id = other->m_BrickId;
					int rot = other->m_Rotation;
					sBrickBounds box2;
					GetBrickBounds(id, rot, *cell, box2);
					if (box2.m_minX <= box.m_maxX && box2.m_maxX >= box.m_minX && box2.m_minZ <= box.m_maxZ && box2.m_maxZ >= box.m_minZ) {
						if (BricksCoincideInXZ(p_brick, p_rot, p_cell, id, rot, *cell) != 0) {
							other->m_CoverCount += step;
						}
					}
				}
			}

			i++;
			cell++;
			bricks++;
		} while (i < m_numBricks);
	}
}

// FUNCTION: LEGORACERS2 0x402470
int cBrickManager::BricksCoincideInXZ(int p_brickA, int p_rotA, const sBCDGridVector& p_cellA, int p_brickB, int p_rotB, const sBCDGridVector& p_cellB)
{
	// The footprint scratch map of the collision test (14 x 30 bytes).
	static unsigned char XZGridFlags[0x1a4];

	cBrickCollisionData* collision = m_pUniqueBricks->m_pCollision;
	memset(XZGridFlags, 0, sizeof(XZGridFlags));

	sBrickBounds box;
	GetBrickBounds(p_brickA, p_rotA, p_cellA, box);
	sBCDGridVector size((char) box.m_maxX - (char) box.m_minX + 1, (char) box.m_maxY - (char) box.m_minY + 1, (char) box.m_maxZ - (char) box.m_minZ + 1);
	sBCDGridVector cell;
	for (cell.m_Y = 0; cell.m_Y < size.m_Y; cell.m_Y++) {
		for (cell.m_Z = 0; cell.m_Z < size.m_Z; cell.m_Z++) {
			for (cell.m_X = 0; cell.m_X < size.m_X; cell.m_X++) {
				if (collision->GetVoxelFlags(p_brickA, p_rotA, cell) != 0) {
					XZGridFlags[(cell.m_Z + box.m_minZ) * 14 + box.m_minX + cell.m_X] = 1;
				}
			}
		}
	}

	GetBrickBounds(p_brickB, p_rotB, p_cellB, box);
	size = sBCDGridVector((char) box.m_maxX - (char) box.m_minX + 1, (char) box.m_maxY - (char) box.m_minY + 1, (char) box.m_maxZ - (char) box.m_minZ + 1);
	for (cell.m_Y = 0; cell.m_Y < size.m_Y; cell.m_Y++) {
		for (cell.m_Z = 0; cell.m_Z < size.m_Z; cell.m_Z++) {
			for (cell.m_X = 0; cell.m_X < size.m_X; cell.m_X++) {
				if (collision->GetVoxelFlags(p_brickB, p_rotB, cell) != 0 && XZGridFlags[(cell.m_Z + box.m_minZ) * 14 + box.m_minX + cell.m_X] != 0) {
					return 1;
				}
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x402680
void cBrickManager::GetBrickBounds(int p_brick, int p_rot, const sBCDGridVector& p_cell, sBrickBounds& p_out)
{
	sBrickCollisionHeader* header = m_pUniqueBricks->m_pCollision->m_Headers[p_brick];
	sBCDGridVector origin;
	RotateCell(&origin, &header->m_Origin, p_rot);
	sBCDGridVector size;
	RotateCell(&size, &header->m_Size, p_rot);
	p_out.m_minX = p_cell.m_X - origin.m_X;
	p_out.m_minY = p_cell.m_Y - origin.m_Y;
	p_out.m_minZ = p_cell.m_Z - origin.m_Z;
	p_out.m_maxX = (size.m_X - 1) + p_out.m_minX;
	p_out.m_maxY = (size.m_Y - 1) + p_out.m_minY;
	p_out.m_maxZ = (size.m_Z - 1) + p_out.m_minZ;
}

// FUNCTION: LEGORACERS2 0x402770
void cBrickManager::GetGridPosFromWorldPos(const Vector& p_pos, sBCDGridVector& p_cell)
{
	Vector rel = p_pos;
	rel -= m_Origin;
	float invx = 1.0f / m_CellSize;
	float invy = 1.0f / m_CellHeight;
	char x = ToCellCoord(rel.x, invx);
	char y = ToCellCoord(rel.y, invy);
	char z = ToCellCoord(rel.z, invx);
	p_cell.m_X = m_OriginCell.m_X + x;
	p_cell.m_Y = m_OriginCell.m_Y + y;
	p_cell.m_Z = m_OriginCell.m_Z + z;
}

// FUNCTION: LEGORACERS2 0x402820
void cBrickManager::GetWorldPosFromGridPos(Vector& p_pos, const sBCDGridVector& p_cell)
{
	int dx = p_cell.m_X - m_OriginCell.m_X;
	int dy = p_cell.m_Y - m_OriginCell.m_Y;
	int dz = p_cell.m_Z - m_OriginCell.m_Z;
	p_pos = m_Origin;
	p_pos.x = (float) dx * m_CellSize + p_pos.x;
	p_pos.y = (float) dy * m_CellHeight + p_pos.y;
	p_pos.z = (float) dz * m_CellSize + p_pos.z;
}

// FUNCTION: LEGORACERS2 0x4028b0
void cBrickManager::AddBrickToGrid(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
	sBrickBounds box;
	GetBrickBounds(p_brick, p_rot, p_cell, box);
	sBCDGridVector size((char) box.m_maxX - (char) box.m_minX + 1, (char) box.m_maxY - (char) box.m_minY + 1, (char) box.m_maxZ - (char) box.m_minZ + 1);
	cBrickCollisionData* collision = m_pUniqueBricks->m_pCollision;
	unsigned char* voxel = m_pVoxels + ((m_Dims.m_Z * box.m_minY + box.m_minZ) * m_Dims.m_X) + box.m_minX;
	sBCDGridVector cell;
	cell.m_X = 0;
	cell.m_Z = 0;
	cell.m_Y = 0;
	if (size.m_Y > 0) {
		do {
			cell.m_Z = 0;
			if (size.m_Z > 0) {
				do {
					cell.m_X = 0;
					if (size.m_X > 0) {
						do {
							*voxel |= collision->GetVoxelFlags(p_brick, p_rot, cell);
							voxel++;
							cell.m_X++;
						} while (cell.m_X < size.m_X);
					}

					voxel += m_Dims.m_X - size.m_X;
					cell.m_Z++;
				} while (cell.m_Z < size.m_Z);
			}

			voxel += (m_Dims.m_Z - size.m_Z) * m_Dims.m_X;
			cell.m_Y++;
		} while (cell.m_Y < size.m_Y);
	}
}

// FUNCTION: LEGORACERS2 0x402a10
void cBrickManager::RemoveBrickFromGrid(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
	sBrickBounds box;
	GetBrickBounds(p_brick, p_rot, p_cell, box);
	sBCDGridVector size((char) box.m_maxX - (char) box.m_minX + 1, (char) box.m_maxY - (char) box.m_minY + 1, (char) box.m_maxZ - (char) box.m_minZ + 1);
	cBrickCollisionData* collision = m_pUniqueBricks->m_pCollision;
	unsigned char* voxel = m_pVoxels + ((m_Dims.m_Z * box.m_minY + box.m_minZ) * m_Dims.m_X) + box.m_minX;
	sBCDGridVector cell;
	cell.m_X = 0;
	cell.m_Z = 0;
	cell.m_Y = 0;
	if (size.m_Y > 0) {
		do {
			cell.m_Z = 0;
			if (size.m_Z > 0) {
				do {
					cell.m_X = 0;
					if (size.m_X > 0) {
						do {
							if (collision->GetVoxelFlags(p_brick, p_rot, cell) != 0) {
								*voxel = 0;
							}

							voxel++;
							cell.m_X++;
						} while (cell.m_X < size.m_X);
					}

					voxel += m_Dims.m_X - size.m_X;
					cell.m_Z++;
				} while (cell.m_Z < size.m_Z);
			}

			voxel += (m_Dims.m_Z - size.m_Z) * m_Dims.m_X;
			cell.m_Y++;
		} while (cell.m_Y < size.m_Y);
	}
}

// FUNCTION: LEGORACERS2 0x402b70
int cBrickManager::CheckBrickCollision(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
	int result = eBrickFit_Supported;
	sBrickBounds box;
	GetBrickBounds(p_brick, p_rot, p_cell, box);
	if (box.m_minX < 0 || box.m_minY < 0 || box.m_minZ < 0 || box.m_maxX >= m_Dims.m_X || box.m_maxZ >= m_Dims.m_Z) {
		return eBrickFit_OutOfBounds;
	}

	if (box.m_maxY >= m_Dims.m_Y) {
		result = eBrickFit_AboveGrid;
		box.m_maxY = m_Dims.m_Y - 1;
	}

	sBCDGridVector size((char) box.m_maxX - (char) box.m_minX + 1, (char) box.m_maxY - (char) box.m_minY + 1, (char) box.m_maxZ - (char) box.m_minZ + 1);
	cBrickCollisionData* collision = m_pUniqueBricks->m_pCollision;
	unsigned char* voxel = m_pVoxels + ((m_Dims.m_Z * box.m_minY + box.m_minZ) * m_Dims.m_X) + box.m_minX;
	sBCDGridVector cell;
	cell.m_X = 0;
	cell.m_Z = 0;
	for (cell.m_Y = 0; cell.m_Y < size.m_Y; cell.m_Y++) {
		for (cell.m_Z = 0; cell.m_Z < size.m_Z; cell.m_Z++) {
			for (cell.m_X = 0; cell.m_X < size.m_X; cell.m_X++) {
				if (*voxel != 0) {
					if (collision->GetVoxelFlags(p_brick, p_rot, cell) != 0) {
						return eBrickFit_Blocked;
					}
				}

				voxel++;
			}

			voxel += m_Dims.m_X - size.m_X;
		}

		voxel += (m_Dims.m_Z - size.m_Z) * m_Dims.m_X;
	}

	if (result == eBrickFit_Supported) {
		if (CheckBrickPins(p_brick, p_rot, p_cell) == 0) {
			result = eBrickFit_Unsupported;
		}
	}

	return result;
}

// Lowers the brick from the top of the voxel grid until it hits something; returns 0 (nothing
// fits), 2 (fits, but only at the top), 3, or 4 (fits and is supported). The cell is written back
// when p_anyHeight is set, or when it reached the grid height.
// FUNCTION: LEGORACERS2 0x402d70
int cBrickManager::FindBestGridPos(int p_brick, int p_rot, sBCDGridVector& p_cell, int p_anyHeight)
{
	int result = eBrickFit_OutOfBounds;
	sBrickCollisionHeader* header = m_pUniqueBricks->m_pCollision->m_Headers[p_brick];
	sBCDGridVector origin;
	if (p_rot & 1) {
		origin.m_Y = header->m_Origin.m_Y;
	}
	else {
		origin = header->m_Origin;
	}

	p_cell.m_Y = m_Dims.m_Y + origin.m_Y;
	unsigned char top = m_Dims.m_Y;
	sBCDGridVector cur = p_cell;
	cur.m_Y--;
	int done = 0;
	while (1) {
		switch (CheckBrickCollision(p_brick, p_rot, cur)) {
		case eBrickFit_OutOfBounds:
			if (cur.m_Y <= origin.m_Y) {
				done = 1;
			}
			break;
		case eBrickFit_Blocked:
			if (result == eBrickFit_OutOfBounds) {
				result = eBrickFit_AboveGrid;
			}
			done = 1;
			break;
		case eBrickFit_AboveGrid:
			if (result <= eBrickFit_AboveGrid) {
				result = eBrickFit_AboveGrid;
				if (cur.m_Y >= top || p_anyHeight) {
					p_cell = cur;
				}
			}
			break;
		case eBrickFit_Unsupported:
			if (result <= eBrickFit_Unsupported) {
				result = eBrickFit_Unsupported;
				if (cur.m_Y >= top || p_anyHeight) {
					p_cell = cur;
				}
			}
			break;
		case eBrickFit_Supported:
			result = eBrickFit_Supported;
			if (cur.m_Y >= top || p_anyHeight) {
				p_cell = cur;
			}
			break;
		default:
			done = 1;
			break;
		}

		if (cur.m_Y <= 0) {
			return result;
		}
		cur.m_Y--;
		if (done) {
			return result;
		}
	}
}

// Counts the supported cells under the brick; returns 1 when there is at least one.
// FUNCTION: LEGORACERS2 0x402eb0
int cBrickManager::CheckBrickPins(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
	sBrickCollisionHeader* header = m_pUniqueBricks->m_pCollision->m_Headers[p_brick];
	sBrickBounds box;
	GetBrickBounds(p_brick, p_rot, p_cell, box);
	if (box.m_minY >= 0) {
		unsigned char first = 0;
		if (box.m_minY == 0) {
			first = 1;
		}
		unsigned char* voxels = m_pVoxels;
		cBrickCollisionData* collision = m_pUniqueBricks->m_pCollision;
		sBCDGridVector size;
		unsigned char limit;
		if (p_rot & 1) {
			size.m_X = header->m_Size.m_Z;
			size.m_Y = header->m_Size.m_Y;
			size.m_Z = header->m_Size.m_X;
			limit = size.m_Y;
		}
		else {
			size = header->m_Size;
			limit = size.m_Y;
		}

		int count = 0;
		int layer = m_Dims.m_Z * m_Dims.m_X;
		sBCDGridVector cell;
		unsigned char* column = voxels + box.m_minX + (first + box.m_minY - 1) * layer + m_Dims.m_X * box.m_minZ;
		for (; cell.m_Z < size.m_Z; cell.m_Z++) {
			for (cell.m_X = 0; cell.m_X < size.m_X; cell.m_X++) {
				unsigned char* voxel = column;
				for (cell.m_Y = first; cell.m_Y < limit; cell.m_Y++) {
					unsigned char hit = collision->GetVoxelFlags(p_brick, p_rot, cell);
					if (hit & 1) {
						if ((hit & 4) && (*voxel & 2)) {
							count++;
						}
						break;
					}
					voxel += layer;
				}
				column++;
			}
			column += m_Dims.m_X - size.m_X;
		}
		if (count > 0) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x403060
void cBrickManager::StoreOutCarCreationData(int p_save)
{
	cLegoBrickObject* last = m_Car[m_CarCount - 1];
	Vector first = *last->GetPosition();
	m_Saved.VersionNumber = 0x13;
	m_Saved.ActiveBricks = m_CarCount;
	sBrickCreationInfo* saved = m_Saved.BrickData;
	for (int i = 0; i < m_CarCount; i++, saved++) {
		cLegoBrickObject* brick = m_Car[i];
		saved->Position = *brick->GetPosition();
		saved->Position -= first;
		saved->UniqueID = brick->m_BrickId;
		saved->UniqueRotation = brick->m_Rotation;
	}

	tBrickType category;
	sBrickCreationInfo* lastBrick = m_Saved.GetLastBrick();
	sFileName name = *m_pUniqueBricks->GetName(lastBrick->UniqueID, category);
	m_Saved.ChassisIndex = gTheGameManager.pSecondaryManager->pCarBuilder->GetChassisIndexFromChassisName(name);
	CalcCarBounds(&m_Saved);
	if (p_save != 0) {
		cFile file("Game Data\\Car Builder\\saved.ccd", tFileWrite, 0);
		file.Write(&m_Saved, 0x2f4);
		file.CloseFile();
	}
}

// FUNCTION: LEGORACERS2 0x4031e0
void cBrickManager::CalcCarBounds(sBrickCreationWrapper* p_car)
{
	Vector lo;
	Vector hi;
	lo.x = 3.4028235e+38f;
	lo.y = 3.4028235e+38f;
	int n = p_car->ActiveBricks;
	lo.z = 3.4028235e+38f;
	hi.x = -3.4028235e+38f;
	hi.y = -3.4028235e+38f;
	hi.z = -3.4028235e+38f;
	for (int i = 0; i < n; i++) {
		sBrickCreationInfo& info = p_car->BrickData[i]; // UNSURE-REF: reference local reproduces original order; author intent unverified
		Vector mn = m_pUniqueBricks->m_Bricks[info.UniqueID].m_Variants[info.UniqueRotation].m_Min;
		mn += info.Position;
		Vector mx = m_pUniqueBricks->m_Bricks[info.UniqueID].m_Variants[info.UniqueRotation].m_Max;
		mx += info.Position;
		if (mn.x < lo.x) {
			lo.x = mn.x;
		}

		if (mn.y < lo.y) {
			lo.y = mn.y;
		}

		if (mn.z < lo.z) {
			lo.z = mn.z;
		}

		if (mx.x > hi.x) {
			hi.x = mx.x;
		}

		if (mx.y > hi.y) {
			hi.y = mx.y;
		}

		if (mx.z > hi.z) {
			hi.z = mx.z;
		}
	}

	p_car->CarMinBound = lo;
	p_car->CarMaxBound = hi;
}

// FUNCTION: LEGORACERS2 0x403380
void cBrickManager::LoadInCarCreationData(const sFileName& p_file, sBrickCreationWrapper* p_data)
{
	cFile file(p_file.Name, tFileRead, 0);
	file.Read(p_data, 0x2f4, 1);
	file.CloseFile();
}

// FUNCTION: LEGORACERS2 0x4033c0
void cBrickManager::CreateEscapeList()
{
	m_CarCount = m_numActive;
	for (int i = 0; i < m_CarCount; i++) {
		CycleThruActiveBricks(-1);
		m_Car[i] = m_pCurrentBrick;
		RemoveCurrentBrick();
		DeactivateCurrentBrick();
	}

	m_HasCar = 1;
}
