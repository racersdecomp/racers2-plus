// Explosion Effects.h before Effects Manager.h: the original flushes sFxPool::GetItem after cBoulderObject's inlines.
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Effects/Explosion Effects.h"
#include "Game Code/Effects/Effects Manager.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Description Init.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Core/Random.h"
#include "Engine/Sound/PC Sound Engine.h" // sInitSoundEffect
#include "Engine/Terrain/Terrain.h"
#include "Engine/Terrain/Terrain Generic.h"

#include <stdio.h>

// match-only GUARD-PAD (rules D35, D37): 1 unused class-static declaration moves the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00;
};

// Unit 0x473150 - 0x4742b0: the effect spawner cExplosionManager (Effects Manager.h) and the pool of
// idle clients it creates. The statics at 0x571ca8 - 0x571e60 are this unit's.

// The description of the rock the explosion boulders are built from: the head of a
// sInitGeneralMobile up to and including the mobile flags (0xf0 bytes; the static ends at 0x571e3c).
// The original builds it from temporaries: the name block, the placement + mass + scale block and
// the model file name are each built on the stack and copied in.




// SIZE 0x38



// Own-unit constants.

// Compiler-generated: the maths.h 2 pi initialiser pair (0x473150 thunk, 0x473160).

// FUNCTION: LEGORACERS2 0x4731f0
cExplosionManager::cExplosionManager()
	: pElements(0)
{
}

// FUNCTION: LEGORACERS2 0x473210
void cExplosionManager::ReinitialiseElements(int p_count, sFxPool* p_pool)
{
	for (int i = 0; i < p_count; i++) {
		p_pool->GetItem(i)->Reinitialise();
	}
}

// Fills a pool and starts every item. An inline helper in the original too (L3g): from pool 0x3c on its accessor
// 0x473b30 is CALLED (nested share too small), while the boulder loop's direct accessor site is inlined again.
// Initialise passes the Fireball and BlastRing pools through ONE pointer local `pool` and the
// other five directly (fx44: HotFragments direct gives the original's `mov ecx,[stride]; imul ecx,esi` operand order,
// IdleA direct puts its `lea` after the `new` as the original; BlastRing direct).
// p_data is a cExplosionRenderer* as PS2 cExplosionList::pList.
inline void sFxPool::Init(cExplosionRenderer* p_data, int p_stride, int p_count)
{
	m_pData = p_data;
	m_Stride = p_stride;
	m_Count = p_count;
	m_Used = 0;
	for (int i = 0; i < m_Count; i++) {
		GetItem(i)->Initialise();
	}
}

// The boulder's name buffer is read through an accessor too (fx35): more candidate sites after the pools move the
// pools' nested inline shares (I7).

// The voice is passed by reference: the virtual call then goes through a copy of the call result in ecx while
// the member store reads eax.
static inline void SetVoiceFlags(cSoundVoice* const& p_voice, int p_value)
{
	p_voice->SetFlags(p_value);
}

// FUNCTION: LEGORACERS2 0x473250
void cExplosionManager::Initialise()
{
	int i;
	char path[0x80];
	sFxPool* pool;

	RockMapped = 0;
	if (pElements == 0) {
		static sInitGeneralMobile ExplosionObjectGM(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Explosion Object"), &String24("")),
			sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 2.0f, 0.8f, 0),
				1000.0f, MatDiag(1.0f, 1.0f, 1.0f)),
			"game data\\common\\effects\\explosions\\models\\rock.md2", 0, 0, 0);

		NumElements = 0;
		// MaxElements is the sum of the pool sizes, one statement per pool (PS2: seven stores to +0x4; fx41).
		MaxElements = 0x20;
		MaxElements += 8;
		MaxElements += 8;
		MaxElements += 0x10;
		MaxElements += 0x20;
		MaxElements += 1;
		MaxElements += 8;
		pElements = new sFxActive[MaxElements];

		pool = &ExplosionFireballs;
		pool->Init(new cExplosionFireball[0x20], sizeof(cExplosionFireball), 0x20);

		ExplosionHotFragments.Init(new cExplosionHotFragments[8], sizeof(cExplosionHotFragments), 8);

		pool = &ExplosionBlastRings;
		pool->Init(new cExplosionBlastRing[8], sizeof(cExplosionBlastRing), 8);

		ExplosionCampFires.Init(new cExplosionCampFire[0x10], sizeof(cExplosionCampFire), 0x10);

		ExplosionSmokingDebris.Init(new cExplosionSmokingDebris[0x20], sizeof(cExplosionSmokingDebris), 0x20);

		// One flash, new[1] as on PS2 (with SD called, the flash ctor gets the original cut: inline, base called).
		ExplosionScreenFlash.Init(new cExplosionScreenFlash[1], sizeof(cExplosionScreenFlash), 1);

		ExplosionSparks.Init(new cExplosionSparks[8], sizeof(cExplosionSparks), 8);

		// cRenderer::Instance()->LoadTexture (same accessor as Shutdown's UnloadTexture calls).
		FireballTexture = cRenderer::Instance()->LoadTexture("game data\\common\\textures\\explosion2\\combined.tga", tMapTypeBase, -1, 1, 1);
		FiretrailTexture = cRenderer::Instance()->LoadTexture("game data\\common\\effects\\common\\textures\\fireball\\combined.tga", tMapTypeBase, -1, 1, 1);
		HotFragmentsTexture = cRenderer::Instance()->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", tMapTypeBase, -1, 1, 1);

		for (i = 0; i < 0x10; i++) {
			sprintf(path, "game data\\common\\effects\\explosions\\textures\\ring%02d.tga", i + 1);
			BlastRingTextures[i] = cRenderer::Instance()->LoadTexture(path, tMapTypeBase, -1, 1, 1);
		}

		static String24 SoundName("Lava Fire");
		static sFileName SoundFileName("Game Data\\sounds\\common\\lavashot.vag");

		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		for (i = 0; i < 0x20; i++) {
			cExplosionSmokingDebris* item = (cExplosionSmokingDebris*) ExplosionSmokingDebris.GetItem(i);
			char* name = ExplosionObjectGM.ObjName.GetString();
			sprintf(name, "Explosion Boulder %d", i);
			// UNSURE-FORM: the locals name, boulder, client and rock give this function the size that keeps the pools'
			// inline accessors as in the original; which locals the original had is not visible in the bytes.
			cBoulderObject* boulder = new cBoulderObject(8, &ExplosionObjectGM);
			item->m_pHost = boulder;
			item->GetHost()->InitialiseObject();
			item->GetHost()->GetControl().SetNoAutoDelete(1);
			item->ToggleDebrisObject(0);

			sInitSoundEffect sound(SoundName, SoundFileName, ExplosionObjectGM.ObjName);
			sm->SfxAddSound(&sound, item->GetHost(), 0);
			item->m_pSound = sm->SfxGetSound(item->GetHost(), &SoundName);
			SetVoiceFlags(item->m_pSound, 0x180);
			item->m_pSound->SetObjectDistances(150.0f, 250.0f);
		}

		cExplosionSmokingDebris* first = (cExplosionSmokingDebris*) ExplosionSmokingDebris.GetItem(0);
		cBoulderObject* rock = (cBoulderObject*) first->GetHost();
		pRockModel = rock->pRenderObject->pModel;
	}
	else {
		// Already built: shut every client down again and clear the active list.
		ReinitialiseElements(0x20, &ExplosionFireballs);
		ReinitialiseElements(8, &ExplosionHotFragments);
		ReinitialiseElements(8, &ExplosionBlastRings);
		ReinitialiseElements(0x10, &ExplosionCampFires);
		ReinitialiseElements(0x20, &ExplosionSmokingDebris);
		ReinitialiseElements(1, &ExplosionScreenFlash);
		ReinitialiseElements(8, &ExplosionSparks);

		sFxActive* cur = pElements;
		sFxActive* end = cur + NumElements;
		if (cur < end) {
			sFxActive* last = end - 1;
			do {
				// The pool is read before the item store, as in Update.
				pool = cur->m_pPool;
				cExplosionRenderer* client = cur->m_pItem;
				client->SetInUse(0);
				pool->m_Used--;
				if (cur < end - 1) {
					*cur = *last;
				}
				NumElements--;
				end--;
				last--;
			} while (cur < end);
		}
	}
}

// (0x473ab0 cBoulderObject::cBoulderObject, cExplosionRenderer::cExplosionRenderer 0x473aa0, cExplosionBlastRing::cExplosionBlastRing 0x473b80 and cExplosionSmokingDebris's 0x473be0 are
// inline constructors the compiler emits here: see Explosion Effects.h.)

// FUNCTION: LEGORACERS2 0x473bf0
int cExplosionManager::Update()
{
	sFxActive* cur = pElements;
	sFxActive* end = cur + NumElements;
	if (cur < end) {
		sFxActive* last = end - 1;
		do {
			if (cur->m_pItem->Update() == 0) {
				sFxPool* pool = cur->m_pPool;
				cur->m_pItem->SetInUse(0);
				pool->m_Used--;
				if (cur < end - 1) {
					*cur = *last;
				}
				NumElements--;
				end--;
				last--;
			} else {
				cur++;
			}
		} while (cur < end);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x473c60
void cExplosionManager::Render()
{
	sFxActive* cur = pElements;
	sFxActive* end = cur + NumElements;
	for (; cur < end; cur++) {
		cur->m_pItem->Render();
	}
}

// FUNCTION: LEGORACERS2 0x473c80
void cExplosionManager::Shutdown()
{
	int i;
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	for (i = 0x1f; i >= 0; i--) {
		cExplosionSmokingDebris* item = (cExplosionSmokingDebris*) ExplosionSmokingDebris.GetItem(i);
		sm->SfxRemoveSound(item->m_pSound);
		item->m_pHost->pRenderObject->pModel = pRockModel;
		item->m_pHost->ShutDownObject();
		if (item->m_pHost) {
			delete item->m_pHost;
		}
		item->m_pHost = 0;
	}

	for (i = 0xf; i >= 0; i--) {
		cRenderer::Instance()->UnloadTexture(BlastRingTextures[i], 1);
	}
	cRenderer::Instance()->UnloadTexture(HotFragmentsTexture, 1);
	cRenderer::Instance()->UnloadTexture(FiretrailTexture, 1);
	cRenderer::Instance()->UnloadTexture(FireballTexture, 1);

	ExplosionSparks.Shutdown();
	ExplosionScreenFlash.Shutdown();
	ExplosionSmokingDebris.Shutdown();
	ExplosionCampFires.Shutdown();
	ExplosionBlastRings.Shutdown();
	ExplosionHotFragments.Shutdown();
	ExplosionFireballs.Shutdown();

	if (pElements != 0) {
		operator delete(pElements);
		pElements = 0;
	}
	RockMapped = 0;
}

// Inline: the spawner's shut-down 0x473c80 expands it for six pools and calls this out-of-line copy for the
// seventh (inline budget, rules I1/I2).
// FUNCTION: LEGORACERS2 0x473ec0
inline void sFxPool::Shutdown()
{
	if (m_pData != 0) {
		for (int i = m_Count - 1; i >= 0; i--) {
			GetItem(i)->Shutdown();
		}
		operator delete(m_pData);
		m_pData = 0;
	}
}

// Take the first free item of a pool and mark it used, or 0.
static inline cExplosionRenderer* TakeFree(sFxPool* p_pool)
{
	int count = p_pool->m_Count;
	cExplosionRenderer* item = (cExplosionRenderer*) p_pool->m_pData;
	if (p_pool->m_Used == count) {
		return 0;
	}
	for (int i = 0; i < count; i++) {
		if (item->InUse == 0) {
			item->InUse = 1;
			return item;
		}
		item = (cExplosionRenderer*) ((char*) item + p_pool->m_Stride);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x473f00
cExplosionRenderer* cExplosionManager::GetElement(sFxPool* p_pool)
{
	if (NumElements == MaxElements) {
		return 0;
	}

	cExplosionRenderer* item = TakeFree(p_pool);
	if (item != 0) {
		pElements[NumElements].m_pPool = p_pool;
		pElements[NumElements].m_pItem = item;
		NumElements++;
	}
	return item;
}

// FUNCTION: LEGORACERS2 0x473f80
void cExplosionManager::InitiateFireball(const Vector& p_pos, float p_scale)
{
	cExplosionFireball* flip = (cExplosionFireball*) GetElement(&ExplosionFireballs);
	if (flip != 0) {
		flip->Initiate(p_pos, 80.0f, 0x10, FireballTexture);
	}
}

// FUNCTION: LEGORACERS2 0x473fb0
void cExplosionManager::InitiateHotFragments(const Vector& p_pos, float p_a, float p_b, int p_c, cBGRA p_colour, float p_d)
{
	cExplosionHotFragments* burst = (cExplosionHotFragments*) GetElement(&ExplosionHotFragments);
	if (burst != 0) {
		burst->Initiate(p_pos, p_a * 0.15f, (float) (int) cAtomPhysics::PhysicsFPS * p_b, HotFragmentsTexture, p_c, p_colour, p_d);
	}
}

// FUNCTION: LEGORACERS2 0x474010
void cExplosionManager::InitiateBlastRing(const Vector& p_pos, float p_a, float p_b, float p_c, float p_d, cBGRA p_colour1, cBGRA p_colour2, const Vector* p_e)
{
	cExplosionBlastRing* trail = (cExplosionBlastRing*) GetElement(&ExplosionBlastRings);
	if (trail != 0) {
		trail->Initiate(p_pos, p_a * 50.0f, p_b, (float) (int) cAtomPhysics::PhysicsFPS * p_c, p_d, 60.0f, 0x10, BlastRingTextures, p_colour1, p_colour2, (Vector*) p_e);
	}
}

// FUNCTION: LEGORACERS2 0x474070
void cExplosionManager::InitiateSmokingDebris(const Vector& p_pos, float p_a, int p_count, cModel* p_model)
{
	if (p_model == 0) {
		p_model = pRockModel;
	}

	if (cRandom::GetRandomWrapper()->m_CriticalEnabled != 0) {
		if (RockMapped == 0) {
			cTerrain2* terrain = gpRaceData->m_pBaseTerrain;
			RockMapped = 1;
			if (terrain != 0) {
				int id = terrain->m_RockTextureId;
				if (id != -1) {
					pRockModel->ReplaceTexture(-1, id);
				}
			}
		}

		if (p_count > 0) {
			sFxPool* pool = &ExplosionSmokingDebris;
			int n = p_count;
			do {
				cExplosionSmokingDebris* item = (cExplosionSmokingDebris*) GetElement(pool);
				if (item != 0) {
					item->Initiate(p_pos, p_model, 0.0f, 1, HotFragmentsTexture, 20.0f, 1.0f);
				}
				n--;
			} while (n != 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x474120
void cExplosionManager::InitiateScreenFlash(cBGRA p_colour, const Vector* p_pos, float p_speed, float p_range)
{
	sFxPool* pool = &ExplosionScreenFlash;
	cExplosionScreenFlash* sprite = (cExplosionScreenFlash*) GetElement(pool);
	if (sprite == 0) {
		sprite = (cExplosionScreenFlash*) (pool->m_Count <= 0 ? 0 : pool->m_pData);
	}
	sprite->Initiate(p_colour, 1.0f, 1.0f / ((float) (int) cAtomPhysics::PhysicsFPS * p_speed), p_pos, p_range);
}

// FUNCTION: LEGORACERS2 0x474170
void cExplosionManager::InitiateVolanicBoulder(const Vector& p_pos, float p_a, float p_b, cModel* p_model)
{
	if (cRandom::GetRandomWrapper()->m_CriticalEnabled != 0) {
		cModel* model = p_model;
		if (model == 0) {
			model = pRockModel;
		}

		cExplosionSmokingDebris* item = (cExplosionSmokingDebris*) GetElement(&ExplosionSmokingDebris);
		if (item != 0) {
			item->Initiate(p_pos, model, 100.0f, 8, FiretrailTexture, p_a, p_b);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4741d0
void cExplosionManager::Initiate(const Vector& p_pos, float p_scale, int p_type)
{
	unsigned char type = p_type;
	if (type & 1) {
		InitiateFireball(p_pos, p_scale);
	}
	if (type & 2) {
		InitiateHotFragments(p_pos, p_scale, 3.0f, 1000, 0xffff00, 1.0f);
	}
	if (type & 4) {
		InitiateBlastRing(p_pos, p_scale, 15.0f, 2.0f, 0.0f, 0, 0, 0);
	}
	if (type & 0x10) {
		InitiateSmokingDebris(p_pos, p_scale, 5, 0);
	}
	if (type & 0x20) {
		InitiateScreenFlash(cBGRA(0xffff8000), 0, 1.0f, 1.0f);
	}
}
// (0x474280, the out-of-line copy of the inline cBGRA(int) the calls above convert 0xffff00 / 0 with, follows here:
// BGRA.h.)

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cExplosionManager::AddToList is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cExplosionManager::AddToList(sFxPool* p_list)
{
	ForceGameObjectLinking();
}
