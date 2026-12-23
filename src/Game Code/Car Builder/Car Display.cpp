#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Core/maths.h"
#include "Game Code/Car Builder/Car Builder Entry.h"
#include "Engine/Objects/GenStatic.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Engine/Core/File Support.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Render Object.h" // PLUS
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS

// Static initialisers (not reproduced): 0x46a240/0x46a250 (2 pi, from maths.h), 0x46a260/0x46a270
// (a "noname" String24 global at 0x571628), 0x46a280 - 0x46a2c0 (float globals computed at start-up,
// e.g. 0x571618 = 1.0 / the constant at 0x546f84).


// The description of a wheel peg, built in one expression (the same shape as cBrickManager's, Brick Builder.cpp).

// PLUS: was 36; a walker has more. The original's mode has no walkers and keeps the original's count.
static int DisplayBricks()
{
	return PlusSpecial::Kinds() ? 60 : 36;
}

// FUNCTION: LEGORACERS2 0x46a2e0
void cCarDisplay::Initialise()
{
	m_ppBricks = (cObject**) cMemorySystem::GetMemorySys()->GetMemory(DisplayBricks() * sizeof(cObject*), /* PORT: was 0x90 */ "lego brick array in Car Display in car builder");
	for (int i = 0; i < DisplayBricks(); i++) {
		m_ppBricks[i] = (cObject*) cLegoBrickUtils::CreateALegoBrick();
	}

	sInitGeneralStatic desc(sInitCObject(cObjectControl(1, 1, 1, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.0f, 0));
	for (int wheel = 0; wheel < 9; wheel++) {
		AsFileName(desc.m_Model) = gLegoWheelModelFileNames[wheel];
		for (int corner = 0; corner < 4; corner++) {
			cGeneralStatic* object = new cGeneralStatic(9, &desc);
			m_Objs[wheel][corner] = object;
			object->InitialiseObject();
			m_Objs[wheel][corner]->GetControl().SetNoAutoDelete(1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x46a4a0
void cCarDisplay::ShutDown()
{
	int i;
	int j;
	cObject** wheel = &m_Objs[8][3];
	for (i = 9; i != 0; i--) {
		for (j = 4; j != 0; j--, wheel--) {
			(*wheel)->ShutDownObject();
			if (*wheel) {
				delete *wheel;
			}
		}
	}

	for (i = DisplayBricks() - 1; i >= 0; i--) {
		cLegoBrickUtils::DestroyALegoBrick(((cLegoBrickObject**) m_ppBricks)[i]);
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppBricks);
}

// Places the bricks of a car (p_data) in the display: each brick object is given its model and
// moved to the entry's position (rotated by p_rot, offset so that the car's bounding box is
// centred on p_pos), then the four pegs under the chassis are shown at the chassis' wheel places.
// FUNCTION: LEGORACERS2 0x46a500
void cCarDisplay::BuildCar(sBrickCreationWrapper* p_data, const Vector& p_pos, const Quaternion& p_rot, int p_d)
{
	Vector off = p_pos;
	if (p_d != 0) {
		Vector centre = p_data->CarMinBound;
		centre.x += p_data->CarMaxBound.x;
		centre.z += p_data->CarMaxBound.z;
		centre.x *= 0.5f;
		centre.z *= 0.5f;
		off.x -= centre.x;
		off.y -= p_data->CarMinBound.y;
		off.z -= centre.z;
	}
	else {
		sBrickCreationInfo* last = &p_data->BrickData[p_data->ActiveBricks - 1];
		Vector centre = ((cLegoUniqueBlocks*) m_pUniqueBricks)->m_Bricks[last->UniqueID].m_Variants[last->UniqueRotation].m_Offset;
		off.x = centre.x + off.x;
		off.y = centre.y + off.y;
		off.z = centre.z + off.z;
	}

	int i;
	int walker = PlusSpecial::KindOf(*p_data); // PLUS: standing on p_pos
	if (walker >= 0) {
		cLegoUniqueBlocks* bricks = (cLegoUniqueBlocks*) m_pUniqueBricks;
		int id;
		cModel* model;
		Vector place;
		Quaternion turn;
		Matrix matrix;
		matrix = p_rot;
		for (i = 0; i < DisplayBricks() && PlusSpecial::Standing(walker, i, bricks, id, model, place, turn); i++) {
			cCarBrick* brick = (cCarBrick*) m_ppBricks[i];
			brick->ChangeBrickModel(id, 0, model);
			place *= matrix;
			place += p_pos;
			place.y -= 0.4f; // the middle of the view
			Quaternion rot = p_rot;
			rot *= turn;
			brick->SetPosition(place);
			brick->SetOrientation(rot);
			brick->Activate();
		}
		m_Count = i;
		for (int wheel = 0; wheel < 9; wheel++) {
			for (int corner = 0; corner < 4; corner++) {
				m_Objs[wheel][corner]->GetControl().SetRenderSleep(1);
			}
		}
		return;
	}
	m_Count = p_data->ActiveBricks;
	sBrickCreationInfo* entry = p_data->BrickData;
	for (i = 0; i < m_Count; i++, entry++) {
		cCarBrick* brick = (cCarBrick*) m_ppBricks[i];
		brick->ChangeBrickModel(entry->UniqueID, entry->UniqueRotation, ((cLegoUniqueBlocks*) m_pUniqueBricks)->GetUniqueModel(entry->UniqueID, entry->UniqueRotation));
		Vector pos = entry->Position;
		Matrix matrix;
		matrix = p_rot;
		pos *= matrix;
		pos.x += off.x;
		pos.y += off.y;
		pos.z += off.z;
		brick->SetPosition(pos);
		brick->SetOrientation(p_rot);
		brick->Activate();
	}

	int chassis = p_data->ChassisIndex;
	if (p_data->VersionNumber < 3) {
		chassis = 0;
	}
	cObject** wheel = &m_Objs[0][0];
	sCarBuilderEntry* info = &WheelData[chassis];
	for (i = 9; i != 0; i--) {
		for (int j = 4; j != 0; j--, wheel++) {
			(*wheel)->GetControl().SetRenderSleep(1);
		}
	}

	if (info->m_Type <= 8) {
		Quaternion flipped;
		Vector pos;
		pos.Set(0.0f, 1.0f, 0.0f);
		flipped.V = pos;
		flipped.R = 0.0f;
		flipped *= p_rot;
		for (int j = 0; j < 4; j++) {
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
			Matrix matrix;
			matrix = p_rot;
			pos *= matrix;
			pos.x += off.x;
			pos.y += off.y;
			pos.z += off.z;
			cGeneralStatic* peg = (cGeneralStatic*) m_Objs[info->m_Type][j];
			peg->SetPosition(pos);
			if (j & 1) {
				peg->SetOrientation(p_rot);
			}
			else {
				peg->SetOrientation(flipped);
			}
			peg->GetControl().SetRenderSleep(0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x46a880
void cCarDisplay::DestroyCar()
{
	int i;
	int j;
	cObject** wheel = &m_Objs[0][0];
	for (i = 9; i != 0; i--) {
		for (j = 4; j != 0; j--, wheel++) {
			(*wheel)->GetControl().SetRenderSleep(1);
		}
	}

	for (i = m_Count - 1; i >= 0; i--) {
		((cCarBrick*) m_ppBricks[i])->Deactivate();
	}

	m_Count = 0;
	m_pNewCar = 0;
}

// PLUS: a brick object had another car's brick a tick ago. The pictures between the ticks must not move the one to the other's
// place: the bricks jumped up and down whenever the car changed (PLUS.md "High refresh rate").
static void BlendPart(cObject* p_part, const Vector& p_pos, const Vector* p_from)
{
	cRenderObject* part = p_part->pRenderObject;
	Vector from = part->Pos;
	if (p_from) {
		from += *p_from;
		from -= p_pos;
	}
	SubFrame::CameFrom(&part->Pos.x, p_from ? &from.x : 0, 3);
	SubFrame::CameFrom(&part->Rot.V.x, 0, 4);
}

void cCarDisplay::Blend(const Vector& p_pos, const Vector* p_from)
{
	if (!SubFrame::On()) {
		return;
	}
	int i;
	for (i = 0; i < m_Count; i++) {
		BlendPart(m_ppBricks[i], p_pos, p_from);
	}
	for (i = 0; i < 36; i++) {
		BlendPart(m_Objs[i / 4][i % 4], p_pos, p_from);
	}
}

// FUNCTION: LEGORACERS2 0x46a8e0
void cCarDisplay::SetNewCar(sBrickCreationWrapper* p_data, const Vector& p_pos, const Quaternion& p_rot, int p_d, const Vector* p_from)
{
	if (m_Count > 0) {
		DestroyCar();
	}

	BuildCar(p_data, p_pos, p_rot, p_d);
	Blend(p_pos, p_from);
	m_pNewCar = p_data;
}
