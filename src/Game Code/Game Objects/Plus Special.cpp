// PLUS: the special vehicles as one list (Plus Special.h).

#include "Game Code/Game Objects/Plus Special.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/Text Case.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Plus Brick Walker.h"
#include "Game Code/Game Objects/Plus Chop.h"
#include "Game Code/Game Objects/Plus Vehicle.h"

#include <string.h>

// In the order of the menus and of "/netcar 100" and up. New ones go last.
enum { c_brick = 100, c_chop = 200, c_car = 300 }; // c_car: and the number in pCarCreationData
static const int s_Order[] = {
	c_brick + 0, // the red mech
	PlusVehicle::Berg,
	PlusVehicle::Blimp,
	c_brick + 1, // the shuttle
	PlusVehicle::TRex,
	PlusVehicle::Stegosaurus,
	PlusVehicle::Triceratops,
	PlusVehicle::Pteranodon,
	c_brick + 2, // the sea plane
	c_chop + 0, // the three-wheeler
	c_chop + 1, // the red walker
	c_chop + 2, // the walker on four legs
	c_chop + 3, // the boulder
	c_chop + 4, // the blue mech
	c_chop + 5, // the hopper
	c_chop + 6, // postvan
	c_chop + 7, // towtruck
	c_chop + 8, // policecar
	c_chop + 9, // towncar
	c_chop + 10, // coastcar
	c_chop + 11, // coasttrike
	c_chop + 12, // digger
	c_chop + 13, // dumper
	c_chop + 14, // sitedumper
	c_chop + 15, // lifeboat
	c_chop + 16, // dinghy
	c_chop + 17, // firedinghy
	c_chop + 18, // coastheli
	c_chop + 19, // fireheli
	c_chop + 20, // policeheli
	c_chop + 21, // newsheli
	c_chop + 22, // transporter
	c_chop + 23, // arcticheli
	c_chop + 24, // cargoplane
	c_chop + 25, // snowplane
	c_chop + 26, // submarine
	c_chop + 27, // redhover
	c_chop + 28, // bluehover
	c_chop + 29, // purplehover
	c_chop + 30, // beigehover
	c_chop + 31, // spacebuggy
	PlusVehicle::PolarBear,
	PlusVehicle::Albatross,
	PlusVehicle::TyreMan,
	c_car + 4, // Sandy Bay's fire truck
	c_car + 0x26, // the Xalax racers
	c_car + 0x27,
	c_car + 0x28,
	c_car + 0x29,
	c_car + 0x2a,
	c_car + 0x2b,
	c_car + 0x2c,
	c_car + 0x25, // Rocket Racer's
	c_car + 15, // Sam Sinister's
	c_car + 0x2d, // of Sandy Bay's bonus games
};
static const int c_kinds = sizeof(s_Order) / sizeof(s_Order[0]);

static int Brick(int p_kind) // which brick-built one, -1: one of PlusVehicle's
{
	return s_Order[p_kind] < c_brick || s_Order[p_kind] >= c_chop ? -1 : s_Order[p_kind] - c_brick;
}

static int Chop(int p_kind) // which chopped one, -1: one of the others
{
	return s_Order[p_kind] < c_chop || s_Order[p_kind] >= c_car ? -1 : s_Order[p_kind] - c_chop;
}

static int Car(int p_kind) // which of the game's brick cars, -1: one of the others
{
	return s_Order[p_kind] < c_car ? -1 : s_Order[p_kind] - c_car;
}

static const struct {
	int m_Car;
	const char* m_pName; // of /playas
	const char* m_pTitle;
} s_Cars[] = {
	{4, "firetruck", "FIRE TRUCK"},
	{0x26, "chill", "CHILL"},
	{0x27, "duster", "DUSTER"},
	{0x28, "freeze", "FREEZE"},
	{0x29, "ghost", "GHOST"},
	{0x2a, "lightor", "LIGHTOR"},
	{0x2b, "snake", "SNAKE"},
	{0x2c, "warrior", "WARRIOR"},
	{0x25, "rocketracer", "ROCKET RACER"},
	{15, "sinister", "SAM SINISTER"},
	{0x2d, "bonuscar", "BONUS CAR"},
};

static const char* CarText(int p_car, int p_title)
{
	int i = 0;
	while (s_Cars[i].m_Car != p_car) {
		i++;
	}
	return p_title ? s_Cars[i].m_pTitle : s_Cars[i].m_pName;
}

static int Kind(int p_which)
{
	for (int i = 0; i < c_kinds; i++) {
		if (s_Order[i] == p_which) {
			return i;
		}
	}
	return -1;
}

int PlusSpecial::Kinds()
{
	static int s_offered = -1;
	if (s_offered < 0) {
		s_offered = !HasCommandLineSwitch("/stretch");
	}
	return s_offered ? c_kinds : 0;
}

const char* PlusSpecial::Title(int p_kind)
{
	if (Car(p_kind) >= 0) {
		return CarText(Car(p_kind), 1);
	}
	if (Chop(p_kind) >= 0) {
		return PlusChop::Title(Chop(p_kind));
	}
	return Brick(p_kind) >= 0 ? PlusBrickWalker::Title(Brick(p_kind)) : PlusVehicle::Title(s_Order[p_kind]);
}

sBrickCreationWrapper* PlusSpecial::Set(int p_kind)
{
	if (Car(p_kind) >= 0) {
		return gTheGameManager.pSecondaryManager->pCarCreationData[Car(p_kind)];
	}
	if (Chop(p_kind) >= 0) {
		return PlusChop::Set(Chop(p_kind));
	}
	return Brick(p_kind) >= 0 ? PlusBrickWalker::Set(Brick(p_kind)) : PlusVehicle::Set(s_Order[p_kind]);
}

int PlusSpecial::KindOf(const sBrickCreationWrapper& p_set)
{
	int kind = PlusBrickWalker::KindOf(p_set);
	if (kind >= 0) {
		return Kind(c_brick + kind);
	}
	kind = PlusChop::KindOf(p_set);
	if (kind >= 0) {
		return Kind(c_chop + kind);
	}
	kind = PlusVehicle::KindOf(p_set);
	return kind < 0 ? -1 : Kind(kind);
}

static int Same(const sBrickCreationWrapper& p_a, const sBrickCreationWrapper& p_b)
{
	if (p_a.ActiveBricks != p_b.ActiveBricks || p_a.ChassisIndex != p_b.ChassisIndex) {
		return 0;
	}
	for (int i = 0; i < p_a.ActiveBricks; i++) {
		if (memcmp(&p_a.BrickData[i], &p_b.BrickData[i], sizeof(p_a.BrickData[i]))) {
			return 0;
		}
	}
	return p_a.ActiveBricks > 0;
}

int PlusSpecial::Chosen(const sBrickCreationWrapper& p_set)
{
	int kind = KindOf(p_set);
	for (int i = 0; kind < 0 && i < Kinds(); i++) {
		if (Car(i) >= 0 && Same(p_set, *Set(i))) {
			kind = i;
		}
	}
	return kind;
}

int PlusSpecial::Apart(const sBrickCreationWrapper& p_set)
{
	int kind = Kinds() ? Chosen(p_set) : -1;
	return kind >= 0 && (Car(kind) < 0 || Car(kind) > 0x25); // the others are driven in Classic too
}

int PlusSpecial::Switch()
{
	char name[16];
	if (!Kinds() || !HasCommandLineSwitch("/playas") || !GetCommandLineSwitchString("/playas", name, sizeof(name))) {
		return -1;
	}
	for (int i = 0; i < Kinds(); i++) {
		const char* own = Car(i) >= 0 ? CarText(Car(i), 0) : Chop(i) >= 0 ? PlusChop::Name(Chop(i)) :
			Brick(i) >= 0 ? PlusBrickWalker::Name(Brick(i)) : PlusVehicle::Name(s_Order[i]);
		if (StrCompareNoCase(name, own) == 0) {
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
	if (Car(p_kind) >= 0) {
		return 0; // drawn as any car
	}
	if (Chop(p_kind) >= 0) {
		p_brick = 0;
		return PlusChop::Picture(Chop(p_kind), p_index, p_model, p_pos, p_rot);
	}
	if (Brick(p_kind) < 0) {
		p_brick = 0;
		return PlusVehicle::Picture(s_Order[p_kind], p_index, p_model, p_pos, p_rot);
	}
	if (!PlusBrickWalker::Standing(Brick(p_kind), p_index, p_bricks, p_brick, p_pos, p_rot)) {
		return 0;
	}
	p_model = p_bricks->GetUniqueModel(p_brick, 0);
	return 1;
}

void PlusSpecial::Bounds(int p_kind, Vector& p_min, Vector& p_max)
{
	static struct {
		int m_Known;
		Vector m_Min, m_Max;
	} s_Bounds[c_kinds];
	if (Car(p_kind) >= 0) {
		p_min = Set(p_kind)->CarMinBound;
		p_max = Set(p_kind)->CarMaxBound;
		return;
	}
	if (!s_Bounds[p_kind].m_Known) {
		cLegoUniqueBlocks* bricks = gTheGameManager.pSecondaryManager->pUniqueBlocksManager;
		Vector low(1000.0f, 1000.0f, 1000.0f), high(-1000.0f, -1000.0f, -1000.0f);
		int id;
		cModel* model;
		Vector place;
		Quaternion turn;
		float hips = 0.0f;
		float size = Chop(p_kind) >= 0 || Brick(p_kind) >= 0 ? 1.0f : PlusVehicle::PictureSize(s_Order[p_kind], hips);
		for (int i = 0; Standing(p_kind, i, bricks, id, model, place, turn); i++) {
			if (!model) {
				continue;
			}
			Matrix matrix;
			matrix = turn;
			for (int k = 0; k < (int) model->pDetailLevels->NumRenderGroups; k++) {
				cVertexBuffer* points = model->pDetailLevels->pRenderGroups[k].pVertexBuffer;
				int count = points->GetNumVertices();
				if (points->Open(0, count, 0, 0) != 1) {
					continue;
				}
				for (int v = 0; v < count; v++) {
					points->SetVertex(v);
					const float* at = (const float*) points->GetVector();
					Vector point(at[0] * size, at[1] * size, at[2] * size); // a beast's skin is as it was made
					point *= matrix;
					point += place;
					low.Set(point.x < low.x ? point.x : low.x, point.y < low.y ? point.y : low.y, point.z < low.z ? point.z : low.z);
					high.Set(point.x > high.x ? point.x : high.x, point.y > high.y ? point.y : high.y, point.z > high.z ? point.z : high.z);
				}
				points->Close(0);
			}
		}
		if (hips > 0.0f && low.y > place.y - 0.1f) { // made standing on its origin, but drawn with that at its hips
			low.y -= hips;
			high.y -= hips;
		}
		low.y -= 0.4f; // as cCarDisplay::BuildCar
		high.y -= 0.4f;
		s_Bounds[p_kind].m_Min = low;
		s_Bounds[p_kind].m_Max = high;
		s_Bounds[p_kind].m_Known = 1;
	}
	p_min = s_Bounds[p_kind].m_Min;
	p_max = s_Bounds[p_kind].m_Max;
}

int PlusSpecial::LeavesNoTracks(const cLegoCar* p_car)
{
	return PlusBrickWalker::Is(p_car) || PlusVehicle::KindOf(p_car) >= 0 || PlusChop::KindOf(p_car) >= 0;
}

int PlusSpecial::Walks(const cLegoCar* p_car)
{
	return PlusBrickWalker::Is(p_car) || PlusVehicle::IsBeast(p_car) || PlusChop::Walks(p_car);
}

float PlusSpecial::Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp)
{
	p_lookUp = p_eyeUp = 0.0f;
	PlusBrickWalker::Camera(p_car, p_lookUp, p_eyeUp);
	PlusVehicle::Camera(p_car, p_lookUp, p_eyeUp);
	return PlusChop::Camera(p_car, p_lookUp, p_eyeUp);
}

int PlusSpecial::TallGate()
{
	if (gpRaceData->WorldID == tWorldMars && gpRaceData->TrackID == 5) {
		return 0; // the boss race has them already
	}
	for (int i = 0; Kinds() && i < gpRaceData->NumberOfRacers; i++) {
		if (PlusChop::Tall(gpRaceData->RacerData[i].Bricks)) {
			return 1;
		}
	}
	return 0;
}

static struct sRaised {
	const cObject* m_pObject;
	float m_Y;
} s_Raised[96];
static int s_numRaised;

static void Raise(cObject* p_object)
{
	Vector at = *p_object->pPhysicsObject->GetPosition();
	int i = 0;
	while (i < s_numRaised && s_Raised[i].m_pObject != p_object) {
		i++;
	}
	if (i == sizeof(s_Raised) / sizeof(s_Raised[0]) || (i < s_numRaised && s_Raised[i].m_Y == at.y)) {
		return; // it is up there
	}
	at.y += PlusSpecial::c_gateRise;
	p_object->pPhysicsObject->SetPosition(at);
	s_Raised[i].m_pObject = p_object;
	s_Raised[i].m_Y = at.y;
	s_numRaised = i < s_numRaised ? s_numRaised : i + 1;
}

static int IsRaised(const cObject* p_object)
{
	int i = 0;
	while (i < s_numRaised && s_Raised[i].m_pObject != p_object) {
		i++;
	}
	return i < s_numRaised;
}

// A banner that hovers over the road, with nothing over it.
static int IsBanner(cObject* p_object)
{
	if (!p_object->pRenderObject) {
		return 0;
	}
	const char* name = strrchr(p_object->pRenderObject->Name.Name, '\\');
	if (!name || (StrCompareNoCase(name + 1, "cpfloater.md2") != 0 && StrCompareNoCase(name + 1, "pit_banner.md2") != 0)) {
		return 0;
	}
	Vector from = *p_object->pPhysicsObject->GetPosition();
	from.y += 4.0f;
	Vector to = from;
	to.x += 0.02f; // the collision grid is walked along a line, not a point
	to.y += PlusSpecial::c_gateRise;
	to.z += 0.01f;
	cCollisionInfo hit;
	return !pCollisionSystem->RayIntersect(from, to, hit);
}

void PlusSpecial::RaiseGates(const cObject* p_start, int p_first)
{
	if (p_first) {
		s_numRaised = 0;
	}
	if (!TallGate()) {
		return;
	}
	int i;
	for (i = 0; i < cObjectList::NumOfWorldObjects; i++) {
		cObject* object = cObjectList::ppMainpObjectList[i];
		if (object->pPhysicsObject && (IsRaised(object) || (p_first && IsBanner(object)))) {
			Raise(object);
		}
	}
	for (i = 0; i < cObjectList::NumOfWorldObjects; i++) { // their rotors
		cObject* object = cObjectList::ppMainpObjectList[i];
		if (object->pPhysicsObject && object->pParent && (object->pParent == p_start || IsRaised(object->pParent))) {
			Raise(object);
		}
	}
}

void PlusSpecial::Load(cLegoCar* p_car)
{
	PlusVehicle::Load(p_car);
	PlusBrickWalker::Load(p_car);
	PlusChop::Load(p_car);
}

void PlusSpecial::Unload(cLegoCar* p_car)
{
	PlusVehicle::Unload(p_car);
	PlusBrickWalker::Unload(p_car);
	PlusChop::Unload(p_car);
}

void PlusSpecial::Update(cLegoCar* p_car, float p_time)
{
	PlusBrickWalker::Update(p_car, p_time);
	PlusVehicle::Update(p_car, p_time);
	PlusChop::Update(p_car, p_time);
}

int PlusSpecial::Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot)
{
	return (PlusBrickWalker::Count && PlusBrickWalker::Place(p_brick, p_pos, p_rot))
		|| (PlusChop::Count && PlusChop::Place(p_brick, p_pos, p_rot));
}

int PlusSpecial::Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn)
{
	return PlusBrickWalker::Seat(p_racer, p_pos, p_turn) || PlusChop::Seat(p_racer, p_pos, p_turn);
}

void PlusSpecial::HitFrom(cLegoCar* p_car, const Vector& p_direction)
{
	PlusBrickWalker::HitFrom(p_car, p_direction);
	PlusChop::HitFrom(p_car, p_direction);
}

void PlusSpecial::HitAt(const Vector& p_pos)
{
	PlusBrickWalker::HitAt(p_pos);
	PlusChop::HitAt(p_pos);
}

int PlusSpecial::NextOff(const cLegoCar* p_car)
{
	int next = PlusBrickWalker::Count ? PlusBrickWalker::NextOff(p_car) : -1;
	return next < 0 && PlusChop::Count ? PlusChop::NextOff(p_car) : next;
}

int PlusSpecial::NextOn(const cLegoCar* p_car)
{
	int next = PlusBrickWalker::Count ? PlusBrickWalker::NextOn(p_car) : -1;
	return next < 0 && PlusChop::Count ? PlusChop::NextOn(p_car) : next;
}

int PlusSpecial::Draw(cObject* p_object)
{
	return (PlusVehicle::Count && PlusVehicle::Draw(p_object)) || (PlusBrickWalker::Count && PlusBrickWalker::Draw(p_object))
		|| (PlusChop::Count && PlusChop::Draw(p_object));
}
