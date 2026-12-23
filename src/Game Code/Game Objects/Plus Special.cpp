// PLUS: the special vehicles as one list (Plus Special.h).

#include "Game Code/Game Objects/Plus Special.h"

#include "Engine/Core/Text Case.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Objects/Plus Brick Walker.h"
#include "Game Code/Game Objects/Plus Vehicle.h"

static int Walkers()
{
	return PlusBrickWalker::Kinds();
}

int PlusSpecial::Kinds()
{
	static int s_offered = -1;
	if (s_offered < 0) {
		s_offered = !HasCommandLineSwitch("/stretch");
	}
	return s_offered ? Walkers() + PlusVehicle::c_kinds : 0;
}

const char* PlusSpecial::Title(int p_kind)
{
	return p_kind < Walkers() ? PlusBrickWalker::Title(p_kind) : PlusVehicle::Title(p_kind - Walkers());
}

sBrickCreationWrapper* PlusSpecial::Set(int p_kind)
{
	return p_kind < Walkers() ? PlusBrickWalker::Set(p_kind) : PlusVehicle::Set(p_kind - Walkers());
}

int PlusSpecial::KindOf(const sBrickCreationWrapper& p_set)
{
	int kind = PlusBrickWalker::KindOf(p_set);
	if (kind < 0) {
		kind = PlusVehicle::KindOf(p_set);
		kind = kind < 0 ? -1 : kind + Walkers();
	}
	return kind;
}

int PlusSpecial::Switch()
{
	char name[16];
	if (!Kinds() || !HasCommandLineSwitch("/playas") || !GetCommandLineSwitchString("/playas", name, sizeof(name))) {
		return -1;
	}
	for (int i = 0; i < Kinds(); i++) {
		if (StrCompareNoCase(name, i < Walkers() ? PlusBrickWalker::Name(i) : PlusVehicle::Name(i - Walkers())) == 0) {
			return i;
		}
	}
	return -1;
}

void PlusSpecial::MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all)
{
	PlusBrickWalker::MarkBricks(p_mask, p_count, p_sets, p_numSets, p_all && Kinds());
	for (int k = Walkers(); p_all && k < Kinds(); k++) { // of a race's cars all bricks are loaded anyway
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
	if (p_kind >= Walkers()) {
		p_brick = 0;
		return PlusVehicle::Picture(p_kind - Walkers(), p_index, p_model, p_pos, p_rot);
	}
	if (!PlusBrickWalker::Standing(p_kind, p_index, p_bricks, p_brick, p_pos, p_rot)) {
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
