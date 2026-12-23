#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Lego Car Bricks.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Description Init.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS
#include "Engine/Render/Camera.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Effects/Sparkles.h"
#include "Game Code/Game Objects/cFlare.h"

#include "Game Code/Effects/Dust Puffs.h"
#include "Engine/Physics/Physical Surface Properties.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/AI/Berg AI.h"
#include "Engine/Core/Debug Handling.h"

// match-only GUARD-PAD (rules D35, D37): 49 unused class-static declarations move the unit's size and 1 of 3 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22, s_pad23, s_pad24, s_pad25, s_pad26, s_pad27, s_pad28, s_pad29,
		s_pad30, s_pad31, s_pad32, s_pad33, s_pad34, s_pad35, s_pad36, s_pad37, s_pad38, s_pad39,
		s_pad40, s_pad41, s_pad42, s_pad43, s_pad44, s_pad45, s_pad46, s_pad47, s_pad48;
};


// The bricks that fly off a damaged car. Static initialisers: 2 pi (0x43e9f0/0x43ea00, maths.h), the statics of
// Game Statics.h (0x43ea10 - 0x43ea70) and gDetachedBricksManager (0x43ea90/0x43eaa0).

// GLOBAL: LEGORACERS2 0x531458
const float cDetachedBricksManager::m_SleepTime = 5.0f;
// GLOBAL: LEGORACERS2 0x53145c
const float cDetachedBricksManager::m_FadeTime = 7.0f;
// 1/3, 8000.0, 1.3 and 360.0 must be literals, not named constants (operand load order and literal sharing).


// GLOBAL: LEGORACERS2 0x56d100
cDetachedBricksManager gDetachedBricksManager;

// Description every brick is built from (a static of cCarBrickManager::InitialiseObject).
// SIZE 0xf8
struct sInitLegoCarBrick : public sInitGeneralMobile {
	sInitLegoCarBrick(const sInitGeneralMobile& p_head, cCarBrickManager* p_owner) : sInitGeneralMobile(p_head), m_owner(p_owner), m_entry(0) {}

	cCarBrickManager* m_owner; // 0xf0
	sBrickCreationInfo* m_entry;  // 0xf4
};

// FUNCTION: LEGORACERS2 0x43eab0
cDetachedBricksManager::cDetachedBricksManager()
{
	Clear();
}

// FUNCTION: LEGORACERS2 0x43eac0
void cDetachedBricksManager::Clear()
{
	m_Head = 0;
	for (int i = 0; i < 16; i++) {
		m_Items[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x43eae0
void cDetachedBricksManager::AddBrick(cLegoCarBrick* p_brick)
{
	cLegoCarBrick* old = m_Items[m_Head];
	if (old) {
		old->m_State |= 0x10;
	}
	m_Items[m_Head] = p_brick;
	m_Head = (m_Head + 1) & 0xf;
}

// FUNCTION: LEGORACERS2 0x43eb10
void cDetachedBricksManager::RemoveBrick(cLegoCarBrick* p_brick)
{
	// The slot is never advanced: only the oldest entry is checked.
	int i = 0;
	cLegoCarBrick** slot = &m_Items[m_Head];
	while (i < 16) {
		if (*slot == p_brick) {
			*slot = 0;
			return;
		}
		i++;
	}
}

// FUNCTION: LEGORACERS2 0x43eb40
cCarBrickManager::cCarBrickManager(sInitCarBrickManager* p_desc)
	: cObject(tGeneralP1, p_desc, 0), m_pCar(p_desc->m_pCar), m_pLayout(p_desc->m_pLayout), m_CarModel(0), m_ShellModel(0)
{
}

// FUNCTION: LEGORACERS2 0x43eb90
void cCarBrickManager::InitialiseObject()
{
	gDetachedBricksManager.Clear();

	static sInitLegoCarBrick DefaultBrick(
		sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("LegoBrick"), &String24("")), sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 1.5f, 0.8f, 0), 10.0f, MatDiag(0.1f, 0.1f, 0.1f)), "game data\\objects\\bricks\\square\\1X1 black.MD2"),
		this);
	static int BrickID = 0; // bricks made so far, for the "LegoBrick%d" names (0x56d2e8; PS2 local BrickID)

	if (!GetControl().GetMemAlloced()) {
		m_numBricks = 0;
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		m_ppBricks = (cLegoCarBrick**) mm->GetMemory(m_pLayout->ActiveBricks * sizeof(cLegoCarBrick*), /* PORT */ "array of GM ptrs for carbricks");
		cLegoCarBrick** bricks = m_ppBricks;
		cLegoUniqueBlocks* unique = gTheGameManager.pUniqueBlocksManager;
		int count = m_pLayout->ActiveBricks;
		if (count > 0) {
			for (int n = 0; n < count; n++, bricks++) {
				sBrickCreationInfo* entry = &m_pLayout->BrickData[n];
				if (entry == m_pLayout->GetLastBrick()) {
					// the car body: show the shell model on the car and give it a shadow
					cModel* model = unique->GetUniqueModel(entry->UniqueID, 0);
					tBrickType category;
					sFileName* name = unique->GetName(entry->UniqueID, category);
					cRenderObject* inst = m_pCar->pRenderObject;
					int length = strlen(name->Name);
					char* shadow = 0;
					m_CarModel = (intptr_t) inst->pModel; // PORT
					inst->pModel = model;
					int index;
					for (index = length; index >= 0; index--) {
						if (name->Name[index] == '\\') {
							break;
						}
					}
					if ((unsigned int) (length - index) < 0x20) {
						char base[0x20];
						strcpy(base, name->Name + index + 1);
						StrToLower(base); // PORT: strlwr
						// The chassis shells that get the fly shadow.
						static const char* HoverChassis[] = {"lom_hover chassis.md2", "lom_hover2 chassis.md2",
															 "lom_hover3 chassis.md2", "arctic surfer.md2"};
						static int NumHoverChassis = sizeof(HoverChassis) / sizeof(HoverChassis[0]);
						int i;
						for (i = 0; i < NumHoverChassis; i++) {
							if (strcmp(base, HoverChassis[i]) == 0) {
								break;
							}
						}
						if (i < NumHoverChassis) {
							shadow = "game data\\common\\effects\\shadow\\fly_shadow.tga";
						}
					}
					inst->SetShadowable(1, shadow, 1);

					{
						// UNSURE-SCOPE: the corners live in a block opened after the model pointer is read.
						Vector lo;
						Vector hi;
						model->pBoundingBox->GetExtents(lo, hi);
						float width = hi.x - lo.x;
						float depth = hi.z - lo.z;
						if (width < 2.0f) {
							width = 2.0f;
						}
						else if (width > 5.0f) {
							width = 5.0f;
						}
						if (depth < 2.0f) {
							depth = 2.0f;
						}
						else if (depth > 5.0f) {
							depth = 5.0f;
						}
						model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 2.0f - (width - 2.0f) * (1.0f / 3.0f), // PORT: times the reciprocal, as VC6 compiled the division
													  1.5f - 0.5f * ((depth - 2.0f) * (1.0f / 3.0f))); // PORT: times the reciprocal, as VC6 compiled the division
					}
				}
				else {
					char name[0x18]; // must be 24 bytes: it shares a temporary's stack slot
					DefaultBrick.m_entry = entry;
					DefaultBrick.m_owner = this;
					sprintf(name, "LegoBrick%d", BrickID++);
					strcpy(DefaultBrick.ObjName.Name, name);
					cLegoCarBrick* brick = new cLegoCarBrick(DefaultBrick);
					*bricks = brick;
					brick->GetControl().SetNoAutoDelete(1);
					int brickId = entry->UniqueID;
					cModel* model = unique->GetUniqueModel(brickId, 0);
					brick->pRenderObject->pModel = model;
					if (gpRenderer->UsesShadowVolumes() == 1) {
						model->SetShadowable(1, 0, 1);
					}
					brick->ManageTextureAnimation(1, m_pCar);
					m_numBricks++;
				}
			}
		}
		m_pCar->m_pShellManager = new cCarShellManager;
		m_pCar->m_pShellManager->InitialiseObject(m_pCar);
	}

	cObject::InitialiseObject();
	m_numBricksOnCar = 0;
	int count = m_pLayout->ActiveBricks;
	cLegoCarBrick** bricks = m_ppBricks;
	for (int i = 0; i < count; i++, bricks++) {
		if (&m_pLayout->BrickData[i] != m_pLayout->GetLastBrick()) {
			cLegoCarBrick* b = *bricks;
			b->InitialiseObject();
			b->m_State = 0;
			AttatchBrickToCar(i, 0.0f);
		}
	}
	m_numBricksReturning = 0;

	// match-only DEAD-DEBUG-PAD (RECONSTRUCTED): stands in for a compiled-out car-brick setup validation and
	// table dump (also reproducible with a Visualization Objects.h brick-slot draw; exact body is not recoverable from the
	// bytes). Shifts first optimizer temp id +4 pools (0x220 -> 0x2a0, user 3 / k3 14 / fixed 4, k3 high-water
	// 470) so Loop 1 stays [n*20 + layout] (t#3fe > t#2c9) while Loop 2 wraps past 0x400 to [layout + i*20]
	// (t#40e < t#2c9). Its inline sites (the control-flag getters) also give GetExtents above a nested share of
	// 103 (needs <= 113: n >= 24 sites from GetExtents on), so Vector::Min / Max stay calls.
	if (0) {
		MyPrintf("CarBricks: active=%d ver=%d chassis=%d num=%d onCar=%d alloc=%d autodel=%d",
			m_pLayout->ActiveBricks, m_pLayout->VersionNumber, m_pLayout->ChassisIndex, m_numBricks, m_numBricksOnCar,
			GetControl().GetMemAlloced(), GetControl().GetNoAutoDelete());
		for (int k = 0; k < m_pLayout->ActiveBricks; k++) {
			sBrickCreationInfo* info = &m_pLayout->BrickData[k];
			if (info->UniqueRotation < 0 || info->UniqueRotation >= 4) {
				MyPrintf("  brick[%d]: invalid rotation %d", k, info->UniqueRotation);
			}
			if (info == m_pLayout->GetLastBrick()) {
				MyPrintf("  body[%d]: id=%d rot=%d model=%p", k, info->UniqueID, info->UniqueRotation, (void*) m_CarModel);
			}
			else {
				cLegoCarBrick* br = m_ppBricks[k];
				if (!br) {
					MyPrintf("  brick[%d]: null brick pointer", k);
				}
				else {
					MyPrintf("  brick[%d]: id=%d rot=%d pos=(%f,%f,%f) state=%x",
						k, info->UniqueID, info->UniqueRotation, info->Position.x, info->Position.y, info->Position.z,
						br->m_State);
					MyPrintf("    control: init=%d physics=%d update=%d render=%d interp=%d autodel=%d alloc=%d ai=%d",
						br->GetControl().GetNeedsIniting(), br->GetControl().GetPhysicsSleep(),
						br->GetControl().GetUpdateSleep(), br->GetControl().GetRenderSleep(),
						br->GetControl().GetNoRenderInterp(), br->GetControl().GetNoAutoDelete(),
						br->GetControl().GetMemAlloced(), br->GetControl().GetAIData());
				}
			}
		}
	}
}

// 0x43f1c0 / 0x43f200 are the out-of-line copies of Vector::Min / Max used by InitialiseObject.

// 0x43f240 is the empty destructor registered for DefaultBrick of 0x43eb90 (compiler-generated).

// FUNCTION: LEGORACERS2 0x43f250
void cCarBrickManager::ShutDownObject()
{
	int count = m_pLayout->ActiveBricks;
	int last = count - 1;
	cLegoCarBrick** slots = m_ppBricks;
	int i;
	for (i = last; i >= 0; i--) {
		if (&m_pLayout->BrickData[i] != m_pLayout->GetLastBrick()) {
			cLegoCarBrick* brick = slots[i];
			cRenderObject* inst = brick->pRenderObject;
			cModel* model = inst->pModel;
			brick->ManageTextureAnimation(0, m_pCar);
			if (gpRenderer->UsesShadowVolumes() == 1) {
				model->SetShadowable(0, 0, 1);
			}
			cCollisionObject* handle = brick->cObject::pPhysicsObject->pCollObject;
			if (handle) {
				cCollisionSystem::Delete(handle);
			}
			inst->pModel = 0;
			brick->ShutDownObject();
		}
	}
	m_pCar->pRenderObject->pModel = 0;
	cObject::ShutDownObject();
	if (GetControl().GetMemAlloced()) {
		m_pCar->m_pShellManager->DeleteBricks();
		cCarShellManager* shell = m_pCar->m_pShellManager;
		if (shell) {
			delete shell;
		}
		m_pCar->m_pShellManager = 0;
		cLegoCarBrick** slot = &m_ppBricks[count - 1];
		cLegoUniqueBlocks* unique = gTheGameManager.pUniqueBlocksManager;
		if (last >= 0) {
			int offset = last * 0x14;
			int remaining = last + 1;
			do {
				sBrickCreationInfo* entry = (sBrickCreationInfo*) ((char*) m_pLayout->BrickData + offset);
				if (entry == m_pLayout->GetLastBrick()) {
					unsigned int brickId = entry->UniqueID;
					cModel* model = unique->GetUniqueModel(brickId, 0);
					model->SetShadowable(0, 0, 1);
					m_pCar->pRenderObject->pModel = (cModel*) m_CarModel;
				}
				else {
					unique->GetUniqueModel(entry->UniqueID, 0);
					if (*slot) {
						delete *slot;
					}
				}
				offset -= 0x14;
				slot--;
				remaining--;
			} while (remaining != 0);
		}
		cMemorySystem* mem = cMemorySystem::GetMemorySys();
		mem->FreeMemory(m_ppBricks);
	}
}

// FUNCTION: LEGORACERS2 0x43f430
int cCarBrickManager::UpdateObject(float p_time)
{
	int count = m_numBricks;
	cLegoCarBrick** slot = m_ppBricks;
	if (count > 0) {
		int n = count;
		do {
			cLegoCarBrick* brick = *slot;
			if ((brick->m_State & 2) != 0) {
				brick->m_ReturnTime -= p_time;
				if (brick->m_ReturnTime < 0.0f) {
					brick->m_State = (brick->m_State & ~2) | 1;
					m_pCar->PutWheelsBackOn();
				}
			}
			slot++;
			n--;
		} while (n != 0);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x43f4a0
void cCarBrickManager::DetatchAllBricks(float p_a)
{
	for (int i = 0; i < m_numBricks; i++) {
		cLegoCarBrick* brick = m_ppBricks[i];
		if (!(brick->m_State & 4) && !(brick->m_State & 8)) { // neither loose nor done
			DetatchBrickFromCar(i, p_a);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43f4e0
int cCarBrickManager::DetatchNextBrick(float p_a)
{
	int next = PlusBrickWalker::Count ? PlusBrickWalker::NextOff(m_pCar) : -1; // PLUS
	if (next >= 0) {
		DetatchBrickFromCar(next, p_a);
		return 1;
	}
	for (int i = 0; i < m_numBricks; i++) {
		if (((m_ppBricks[i]->m_State) & 1) != 0) {
			DetatchBrickFromCar(i, p_a);
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x43f520
int cCarBrickManager::AttatchNextBrick(float p_a)
{
	int next = PlusBrickWalker::Count ? PlusBrickWalker::NextOn(m_pCar) : -1; // PLUS
	if (next >= 0) {
		AttatchBrickToCar(next, p_a);
		return 1;
	}
	for (int i = m_numBricks; i > 0; i--) {
		if ((m_ppBricks[i - 1]->m_State & 4) != 0) {
			AttatchBrickToCar(i - 1, p_a);
			return 1;
		}
	}
	return 0;
}

// m_state updates. They go through a reference parameter so the store stays ahead of the following loads.
static inline void SetBrickLoose(unsigned int& p_state)
{
	p_state = (p_state & ~1) | 4;
}

static inline void ClearBrickDone(unsigned int& p_state)
{
	p_state = p_state & ~8;
}

// FUNCTION: LEGORACERS2 0x43f560
void cCarBrickManager::DetatchBrickFromCar(int p_index, float p_unused)
{
	cLegoCar* car = m_pCar;
	car->PlayDetatchBrickSound();
	cLegoCarBrick* brick = m_ppBricks[p_index];
	brick->m_State = (brick->m_State & ~1) | 4;
	brick->m_LooseTime = 0.0f;
	cCollisionSystem::EnableCollisions(brick->GetCollisionObject());
	cLegoRacer* p = m_pCar->m_pRacer;
	int t = p->m_PhysicsGroup;
	brick->PhysicsGroup = t + 2;
	Vector v;
	float rx = cRandom::GetRandomWrapper()->GetCriticalRandFloat();
	v.x = rx - 0.5f;
	v.y = cRandom::GetRandomWrapper()->GetCriticalRandFloat();
	v.z = cRandom::GetRandomWrapper()->GetCriticalRandFloat();
	brick->m_OverrideVelocity = m_pCar->GetVel();
	v.z -= 0.5f;
	v *= 8000.0f;
	brick->m_OverrideForce = v;
	brick->m_OverrideFlags |= 3;
	m_pCar->m_pShellManager->DetachBrick(p_index);
	gDetachedBricksManager.AddBrick(brick);
	m_numBricksOnCar--;
}

// FUNCTION: LEGORACERS2 0x43f710
void cCarBrickManager::AttatchBrickToCar(int p_index, float p_time)
{
	cLegoCarBrick* brick = m_ppBricks[p_index];
	gDetachedBricksManager.RemoveBrick(brick);
	cCollisionSystem::DisableCollisions((cCollisionObject*) brick->GetCollisionObject());
	brick->PhysicsGroup = m_pCar->m_pRacer->m_PhysicsGroup;
	ClearBrickDone(brick->m_State);
	brick->GetControl().SetPhysicsSleep(0);
	brick->GetControl().SetRenderSleep(0);
	brick->GetControl().SetUpdateSleep(0);
	brick->ClearOverrides();
	brick->m_State &= ~4;
	unsigned int state = brick->m_State;
	if (p_time == 0.0f) {
		brick->m_State = state | 1;
	}
	else {
		brick->m_OverrideForce = Vector(0.0f, 0.0f, 0.0f);
		brick->m_OverrideVelocity = Vector(0.0f, 0.0f, 0.0f);
		brick->m_OverrideFlags |= 3;
		brick->m_State = state | 2;
		brick->m_ReturnTime = p_time;
	}
	m_pCar->m_pShellManager->AttachBrick(p_index, brick);
	m_numBricksOnCar++;
}

// FUNCTION: LEGORACERS2 0x43f870
cLegoCarBrick::cLegoCarBrick(sInitLegoCarBrick& p_desc)
	: cGeneralMobileFadable(11, &p_desc), m_pManager(p_desc.m_owner), m_pInitPosition(p_desc.m_entry)
{
	m_OverrideFlags = 0;
	m_ReturnState = 0;
}

// 0x43f910 cLegoCarBrick::GetObjectSize is in-class (header).

// FUNCTION: LEGORACERS2 0x43f920
void cLegoCarBrick::InitialiseObject()
{
	cGeneralMobile::InitialiseObject();
	GetControl().SetAIData(tAIDataIgnored);
	if (!GetControl().GetMemAlloced()) {
		if (m_pManager->m_pCar->m_pRacer->CanHaveShield() == 1) {
			gTheGameManager.AddToShieldAnimator(pRenderObject, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43f970
void cLegoCarBrick::ShutDownObject()
{
	if (m_pManager->m_pCar->m_pRacer->CanHaveShield() == 1) {
		gTheGameManager.RemoveFromShieldAnimator(pRenderObject);
	}
	cGeneralMobile::ShutDownObject();
}

// match-only GUARD-PAD (rules D35, D37): 2 unused class-static declarations; they give the next once-guard its number.
// The original has 2 more counted declarations between these two guards. What they are is unknown: probably
// class statics, anonymous unions or const references bound to temporaries (rules D35).
struct sGuardPadUpdate {
	static int s_pad00, s_pad01;
};

// FUNCTION: LEGORACERS2 0x43f9b0
int cLegoCarBrick::UpdateObject(float p_time)
{
	float t;
	unsigned int state = m_State;
	if ((state & 4) != 0) {
		// loose: it fades in and out of the world
		m_LooseTime = p_time + m_LooseTime;
		int fading = (state >> 4) & 1;
		if (m_LooseTime < cDetachedBricksManager::m_SleepTime && !fading) {
			goto check;
		}
		else if (m_LooseTime < cDetachedBricksManager::m_SleepTime && fading) {
			m_LooseTime = cDetachedBricksManager::m_SleepTime;
		}
		cCollisionSystem::DisableCollisions((cCollisionObject*) GetCollisionObject());
		{
			t = (m_LooseTime - cDetachedBricksManager::m_SleepTime) / (cDetachedBricksManager::m_FadeTime - cDetachedBricksManager::m_SleepTime);
			SetFading(0);
			m_FadeValue = t;
		}
		GetControl().SetPhysicsSleep(1);
	check:
		state = m_State;
		int done = (state >> 3) & 1;
		if (m_LooseTime >= cDetachedBricksManager::m_FadeTime) {
			done = 1;
		}
		if (done) {
			m_State = (state & 0xffffffef) | 8;
			GetControl().SetPhysicsSleep(1);
			GetControl().SetRenderSleep(1);
			GetControl().SetUpdateSleep(1);
			SetFading(1);
			((cMobilePhysics*) cObject::pPhysicsObject)->DelayedWakeup = 0;
			cCollisionSystem::DisableCollisions((cCollisionObject*) GetCollisionObject());
		}
	}
	else {
		// on the car, or coming back to it
		if ((state & 8) != 0) {
			return 1;
		}
		static Quaternion BrickRots[4] = {
			Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			Quaternion(Vector(0.0f, 0.70711f, 0.0f), 0.70711f),
			Quaternion(Vector(0.0f, 1.0f, 0.0f), 0.0f),
			Quaternion(Vector(0.0f, 0.70711f, 0.0f), -0.70711f)
		};
		cLegoCar* car = m_pManager->m_pCar;
		cLegoRacer* params = car->m_pRacer;
		Vector base = *car->GetPosition();
		base += params->m_PositionOffset;
		Quaternion rot = *car->GetQuaternion();
		rot *= params->GetTilt();
		params = m_pManager->m_pCar->m_pRacer;
		if (m_State & 1) {
			if (params != 0) {
				m_FadeValue = params->GetFadeValue();
				if (params->CanHaveShield() == 1) {
					pRenderObject->SetForcedMaterial(params->m_ForcedMaterial);
					pRenderObject->SetForcedTexture(params->m_ForcedTexture);
					pRenderObject->SetOverrideType(1);
					if (params->m_ShieldDuration > 0.0f) {
						gTheGameManager.SetShieldAnimator(pRenderObject, params->GetShieldFade());
					}
				}
			}
		}
		else {
			m_FadeValue = 0;
			pRenderObject->SetForcedMaterial(-1);
			pRenderObject->TextureBlend.Effect = -1;
		}
		if (params != 0) {
			int follow = params->m_RenderInAllCameras;
			cCamera* camera = params->m_pRenderCamera;
			if (follow != 0) {
				m_RenderInAllCameras = 1;
			}
			else {
				m_pRenderCam = camera;
				m_RenderInAllCameras = 0;
			}
		}

		Vector pos = m_pInitPosition->Position;
		Matrix matrix;
		matrix = rot;
		pos *= matrix;
		pos.x = base.x + pos.x;
		pos.y = base.y + pos.y;
		pos.z = base.z + pos.z;
		if (m_pInitPosition->UniqueRotation != 0) {
			rot *= BrickRots[m_pInitPosition->UniqueRotation];
		}
		if (PlusBrickWalker::Count) {
			PlusBrickWalker::Place(this, pos, rot); // PLUS
		}
		if (m_State & 1) {
			SetPosition(pos);
			SetOrientation(rot);
			return 1;
		}

		// coming back: spiral in towards the place on the car
		t = m_ReturnTime;
		Vector offset;
		float rise = t * 1.5f;
		offset.y = rise;
		float angle = (g_pi * 0.0055555557f) * (t * 360.0f);
		offset.x = (cosf(angle) * 1.3f) * t; // PORT: the cosine not rounded, as in the original (0x43fea5)
		offset.z = (sinf(angle) * 1.3f) * t;
		float half = angle * t * 0.5f;
		Quaternion spin;
		spin.V = Vector(0.0f, F32(sinf(half)), 0.0f); // PORT: rounded, as in the original
		spin.R = F32(cosf(half));
		float px = pos.x;
		float py = pos.y;
		float pz = pos.z;
		pos.x = px + offset.x;
		pos.y = py + offset.y;
		pos.z = pz + offset.z;
		spin *= rot;
		rot = spin;
		SetPosition(pos);
		SetOrientation(rot);
		gTheGameManager.pEffectsManager->m_pFXSparkles->StartSparkle(pos);
	}
	return 1;
}

// 0x43ffb0 is the empty destructor registered for BrickRots of 0x43f9b0 (compiler-generated).

// FUNCTION: LEGORACERS2 0x43ffc0
int cLegoCarBrick::PreparePhysics()
{
	if (m_State & 4) {
		return cGeneralMobile::PreparePhysics();
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x43ffe0
void cLegoCarBrick::ClearOverrides()
{
	m_OverrideForce = Vector(0.0f, 0.0f, 0.0f);
	m_OverrideVelocity = Vector(0.0f, 0.0f, 0.0f);
	m_OverrideFlags = 0;
}

// FUNCTION: LEGORACERS2 0x440060
Vector* cLegoCarBrick::GetInitPosition() const
{
	return &m_pInitPosition->Position;
}

// match-only GUARD-PAD (rules D35, D37): 2 unused class-static declarations; they give the next once-guard its number.
// The original has 2 more counted declarations between these two guards. What they are is unknown: probably
// class statics, anonymous unions or const references bound to temporaries (rules D35).
struct sGuardPadOrientation {
	static int s_pad00, s_pad01;
};

// FUNCTION: LEGORACERS2 0x440070
Quaternion& cLegoCarBrick::GetInitOrientation() const
{
	static const Quaternion R[4] = { // PS2 name; const there (.rodata R$2640)
		Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		Quaternion(Vector(0.0f, 0.70711f, 0.0f), 0.70711f),
		Quaternion(Vector(0.0f, 1.0f, 0.0f), 0.0f),
		Quaternion(Vector(0.0f, 0.70711f, 0.0f), -0.70711f)
	};
	int index = m_pInitPosition->UniqueRotation;
	if (index < 0 || index >= 4) {
		return (Quaternion&) R[0];
	}
	return (Quaternion&) R[index];
}

// 0x4401d0 is the empty destructor registered for R of 0x440070 (compiler-generated).

// FUNCTION: LEGORACERS2 0x4401e0
int cLegoCarBrick::UpdatePhysics()
{
	if ((m_State & 4) == 0) {
		return 0;
	}
	if (m_OverrideFlags != 0) {
		if (m_OverrideFlags & 1) {
			Vector& dst = F; // UNSURE-REF: reference local reproduces original order; author intent unverified
			Vector& src = m_OverrideForce; // UNSURE-REF: reference local reproduces original order; author intent unverified
			dst = src;
		}
		if (m_OverrideFlags & 2) {
			Vector& src = m_OverrideVelocity; // UNSURE-REF: reference local reproduces original order; author intent unverified
			Vector& dst = Vel; // UNSURE-REF: reference local reproduces original order; author intent unverified
			Vector v = src;
			dst = v;
			v *= Mass;
			P = v;
		}
		m_OverrideFlags = 0;
	}
	return cGeneralMobile::UpdatePhysics();
}

// FUNCTION: LEGORACERS2 0x4402b0
void cLegoCarBrick::CollisionEffectCallBack(cCollisionInfo* p_contact)
{
	sMiniFigContact* contact = (sMiniFigContact*) p_contact;
	cMobilePhysics* mine = contact->m_pMobileA;
	cMobilePhysics* other = contact->m_pMobileB;
	Vector point = contact->m_RelPos;
	Vector* pos = mine->GetPosition();
	point.x = point.x + pos->x;
	point.y = point.y + pos->y;
	point.z = point.z + pos->z;
	if (contact->m_pMobileB == (cMobilePhysics*) cObject::pPhysicsObject) {
		other = contact->m_pMobileA;
	}
	sPhysicalSurfaceProps params;
	other->GetSurfacePropsAtPos(params, point, 1.0f);
	// PORT: the original calls the out-of-line GetLength (0x4403a0), which sums x, y, z
	gpLegoCollisionEffects->SpawnSparks(&point, sqrtf(contact->m_Impact.DotXYZ(contact->m_Impact)), params.m_Colour, params.m_EffectScale);
}

// FUNCTION: LEGORACERS2 0x4403d0
cBGRA::cBGRA(const cRGBA& p_colour)
{
	Red = p_colour.Red;
	Green = p_colour.Green;
	Blue = p_colour.Blue;
	Alpha = p_colour.Alpha;
}

// FUNCTION: LEGORACERS2 0x4403f0
void cLegoCollisionEffects::SpawnSparks(const Vector* p_pos, float p_strength, cBGRA p_colour, float p_scale)
{
	if (p_strength >= 10.0f) {
		if (p_strength > 30.0f) {
			p_strength = 30.0f;
		}
		cRandom* random = cRandom::GetRandomWrapper();
		cRandqfloat* rnd = &random->m_Float1;
		float minScale = 0.4f;
		float maxScale = 1.0f;
		p_strength = ((rnd->Next01()) * 0.8f + 0.6f) * ((p_strength - 10.0f) * (1.0f / 20.0f)); // PORT: times the reciprocal, as VC6 compiled the division
		p_strength = p_strength * (maxScale - minScale) + minScale;
		if (p_scale > 0.5f) {
			p_scale = 0.5f;
		}
		p_colour *= p_scale * 0.4f;
		Vector at = *p_pos;
		at.x += (cRandom::GetRandomWrapper()->m_Float1.Next01()) * 0.5f - 0.25f;
		at.z += (cRandom::GetRandomWrapper()->m_Float1.Next01()) * 0.5f - 0.25f;
		at.y = p_strength * 0.5f + at.y;
		gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(at, p_colour, p_strength, 0.0f);
	}
}

// FUNCTION: LEGORACERS2 0x4405d0
void cLegoCarBrick::ManageTextureAnimation(int p_flag, cLegoCar* p_car)
{
	p_car->ManageTextureAnimation(p_flag, pRenderObject);
}
