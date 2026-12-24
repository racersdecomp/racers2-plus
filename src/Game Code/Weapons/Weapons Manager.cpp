#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Weapons/Weapons Manager.h"

#include "Engine/Objects/CheckPoint.h"
#include "Engine/Render/Sub Frame.h" // PLUS

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Weapons/Lego Weapons.h"

#include "Game Code/Weapons/Weapon Pickups.h"
#include "Game Code/Bonus Games/Bonus Game Pickups.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Weapons/Weapon Nemesis.h"
#include "Game Code/Weapons/Weapon Shockwave.h"
#include "Game Code/Weapons/Weapon ThunderBall.h"
#include "Game Code/Weapons/Weapon CorkScrew.h"
#include "Game Code/Weapons/Weapon Bloodhound.h"
#include "Game Code/Weapons/Weapon Stealth.h"
#include "Game Code/Weapons/Weapon Oilslick.h"
#include "Game Code/Weapons/Weapon Icespikes.h"
#include "Engine/Render/Render Group Cache.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Camera.h"
#include "Engine/Core/Description Init.h"
#include <math.h>
#include <string.h>
#include "Engine/Render/BGRA.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Core/Random.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Texture UV.h"


// Static initialisers: 0x48fd40 (2 pi, from maths.h), 0x48fd60 (NoName), 0x48fd80 / 0x48fdb0
// (float globals). The jmp thunks in front of them are compiler generated.

// Unit-local constants (.rdata). 0x533f4c / 0x533f50 hold Speed Conversion.h's 2.2374 and 3.6, which this unit's
// remaining functions do not need.

// Pickup type weights (percent) per race position (row) and type (column), for 7 or more racers,
// 5 - 6 racers and fewer.
// GLOBAL: LEGORACERS2 0x533f58
const float gWeaponPercentages[8][7] = {{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
								   {0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f},
								   {18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
								   {17.0f, 11.0f, 11.0f, 11.0f, 22.0f, 17.0f, 11.0f},
								   {10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
								   {5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f},
								   {4.0f, 22.0f, 22.0f, 17.0f, 13.0f, 9.0f, 13.0f},
								   {0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f}};

// GLOBAL: LEGORACERS2 0x534038
const float gWeaponPercentagesSixRacers[6][7] = {{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
								   {0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f},
								   {18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
								   {10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
								   {5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f},
								   {0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f}};

// GLOBAL: LEGORACERS2 0x5340e0
const float gWeaponPercentagesFourRacers[4][7] = {{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
								   {18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
								   {10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
								   {4.0f, 20.0f, 25.0f, 20.0f, 13.0f, 5.0f, 13.0f}};


// Temporaries of the band set-up (built in place, copied as blocks).
struct sPickupColour : public sColour {
	sPickupColour(float p_r, float p_g, float p_b, float p_a)
	{
		Red = p_r;
		Green = p_g;
		Blue = p_b;
		Alpha = p_a;
	}
};

// FUNCTION: LEGORACERS2 0x48fdd0
cWeaponsManager::cWeaponsManager(sInitWeaponsManager* p_desc) : cObject(tGeneralM2, p_desc, 0), m_Count(0), m_PairCount(0), m_PickupCount(0)
{
}

// SYNTHETIC: LEGORACERS2 0x48fe70
// cWeaponsManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x48fe90
cWeaponsManager::~cWeaponsManager()
{
}

// FUNCTION: LEGORACERS2 0x48fea0
void cWeaponsManager::InitialiseObject()
{
	int i;
	if (!(GetControl().GetMemAlloced())) {
		m_PickupBandFx.Initialise();
		m_BonusPickupFx.Initialise();
		m_Count = 0;
		CreateAllWeaponsForThisGame();
	}

	cObject::InitialiseObject();
	m_PickupCount = 0;
	m_PairCount = 0;
	for (i = 0; i < m_Count; i++) {
		m_Items[i]->InitialiseObject();
	}

	for (i = 0; i < 80; i++) { // PORT: the longer table
		Pair(i).m_pOwner = 0;
		Pair(i).m_pItem = 0;
	}
}

// FUNCTION: LEGORACERS2 0x48ff30
void cWeaponsManager::ShutDownObject()
{
	for (int i = m_Count - 1; i >= 0; i--) {
		m_Items[i]->ShutDownObject();
	}

	cObject::ShutDownObject();
	DestroyAllWeaponsForThisGame();
	m_BonusPickupFx.Shutdown();
	m_PickupBandFx.Shutdown();
}

// FUNCTION: LEGORACERS2 0x48ff80
int cWeaponsManager::UpdateObject(float p_time)
{
	m_PickupBandFx.Update();
	m_BonusPickupFx.Update();
	return 1;
}

// FUNCTION: LEGORACERS2 0x48ffb0
void cWeaponsManager::ProcessMessage(String24& p_name, void* p_data)
{
	const String24* name = &p_name;
	if (*name == LRMSG_PlayerWantsWeapon) {
		sAIMessage* message = (sAIMessage*) p_data;
		if (GiveRacerAWeapon((cLegoRacer*) message->m_pRacer) == 1 && message->m_pPickup) {
			((cWeaponPickup*) message->m_pPickup)->PlayPickupSound();
			((cWeaponPickup*) message->m_pPickup)->SetStatus(tWeaponPickupCollected);

		}
	} else if (*name == LRMSG_PlayerDemandsWeapon) {
		sAIEventData* data = (sAIEventData*) p_data;
		RacerDemandsAWeapon((cLegoRacer*) data->m_pRacer, data->m_WeaponType);
	} else if (*name == LRMSG_PlayerFiresWeapon) {
		cLegoWeapon* item = DoesRacerHaveAWeapon((cLegoRacer*) p_data);
		if (item) {
			if (item->m_State == tWeaponStateSelecting) {
				item->SelectWeapon();
			} else if (item->m_State == tWeaponStateReady) {
				Tour::Used((cLegoRacer*) p_data, item->m_Kind); // PLUS
				item->UseWeapon();
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4900a0
void cWeaponsManager::RegisterPickup(cWeaponPickup* p_pickup)
{
	if (m_PickupCount < 0x40) {
		m_Pickups[m_PickupCount] = p_pickup;
		m_PickupCount++;
	}
}

// FUNCTION: LEGORACERS2 0x4900d0
int cWeaponsManager::GiveRacerAWeapon(cLegoRacer* p_racer)
{
	if (DoesRacerHaveAWeapon(p_racer)) {
		return 0;
	}

	return WeaponBlackBoxAllocator(p_racer) == 1;
}

// FUNCTION: LEGORACERS2 0x490100
int cWeaponsManager::RacerDemandsAWeapon(cLegoRacer* p_racer, int p_type)
{
	if (DoesRacerHaveAWeapon(p_racer)) {
		return 0;
	}

	WeaponInstantAllocator(p_racer, p_type);
	return 1;
}

// FUNCTION: LEGORACERS2 0x490130
cLegoWeapon* cWeaponsManager::DoesRacerHaveAWeapon(cLegoRacer* p_racer)
{
	for (int i = 0; i < m_PairCount; i++) {
		cLegoWeapon* item = Pair(i).m_pItem; // PORT: the longer table
		if (item->m_State != tWeaponStateReleased && Pair(i).m_pOwner == p_racer) { // PORT: the longer table
			return item;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x490170
void cWeaponsManager::WeaponIsActive(cLegoWeapon* p_item, cLegoRacer* p_racer)
{
	Pair(m_PairCount).m_pOwner = p_racer; // PORT: the longer table
	Pair(m_PairCount).m_pItem = p_item; // PORT: the longer table
	m_PairCount++;
}

// FUNCTION: LEGORACERS2 0x4901b0
void cWeaponsManager::WeaponIsInactive(cLegoWeapon* p_item, cLegoRacer* p_unused)
{
	int count = m_PairCount;
	int i = 0;
	for (; i < count; i++) {
		if (Pair(i).m_pItem == p_item) { // PORT: the longer table
			goto found;
		}
	}

	return;

found:
	if (i != count) {
		Pair(i).m_pItem = Pair(count - 1).m_pItem; // PORT: the longer table
		Pair(i).m_pOwner = Pair(count - 1).m_pOwner; // PORT: the longer table
	}

	m_PairCount--;
}

// FUNCTION: LEGORACERS2 0x490210
void cWeaponsManager::WeaponIsStolen(cLegoWeapon* p_item, cLegoRacer* p_unused)
{
	for (int i = 0; i < m_PairCount; i++) {
		if (Pair(i).m_pItem == p_item) { // PORT: the longer table
			Pair(i).m_pOwner = 0; // PORT: the longer table
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x490250
void cWeaponsManager::GiveRacerStolenWeapon(cLegoWeapon* p_item, cLegoRacer* p_racer)
{
	for (int i = 0; i < m_PairCount; i++) {
		if (Pair(i).m_pItem == p_item) { // PORT: the longer table
			Pair(i).m_pOwner = p_racer; // PORT: the longer table
			return;
		}
	}
}

// The descriptions the pickups are created from (their definitions are in the weapons' units).
// All have the layout of sInitGeneralMobile up to 0xf0 (Description Init.h).

// FUNCTION: LEGORACERS2 0x490290
void cWeaponsManager::CreateAllWeaponsForThisGame()
{
	int i;
	cLegoWeapon* object;
	for (i = 2; i != 0; i--) {
		object = new cWeaponNemesis(&DefaultWeaponInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 2; i != 0; i--) {
		object = new cWeaponShockwave(&DefaultWeaponInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 4; i != 0; i--) {
		object = new cWeaponThunderBall(&DefaultWeaponInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	const char* suffixes[2] = {"1", "2"};
	const char** suffix = suffixes;
	int n = 2;
	do {
		strcpy(DefaultLWCorkScrewInit.ObjName.Name, "CorkScrew");
		strcat(DefaultLWCorkScrewInit.ObjName.Name, *suffix);
		object = new cWeaponCorkScrew(&DefaultLWCorkScrewInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		n--;
		m_Count++;
		suffix++;
	} while (n != 0);

	for (i = 8; i != 0; i--) {
		object = new cWeaponSlizer(&DefaultLWSlizerInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 4; i != 0; i--) {
		object = new cWeaponBloodhound(&DefaultLWBloodhoundInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 4; i != 0; i--) {
		object = new cWeaponStealth(&DefaultWeaponInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 8; i != 0; i--) {
		object = new cWeaponOilslick(&DefaultWeaponInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}

	for (i = 8; i != 0; i--) {
		object = new cWeaponIcespikes(&DefaultLWIcespikesInit);
		object->GetControl().SetNoAutoDelete(1);
		m_Items[m_Count] = object;
		m_Count++;
	}
}

// FUNCTION: LEGORACERS2 0x490570
void cWeaponsManager::DestroyAllWeaponsForThisGame()
{
	for (int i = m_Count - 1; i >= 0; i--) {
		if (m_Items[i]) {
			delete m_Items[i];
		}
	}
}

// FUNCTION: LEGORACERS2 0x4905a0
int cWeaponsManager::WeaponBlackBoxAllocator(cLegoRacer* p_racer)
{
	sLegoWeaponProbSpread weights;
	cLegoWeapon* found;
	FindProbabilitySpread(weights, p_racer);
	float roll = CriticalScaled(100.0f);

	int type = 0;
	found = 0;
	for (int tries = 0; tries <= 20; tries++) {
		if (roll < weights.m_Prob[type] && weights.m_Prob[type] != 0.0f) {
			int wanted = type + 1;
			for (int i = 0; i < m_Count; i++) {
				cLegoWeapon* item = m_Items[i];
				if (item->m_Kind == wanted && item->m_State == tWeaponStateInactive) {
					found = item;
					break;
				}
			}
		}

		roll -= weights.m_Prob[type];
		if (found) {
			found->ActivateWeapon(p_racer);
			return 1;
		}

		type++;
		if (type >= 7) {
			type = 0;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4906a0
void cWeaponsManager::WeaponInstantAllocator(cLegoRacer* p_racer, int p_type)
{
	for (int i = 0; i < m_Count; i++) {
		cLegoWeapon* item = m_Items[i];
		if (item->m_Kind == p_type && item->m_State == tWeaponStateInactive) {
			item->ActivateWeapon(p_racer);
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4906f0
void cWeaponsManager::FindProbabilitySpread(sLegoWeaponProbSpread& p_out, cLegoRacer* p_racer)
{
	int i;
	// The pointer loop has two value-numbering temps more than `p_out.m_prob[i]`, which puts `p_out + 12` at
	// an id that makes c2 load p_out.m_prob[3] first in the += below.
	float* out = p_out.m_Prob;
	for (i = 0; i < 7; i++) {
		*out++ = 0.0f;
	}

	switch (gpRaceData->RaceType) {
	case tRaceTypeBattle:
		p_out.m_Prob[0] = 20.0f;
		p_out.m_Prob[1] = 0.0f;
		p_out.m_Prob[4] = 30.0f;
		p_out.m_Prob[5] = 15.0f;
		p_out.m_Prob[3] = 25.0f;
		p_out.m_Prob[2] = 0.0f;
		p_out.m_Prob[6] = 10.0f;
		break;
	case tRaceTypeTimeAttack:
		p_out.m_Prob[3] = 100.0f;
		p_out.m_Prob[0] = 0.0f;
		p_out.m_Prob[1] = 0.0f;
		p_out.m_Prob[4] = 0.0f;
		p_out.m_Prob[5] = 0.0f;
		p_out.m_Prob[2] = 0.0f;
		p_out.m_Prob[6] = 0.0f;
		break;
	default: {
		int place = p_racer->m_pRaceProgress->GetRacePosition() - 1;
		const int shift = Tour::PowerupShift(p_racer); // PLUS: the cards
		if (shift) {
			const int rows = gpRaceData->NumberOfRacers <= 4 ? 4 : gpRaceData->NumberOfRacers <= 6 ? 6 : 8;
			place = place + shift < rows ? place + shift : rows - 1;
		}
		for (i = 0; i < 7; i++) {
			if (gpRaceData->NumberOfRacers <= 4) {
				p_out.m_Prob[i] = gWeaponPercentagesFourRacers[place][i];
			} else if (gpRaceData->NumberOfRacers <= 6) {
				p_out.m_Prob[i] = gWeaponPercentagesSixRacers[place][i];
			} else {
				p_out.m_Prob[i] = gWeaponPercentages[place][i];
			}
		}

		if (p_racer->GetRacerControl() == tRacerControlComputer) {
			p_out.m_Prob[3] += p_out.m_Prob[1];
			p_out.m_Prob[1] = 0.0f;
		}
	}
	}
}

// FUNCTION: LEGORACERS2 0x4907f0
void cWeaponsManager::DeActivateAllWeapons()
{
	for (int i = 0; i < m_Count; i++) {
		if (m_Items[i]->m_State != tWeaponStateInactive) {
			m_Items[i]->DeactivateWeapon();
		}
	}
}

// The band's layer list constructor (0x479490) is called out of line here: the accessor calls below use up its inline share.

// STAND-IN, size fitted: PS2 cWeaponsManager::RemoveWeaponFromActiveList is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (160 bytes, 12 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cWeaponsManager::RemoveWeaponFromActiveList(cLegoWeapon* p_weapon)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand(); rand(); rand(); rand();
	fill++;

	for (int i = 0; i < m_PairCount; i++) {
		if (Pair(i).m_pItem == p_weapon) { // PORT: the longer table
			m_PairCount--;
			Pair(i) = Pair(m_PairCount); // PORT: the longer table
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x490830
void cWeaponPickupBandRenderer::Initialise()
{
	m_BandHue = 0;
	m_BandAngles = Vector(0.0f, 0.0f, 0.0f);
	cMaterialProps material;
	m_BandHueSpeed = 0x1680000 / (int) (cAtomPhysics::PhysicsFPS * 5);
	m_BandAngleSpeed = Vector(g_pi, -2.0f * g_pi, 0.0f);
	m_BandAngleSpeed *= 1.0f / ((float) (int) cAtomPhysics::PhysicsFPS + (float) (int) cAtomPhysics::PhysicsFPS);
	m_BandSegments = 0x20;
	m_ShellAngles = Vector(0.0f, 0.0f, 0.0f);
	m_ShellHue = 0xb40000;
	m_ShellBrightness = 0.0f;
	m_ShellHueSpeed = 0x1680000 / (int) (cAtomPhysics::PhysicsFPS * 5);
	m_ShellAngleSpeed = Vector(-g_pi, g_pi + g_pi, 0.0f);
	m_ShellAngleSpeed *= 1.0f / ((float) (int) cAtomPhysics::PhysicsFPS + (float) (int) cAtomPhysics::PhysicsFPS);
	material.m_Diffuse = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sPickupColour(0.6f, 0.6f, 0.6f, 0.0f);
	material.m_Specular = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.0f;
	material.m_TransparencyType = tAdditiveAlpha;
	m_BandMaterialId = cRenderer::Instance()->LoadMaterial(material, 0);
	m_pBandMaterial = cRenderer::Instance()->GetMaterial(m_BandMaterialId);
	m_BandTextureId = cRenderer::Instance()->LoadTexture("game data\\common\\textures\\pickup band.tga", tMapTypeBase, -1, 1, 1);
	m_pBandGroup = new cRenderGroup;
	int n = m_BandSegments;
	m_pBandGroup->SetMaterial(m_BandMaterialId);
	n <<= 1;
	m_pBandGroup->SetNumPrims(n - 2);
	m_pBandGroup->SetNumVertices(n);
	m_pBandGroup->SetVertices(cRenderer::Instance()->CreateVertexBuffer(0xb, n, 1, 0));
	m_pBandGroup->SetIndices(cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleStripPrimitive, n));
	m_pBandGroup->GetTextureBlends()->Reset(1);
	m_pBandGroup->GetTextureBlends()->AddLayer(0, m_BandTextureId, 0, 3);

	cVertexBuffer* vertices = m_pBandGroup->GetVertices();
	if (vertices->Open(0, 0, 1, 0) == 1) {
		float angle = 0.0f;
		float v = 1.0f;
		float angleStep = (g_pi + g_pi) / (float) m_BandSegments;
		float vStep = -2.0f / (float) m_BandSegments;
		vertices->SetVertex(0);
		int i = 0;
		if (m_BandSegments > 0) {
			do {
				float c = (float) cos(angle);
				float x = cosf(angle) * -0.95f; // PORT: the position takes the cosine unrounded, as in the original
				Vector normal;
				normal = Vector(-c, 0.0f, (float) sin(angle));
				vertices->SetVector(Vector(x, 0.15f, (float) sin(angle) * 0.95f));
				vertices->SetNormal(normal);
				vertices->SetTextureCoord(0, cTextureUV(0.0f, v));
				vertices->SetNextVertex();
				vertices->SetVector(Vector(x, -0.15f, (float) sin(angle) * 0.95f));
				vertices->SetNormal(normal);
				vertices->SetTextureCoord(0, cTextureUV(1.0f, v));
				vertices->SetNextVertex();
				v = vStep + v;
				angle = angleStep + angle;
				i++;
			} while (i < m_BandSegments);
		}

		vertices->Close(1);
	}

	cPrimitiveBuffer* indices = m_pBandGroup->GetIndices();
	if (indices->Open(0, 0, 1) == 1) {
		
		unsigned short* temp = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(n * 2, "Temp indices");
		unsigned short* p = temp;
		for (int j = 0; j < n; j++) {
			*p = (short) j;
			p++;
		}

		indices->AddIndices(temp, n);
		cMemorySystem::GetMemorySys()->FreeMemory(temp);
		indices->Close(1, 1);
	}

	cRenderer::Instance()->FinaliseRenderGroup(*m_pBandGroup);
	material.m_TransparencyType = tAdditiveColour;
	m_ShellMaterialId = cRenderer::Instance()->LoadMaterial(material, 0);
	m_pShellMaterial = cRenderer::Instance()->GetMaterial(m_ShellMaterialId);
	m_ShellTextureId = cRenderer::Instance()->LoadTexture("game data\\common\\textures\\pickup shell.tga", tMapTypeBase, -1, 1, 1);
	cRenderer::Instance()->MakeSphere(m_pShellGroup, m_ShellMaterialId, m_ShellTextureId, (((cRenderer::Instance()->DetailLevel >= 5) - 1) & 0xfffffffe) + 8, 1.34f, 2.0f);
	Update();
}

// FUNCTION: LEGORACERS2 0x490dc0
void cWeaponPickupBandRenderer::Shutdown()
{
	if (m_pShellGroup) {
		delete m_pShellGroup;
		m_pShellGroup = 0;
	}

	gpRenderer->UnloadTexture(m_ShellTextureId, 1);
	gpRenderer->UnloadMaterial(m_ShellMaterialId);
	gpRenderer->UnloadTexture(m_BandTextureId, 1);
	gpRenderer->UnloadMaterial(m_BandMaterialId);
	if (m_pBandGroup) {
		delete m_pBandGroup;
		m_pBandGroup = 0;
	}
}

// FUNCTION: LEGORACERS2 0x490e50
int cWeaponPickupBandRenderer::Update()
{
	SubFrame::Track(&m_BandMatrix.m[0][0], 9); // PLUS
	SubFrame::Track(&m_ShellMatrix.m[0][0], 9); // PLUS
	SubFrame::Track(&m_BandColour.Red, 4); // PLUS
	SubFrame::Track(&m_ShellColour.Red, 4); // PLUS
	SubFrame::Track(&m_BandBrightness, 1); // PLUS
	SubFrame::Track(&m_ShellBrightness, 1); // PLUS
	m_BandHue += m_BandHueSpeed;
	if (m_BandHue >= 0x1680000) {
		m_BandHue -= 0x1680000;
	}

	Vector* euler = &m_BandAngles;
	euler->x = m_BandAngleSpeed.x + euler->x;
	euler->y = m_BandAngleSpeed.y + euler->y;
	euler->z = m_BandAngleSpeed.z + euler->z;
	m_BandMatrix.RotAnglesToMatrix(*euler);
	SetBGRA(m_BandColour, gpRenderer->ConvertHSVToBGR(m_BandHue >> 16, 0x3ff, 0x3ff));
	sColour* emissive = &m_pBandMaterial->m_Emissive;
	emissive->Red = m_BandColour.Red;
	emissive->Green = m_BandColour.Green;
	emissive->Blue = m_BandColour.Blue;
	emissive->Alpha = m_BandColour.Alpha;
	m_ShellHue += m_ShellHueSpeed;
	if (m_ShellHue >= 0x1680000) {
		m_ShellHue -= 0x1680000;
	}

	euler = &m_ShellAngles;
	euler->x = m_ShellAngleSpeed.x + euler->x;
	euler->y = m_ShellAngleSpeed.y + euler->y;
	euler->z = m_ShellAngleSpeed.z + euler->z;
	m_ShellMatrix.RotAnglesToMatrix(*euler);
	SetBGRA(m_ShellColour, gpRenderer->ConvertHSVToBGR(m_ShellHue >> 16, 0x3ff, 0x3ff));
	m_ShellBrightness = sinf(m_ShellAngles.y) * 0.25f + 0.75f;
	m_BandBrightness = cosf(m_ShellAngles.y) * 0.25f + 0.75f;
	return 1;
}

// Colour times a scalar: the copy is scaled in place and copied out (the original's by-value colour product).
// FUNCTION: LEGORACERS2 0x491040
void cWeaponPickupBandRenderer::RenderDirectly(void* p_object)
{
	cGeneralMobile& mobile = *(cGeneralMobile*) p_object;
	float fade = mobile.pRenderObject->Fade;
	float intensity = 1.0f - fade;
	sColour colour = m_ShellColour;
	colour *= intensity * m_ShellBrightness;
	m_pShellMaterial->m_Emissive = colour;
	gpRenderer->SetWorldMatrix(&m_ShellMatrix, mobile.GetPosition());
	gpRenderer->ProcessAndRenderGeometry(*m_pShellGroup);
	colour = m_BandColour;
	colour *= intensity * m_BandBrightness;
	m_pShellMaterial->m_Emissive = colour;
	gpRenderer->SetWorldMatrix(&m_BandMatrix, mobile.GetPosition());
	gpRenderer->ProcessAndRenderGeometry(*m_pShellGroup);
	m_pBandMaterial->m_Transparency = fade;
	gpRenderer->ProcessAndRenderGeometry(*m_pBandGroup);
}

// FUNCTION: LEGORACERS2 0x4911e0
void cWeaponsManager::RenderPickupBand(cWeaponPickup* p_object)
{
	int light = gpRenderer->GetZOrder(p_object->GetPosition());
	gpRenderer->Caches[0]->Add(tEffectRenderer, p_object, &m_PickupBandFx, light);
}


// FUNCTION: LEGORACERS2 0x491220
void cBonusPickupRenderer::Initialise()
{
	cMaterialProps material;
	m_Angle = 0xb40000;
	m_Rot = Vector(0.0f, 0.0f, 0.0f);
	m_AngleSpeed = 0x1680000 / (int) (cAtomPhysics::PhysicsFPS * 5);
	m_RotSpeed = Vector(0.0f, g_pi + g_pi, g_pi);
	m_RotSpeed *= 1.0f / ((float) (int) cAtomPhysics::PhysicsFPS + (float) (int) cAtomPhysics::PhysicsFPS);
	material.m_Diffuse = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Specular = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sPickupColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.5f;
	material.m_TransparencyType = tAdditiveColour;
	m_MaterialId = gpRenderer->LoadMaterial(material, 0);
	m_pMaterial = gpRenderer->GetMaterial(m_MaterialId);
	m_TextureId = gpRenderer->LoadTexture("game data\\common\\textures\\bonus game pickup.tga", tMapTypeBase, -1, 1, 1);
	gpRenderer->MakeSphere(m_pGroup, m_MaterialId, m_TextureId, gpRenderer->DetailLevel < 5 ? 6 : 8, 1.34f, 2.5f);
	cVertexBuffer* vertices = m_pGroup->pVertexBuffer;
	if (vertices->Open(0, 0, 0, 0) == 1) {
		vertices->SetVertex(0);
		int count = vertices->GetNumVertices();
		for (int i = 0; i < count; i++) {
			vertices->GetVector()->x *= 1.5f;
			vertices->GetVector()->y *= 0.8f;
			vertices->GetVector()->z *= 1.5f;
			vertices->SetNextVertex();
		}

		vertices->Close(1);
	}

	gpRenderer->FinaliseRenderGroup(*m_pGroup);
	Update();
}

// FUNCTION: LEGORACERS2 0x491460
void cBonusPickupRenderer::Shutdown()
{
	if (m_pGroup) {
		delete m_pGroup;
		m_pGroup = 0;
	}

	gpRenderer->UnloadTexture(m_TextureId, 1);
	gpRenderer->UnloadMaterial(m_MaterialId);
}

// FUNCTION: LEGORACERS2 0x4914b0
int cBonusPickupRenderer::Update()
{
	SubFrame::Track(&m_MatrixA.m[0][0], 9); // PLUS
	SubFrame::Track(&m_MatrixB.m[0][0], 9); // PLUS
	m_Angle += m_AngleSpeed;
	if (m_Angle >= 0x1680000) {
		m_Angle -= 0x1680000;
	}

	int other = m_Angle + 0xb40000;
	if (other >= 0x1680000) {
		other -= 0x1680000;
	}

	Vector* rot = &m_Rot;
	rot->x = m_RotSpeed.x + rot->x;
	float sy = m_RotSpeed.y;
	rot->y = sy + rot->y;
	rot->z = m_RotSpeed.z + rot->z;
	m_MatrixA.RotAnglesToMatrix(*rot);
	Vector flipped;
	float x = rot->x;
	flipped.x = x;
	flipped.y = -m_Rot.y;
	float z = m_Rot.z;
	flipped.z = z;
	m_MatrixB.RotAnglesToMatrix(flipped);
	SetBGRA(m_ColourA, gpRenderer->ConvertHSVToBGR(m_Angle >> 16, 0x3ff, 0x3ff));
	SetBGRA(m_ColourB, gpRenderer->ConvertHSVToBGR(other >> 16, 0x3ff, 0x3ff));
	return 1;
}

// A material colour with the scaling operator the fade code uses.

// FUNCTION: LEGORACERS2 0x491650
void cBonusPickupRenderer::RenderDirectly(void* p_object)
{
	float fade = ((cGeneralMobile*) p_object)->pRenderObject->Fade;
	float intensity = 1.0f - fade;
	sColour colour = m_ColourA;
	colour *= intensity;
	m_pMaterial->m_Emissive = colour;
	cGeneralMobile* mobile = (cGeneralMobile*) p_object;
	gpRenderer->SetWorldMatrix(&m_MatrixA, mobile->GetPosition());
	gpRenderer->ProcessAndRenderGeometry(*m_pGroup);
	colour = m_ColourB;
	colour *= intensity;
	m_pMaterial->m_Emissive = colour;
	gpRenderer->SetWorldMatrix(&m_MatrixB, mobile->GetPosition());
	gpRenderer->ProcessAndRenderGeometry(*m_pGroup);
}

// FUNCTION: LEGORACERS2 0x4917c0
void cWeaponsManager::RenderBonusPickup(cBonusPickup* p_object)
{
	int light = gpRenderer->GetZOrder(p_object->GetPosition());
	gpRenderer->Caches[0]->Add(tEffectRenderer, p_object, &m_BonusPickupFx, light);
}
