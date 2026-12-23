// PLUS: the special vehicles as one list (Plus Special.h).

#include "Game Code/Game Objects/Plus Special.h"

#include "Engine/Core/Text Case.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Objects/Plus Brick Walker.h"
#include "Game Code/Game Objects/Plus Vehicle.h"

// In the order of the menus: the red mech, Berg, the blimp, the shuttle; later brick-built ones follow.
static int Brick(int p_kind) // which brick-built one, -1: one of PlusVehicle's
{
	return p_kind == 0 ? 0 : p_kind > PlusVehicle::c_kinds ? p_kind - PlusVehicle::c_kinds : -1;
}

int PlusSpecial::Kinds()
{
	static int s_offered = -1;
	if (s_offered < 0) {
		s_offered = !HasCommandLineSwitch("/stretch");
	}
	return s_offered ? PlusBrickWalker::Kinds() + PlusVehicle::c_kinds : 0;
}

const char* PlusSpecial::Title(int p_kind)
{
	return Brick(p_kind) >= 0 ? PlusBrickWalker::Title(Brick(p_kind)) : PlusVehicle::Title(p_kind - 1);
}

sBrickCreationWrapper* PlusSpecial::Set(int p_kind)
{
	return Brick(p_kind) >= 0 ? PlusBrickWalker::Set(Brick(p_kind)) : PlusVehicle::Set(p_kind - 1);
}

int PlusSpecial::KindOf(const sBrickCreationWrapper& p_set)
{
	int kind = PlusBrickWalker::KindOf(p_set);
	if (kind >= 0) {
		return kind ? kind + PlusVehicle::c_kinds : 0;
	}
	kind = PlusVehicle::KindOf(p_set);
	return kind < 0 ? -1 : kind + 1;
}

int PlusSpecial::Switch()
{
	char name[16];
	if (!Kinds() || !HasCommandLineSwitch("/playas") || !GetCommandLineSwitchString("/playas", name, sizeof(name))) {
		return -1;
	}
	for (int i = 0; i < Kinds(); i++) {
		if (StrCompareNoCase(name, Brick(i) >= 0 ? PlusBrickWalker::Name(Brick(i)) : PlusVehicle::Name(i - 1)) == 0) {
			return i;
		}
	}
	return -1;
}

void PlusSpecial::MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all)
{
	PlusBrickWalker::MarkBricks(p_mask, p_count, p_sets, p_numSets, p_all && Kinds());
	for (int k = 0; p_all && k < Kinds(); k++) { // of a race's cars all bricks are loaded anyway
		const sBrickCreationWrapper* set = Set(k);
		for (int i = 0; i < set->ActiveBricks; i++) {
			if (set->BrickData[i].UniqueID < p_count) {
				p_mask[set->BrickData[i].UniqueID] |= 1;
			}
		}
	}
}

int PlusSpecial::Standing(int p_kind, int p_index, cLegoUniqueBlocks* p_bricks, int& p_brick, cModel*& p_model, Vector& p_pos,
	Quaternion& p_rot)
{
	if (Brick(p_kind) < 0) {
		p_brick = 0;
		return PlusVehicle::Picture(p_kind - 1, p_index, p_model, p_pos, p_rot);
	}
	if (!PlusBrickWalker::Standing(Brick(p_kind), p_index, p_bricks, p_brick, p_pos, p_rot)) {
		return 0;
	}
	p_model = p_bricks->GetUniqueModel(p_brick, 0);
	return 1;
}

int PlusSpecial::LeavesNoTracks(const cLegoCar* p_car)
{
	return PlusBrickWalker::Is(p_car) || PlusVehicle::KindOf(p_car) >= 0;
}

int PlusSpecial::Walks(const cLegoCar* p_car)
{
	return PlusBrickWalker::Is(p_car) || PlusVehicle::KindOf(p_car) == PlusVehicle::Berg;
}

void PlusSpecial::Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp)
{
	p_lookUp = p_eyeUp = 0.0f;
	PlusBrickWalker::Camera(p_car, p_lookUp, p_eyeUp);
	PlusVehicle::Camera(p_car, p_lookUp, p_eyeUp);
}
