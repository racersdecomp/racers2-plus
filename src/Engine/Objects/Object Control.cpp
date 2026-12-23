#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Ensure Objects Linked.h"
#include "Engine/Core/Engine Linking.h"
#include "Engine/Windows/Platform Support.h"

#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Objects/Pause.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Game Code/Load World.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Core/Timing.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Core/Net Sim.h" // PLUS
#include "Engine/Core/Net Play.h" // PLUS
#include "Engine/Core/Random.h" // PLUS
#include "Engine/Render/Limits.h" // PLUS
#include "Engine/Render/Sub Frame.h" // PLUS

extern cRandom* g_pRandomMade; // Random.cpp
#ifdef LR2_ROLLBACK_TEST
#include "rollback_test.h"
#endif

// GLOBAL: LEGORACERS2 0x578b68
cObject* StaticObjList[0x20];

// GLOBAL: LEGORACERS2 0x5499ac
int cObjectList::StaticBuff = 1;

// GLOBAL: LEGORACERS2 0x5499b0
cObject** cObjectList::ppMainpObjectList = StaticObjList;

// GLOBAL: LEGORACERS2 0x5499b4
unsigned int cObjectList::MaxObjects = 0x20;

// GLOBAL: LEGORACERS2 0x5499b8
int cObject::ObjectsNeedOccluding = 1;

// GLOBAL: LEGORACERS2 0x578bf8
int cObjectList::NumOfWorldObjects = 0;

// GLOBAL: LEGORACERS2 0x578bfc
int cObjectList::NumCollidableObjects = 0;

// GLOBAL: LEGORACERS2 0x578c00
int cObjectList::NumPhysicalObjects = 0;

// GLOBAL: LEGORACERS2 0x578c04
cObject** cObjectList::ppMainpPhysicalList = 0;

// GLOBAL: LEGORACERS2 0x578c08
cObject** cObjectList::ppMainpCollidableList = 0;

// GLOBAL: LEGORACERS2 0x578c0c
int cObjectList::PhysicalAndCollidablesValid = 0;

// FUNCTION: LEGORACERS2 0x4a2dd0
cObjectList* cObjectList::GetpObjList()
{
	static cObjectList TheList;
	return &TheList;
}

// FUNCTION: LEGORACERS2 0x4a2e20
cObject::cObject(eObjType p_type, sInitCObject* p_desc, cAtomPhysics* p_physicsObject)
	: Type(p_type), Flags(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), SavedFlags(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), pParent(0), pDesc(0), pRenderObject(0), 
	  Radius(2147483648.0f), pPhysicsObject(p_physicsObject)
{
	if (p_desc) {
		pDesc = p_desc;
		p_desc->State.AdjustStateForGame();
		GetControl() = p_desc->State;
		Name = p_desc->ObjName;
		ParentName = p_desc->ParentName;
	}

	GetControl().SetNeedsIniting(1);

	cObjectList::GetpObjList()->AddObjectToList(this);
}

// FUNCTION: LEGORACERS2 0x4a2ed0
cObject::~cObject()
{
	if (cMemorySystem::GetMemorySys()->m_EngineShutDown == 0) {
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(0);
		if (sound) {
			sound->SfxRemoveAllFromObj(this);
		}
	}

	cObjectList::GetpObjList()->RemoveObjectFromList(this);
}

// FUNCTION: LEGORACERS2 0x4a2f10
void cObject::InitialiseObject()
{
	ObjectsNeedOccluding = 1;

	int first = 1;
	if (GetControl().GetMemAlloced() == 1) {
		GetControl() = SavedFlags;
		first = 0;
	}
	else {
		SavedFlags = GetControl();
	}

	if (pPhysicsObject) {
		pPhysicsObject->StoreOldPQ();
	}

	cModel* inner;
	if (pRenderObject && pPhysicsObject && (inner = pRenderObject->pModel) != 0) {
		if (first) {
			cCollisionObject* handle = cCollisionSystem::Add((cCollisionShell*) inner->pCollData, pPhysicsObject);
			pPhysicsObject->pCollObject = handle;
		}

		if (inner->pCollData) {
			cCollisionSystem::EnableCollisions(pPhysicsObject->GetCollisionObject());
			UpdateCollObjectPosition();
		}
	}

	pParent = 0;

	if (ParentName.Name[0]) {
		cObject* parent = cObject::GetcObject(ParentName, 1, 0);
		LinkToParent(parent, 0);
	}

	GetControl().MemAlloced = 1;
	GetControl().SetNeedsIniting(0);
}

// FUNCTION: LEGORACERS2 0x4a2fe0
void cObject::ShutDownObject()
{
	if (pRenderObject && pPhysicsObject && pRenderObject->pModel) {
		cCollisionObject* handle = pPhysicsObject->GetCollisionObject();
		if (handle) {
			cCollisionSystem::Delete(handle);
		}
	}
}

// STAND-IN, size fitted: PS2 cObjectControl::SetEditorSleepAll is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cObjectControl::SetEditorSleepAll(int p_sleep)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4a3010
void cObject::StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot)
{
	pRenderObject->SetPosition(p_pos);
	pRenderObject->SetOrientation(p_rot);
}

// FUNCTION: LEGORACERS2 0x4a3040
void cObject::LinkToParent(cObject* p_parent, int p_flag)
{
	if (pPhysicsObject && pPhysicsObject->IsMobile(0) && p_parent->pPhysicsObject) {
		((cMobilePhysics*) pPhysicsObject)->LinkToParentPhysics(p_parent->pPhysicsObject, p_flag);
	}

	pParent = p_parent;

	if (!p_flag) {
		YouveBeenLinked();
	}
}

// FUNCTION: LEGORACERS2 0x4a3090
void cObject::UnlinkFromParent(int p_flag)
{
	if (pPhysicsObject && pPhysicsObject->IsMobile(0) && pParent->pPhysicsObject) {
		((cMobilePhysics*) pPhysicsObject)->UnlinkFromParentPhysics(p_flag);
	}

	pParent = 0;

	if (!p_flag) {
		YouveBeenUnlinked();
	}
}

// Empty: ForceGameObjectLinking and ForceEngineObjectLinking call it on one object each (the PS2 build's calls name it).
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cObject::DontUnlinkMe()
{
}

// FUNCTION: LEGORACERS2 0x4a30e0
void cObject::LinkToOcclusion(cOcclusionDeterminer* p_a)
{
	if (pRenderObject && pRenderObject->pModel) {
		float tmp = pRenderObject->pModel->Radius;
		float radius = tmp;
		Radius = radius;
		((cOcclusionDeterminer*) p_a)->GetOcclusionLink(pRenderObject->Pos, radius, Occlusion);
	}
}

// FUNCTION: LEGORACERS2 0x4a3120
void cObject::SetFading(int p_a)
{
	if (pRenderObject) {
		pRenderObject->SetFading(p_a);
	}
}

// FUNCTION: LEGORACERS2 0x4a3140
unsigned int cObjectControl::GetEditorSleepAll()
{
	return EditorSleepAll;
}

// FUNCTION: LEGORACERS2 0x4a3150
void cObjectControl::AdjustStateForGame()
{
	if (!cApplication::GetApp()->IsEditor()) {
		EditorSleepAll = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4a3170
void cObjectList::ReallocList(int p_capacity)
{
	if (!StaticBuff) {
		if (!p_capacity) {
			return;
		}
	}
	else if (!p_capacity) {
		p_capacity = cApplication::GetApp()->GetMaxcObjects();
	}

	cObject** list = (cObject**) cMemorySystem::GetMemorySys()->GetMemory(p_capacity * sizeof(cObject*), "Main Object List");

	cObject** old = ppMainpObjectList;
	for (int i = 0; i < NumOfWorldObjects; i++) {
		list[i] = old[i];
	}

	if (!StaticBuff) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(ppMainpObjectList);
	}

	StaticBuff = 0;
	ppMainpObjectList = list;
	MaxObjects = p_capacity;

	if (ppMainpPhysicalList) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(ppMainpPhysicalList);
	}

	if (ppMainpCollidableList) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(ppMainpCollidableList);
	}

	ppMainpPhysicalList = (cObject**) cMemorySystem::GetMemorySys()->GetMemory(p_capacity * sizeof(cObject*), "Main physical List");
	ppMainpCollidableList =
		(cObject**) cMemorySystem::GetMemorySys()->GetMemory(p_capacity * sizeof(cObject*), "Main collidable List");
	PhysicalAndCollidablesValid = 0;
}

// FUNCTION: LEGORACERS2 0x4a3290
void cObjectList::AddObjectToList(const cObject* p_object)
{
	if (StaticBuff && cMemorySystem::GetMemorySys()->MemorySystemOK == 1) {
		ReallocList(0);
	}

	if (NumOfWorldObjects >= MaxObjects) {
		ReallocList(MaxObjects + 0x100); // PLUS: only if AllowListRealloc() in the original, which is 0, and then it writes past the end
	}
	Limits::Used(Limits::eTable_Objects, NumOfWorldObjects + 1, MaxObjects); // PLUS

	int i;
	for (i = 0; i < NumOfWorldObjects; i++) {
		if (ppMainpObjectList[i]->Type > p_object->Type) {
			break;
		}
	}

	for (int j = NumOfWorldObjects; j > i; j--) {
		ppMainpObjectList[j] = ppMainpObjectList[j - 1];
	}

	ppMainpObjectList[i] = (cObject*) p_object;
	NumOfWorldObjects++;
	PhysicalAndCollidablesValid = 0;
}

// FUNCTION: LEGORACERS2 0x4a3350
void cObjectList::RemoveObjectFromList(const cObject* p_object)
{
	unsigned int i;
	for (i = 0; i < NumOfWorldObjects; i++) {
		if (ppMainpObjectList[i] == p_object) {
			break;
		}
	}

	for (unsigned int j = i + 1; j < NumOfWorldObjects; j++) {
		ppMainpObjectList[j - 1] = ppMainpObjectList[j];
	}

	NumOfWorldObjects--;
	PhysicalAndCollidablesValid = 0;
}

// FUNCTION: LEGORACERS2 0x4a33d0
void cObjectList::EnsureHeirarchyOrder()
{
	for (int i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		cObject* parent = object->pParent;

		if (parent && parent->Type <= object->Type) {
			int j;
			for (j = 0; j < i; j++) {
				if (ppMainpObjectList[j] == parent) {
					goto next;
				}
			}

			for (j = i + 1; j < NumOfWorldObjects; j++) {
				if (ppMainpObjectList[j] == parent) {
					goto found;
				}
			}

			Fatal("failed to find the parent object in the list!");

		found:
			ppMainpObjectList[i] = parent;
			ppMainpObjectList[j] = object;
			i--;
		}

	next:;
	}

	PhysicalAndCollidablesValid = 0;
}

// FUNCTION: LEGORACERS2 0x4a34a0
void cObjectList::ValidatePhysicalAndCollidables()
{
	NumPhysicalObjects = 0;
	NumCollidableObjects = 0;

	for (int i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		int physical = 0;
		cAtomPhysics* physics = object->pPhysicsObject;

		if (physics) {
			if (physics->IsMobile(0)) {
				physical = 1;
			}

			if (physics->GetCollisionObject() && physical) {
				ppMainpCollidableList[NumCollidableObjects] = object;
				NumCollidableObjects++;
			}
		}

		int category = object->Type.m_mainType;
		if (physical || category == tCamera || category == tForcePoint || category == tForceUniJoint || category == tForceSpring || category == tForceContactControl) {
			ppMainpPhysicalList[NumPhysicalObjects] = object;
			NumPhysicalObjects++;
		}
	}

	PhysicalAndCollidablesValid = 1;
}

// FUNCTION: LEGORACERS2 0x4a3580
void cObjectList::InitialiseAllObjects()
{
	ReallocList(0);
	EnsureHeirarchyOrder();
	cMobilePhysics::ResetPhysicsValues();

	for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		if (object->GetControl().GetNeedsIniting()) {
			cApplication::GetApp()->DisplayStatus(object->Name.Name);
			object->InitialiseObject();
		}
	}

	m_ObjectsInitialised = 1;
	ForceEngineObjectLinking();
	ForceGameObjectLinking();
}

// FUNCTION: LEGORACERS2 0x4a35f0
void cObjectList::ReInitialiseAllObjects()
{
	int i;

	ReallocList(0);
	EnsureHeirarchyOrder();
	pCollisionSystem->ClearAll();
	cMobilePhysics::ResetPhysicsValues();

	for (i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		if (object->ReInitialisable()) {
			cObjectControl& flags = object->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
			int ok = 1;
			if (flags.GetNeedsIniting()) {
				ok = 0;
			}
			if (!(flags.GetMemAlloced())) {
				ok = 0;
			}
			if (!(flags.GetNoAutoDelete()) && ok) {
				object->GetControl().SetNeedsIniting(1);
			}
		}
	}

	for (i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		if ((object->GetControl().GetNeedsIniting()) && object->ReInitialisable()) {
			cApplication::GetApp()->DisplayStatus(object->Name.Name);
			object->InitialiseObject();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a36c0
void cObjectList::UpdateAllObjects(float p_time)
{
	cObject** list = ppMainpObjectList;
	unsigned int count = NumOfWorldObjects;

	for (unsigned int i = 0; i < count; i++) {
		if (!(list[i]->GetControl().EditorSleepAll | list[i]->GetControl().GetUpdateSleep())) {
			list[i]->UpdateObject(p_time);
		}
	}

	gpRenderer->UpdateResources();
}

// FUNCTION: LEGORACERS2 0x4a3710
void cObjectList::ShutDownAllObjects()
{
	for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];
		unsigned int count = NumOfWorldObjects;

		if (!(object->GetControl().GetNoAutoDelete())) {
			object->ShutDownObject();
		}

		if (count != NumOfWorldObjects) {
			int diff = count - NumOfWorldObjects;
			for (int j = 0; j <= diff; j++) {
				if (i - j < NumOfWorldObjects && ppMainpObjectList[i - j] == object) {
					i -= j;
					break;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a3780
cObject* cObjectList::GetcObject(const String24* p_name, int p_unused, cLayerMask* p_mask)
{
	cObject* result = 0;
	for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
		cObject* object = ppMainpObjectList[i];

		if (object->Name == *p_name) {
			if (!p_mask || p_mask->IsLayerOn(object->GetControl().LayerNumber)) {
				result = object;
				break;
			}
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x4a37f0
cObject* cObject::GetcObject(const String24& p_name, int p_unused, cLayerMask* p_mask)
{
	return cObjectList::GetpObjList()->GetcObject(&p_name, p_unused, p_mask);
}

// FUNCTION: LEGORACERS2 0x4a3810
void cGameLoopTimeController::ResetTimer(int p_a)
{
	m_Ticks = 0;
	m_Usec = 0;
	m_Sec = 0;
	m_LastUsec = 0;
	m_LastSec = 0;
	gpTimer()->ResetTimers();
	gpControlInterface->Restart(p_a);
}

// FUNCTION: LEGORACERS2 0x4a3840
int cGameLoopTimeController::UpdateNewFrame(float& p_dt)
{
	static int FlipFlop = 0;
	static int FirstPhysics = 1; // set until the first frame has been timed

	unsigned int sec;
	unsigned int usec;
	unsigned int ticks;
	int late = 0;
	int behind = 0;

	if (gPauseMode.m_Paused) {
		p_dt = 0.0f;
		return 0;
	}

	gpControlInterface->GetRealTimePhysicsFrame(sec, usec, ticks);

	if (cApplication::GetApp()->IsEditor()) {
		FlipFlop ^= 1;
		p_dt = 0.0f;
		return FlipFlop;
	}

	if (FirstPhysics) {
		FirstPhysics = 0;
		p_dt = 0.0f;
		return 1;
	}

	m_Sec = m_Ticks / cAtomPhysics::PhysicsFPS;
	m_Usec = ((m_Ticks % cAtomPhysics::PhysicsFPS) * 1000000) / cAtomPhysics::PhysicsFPS;

	if (m_Sec < sec) {
		behind = 1;
	}
	if (m_Sec == sec && m_Usec < usec) {
		behind = 1;
	}

	if (1000000 < sec * 1000000 - m_LastSec * 1000000 - m_LastUsec + usec) {
		late = 1;
	}
	else if (behind) {
		return 1;
	}

	p_dt = (float) ((m_Sec * 1000000 - sec * 1000000 - usec + m_Usec) * cAtomPhysics::PhysicsFPS) * (1.0f / 1000000.0f); // PORT: times the reciprocal, as VC6 compiled the division

	if (p_dt < 0.0f || p_dt > 1.001f) {
		if (late) {
			p_dt = 0.0f;
		}
		else {
			p_dt = 0.0f;
		}
	}

	m_LastSec = sec;
	m_LastUsec = usec;
	return 0;
}

// FUNCTION: LEGORACERS2 0x4a3a20
int cLayerMask::IsLayerOn(unsigned char p_bit)
{
	return (Bits[p_bit >> 5] & (1 << (p_bit % 32))) != 0;
}

// STAND-IN, size fitted: PS2 cObjectList::SetLayerSleep is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cObjectList::SetLayerSleep(unsigned char p_layer, int p_sleep)
{
	volatile int fill;

	rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4a3a60
void cLayerMask::FlipLayer(unsigned char p_bit)
{
	int i = p_bit >> 5;
	Bits[i] ^= 1 << (p_bit % 32);
}

cNetplayHooks* gpNetplay = 0; // PLUS: Net Play.h

// PLUS: the view's own random stream trades places with the cosmetic one (Net Play.h).
void cLocalView::Swap()
{
	static unsigned int s_float;
	static unsigned int s_int;
	cRandom* random = cRandom::GetRandomWrapper();
	unsigned int value = random->m_Float1.ran;
	random->m_Float1.ran = s_float;
	s_float = value;
	value = random->m_Int1.m_Seed;
	random->m_Int1.m_Seed = s_int;
	s_int = value;
}

// PLUS: /netsim (Net Sim.h). Drawing writes a few things into the objects. None of them is read by the simulation, but a
// tick that is run again is not drawn, so every tick and every frame leaves them as drawing would not matter:
// - the interpolation flag: drawing clears it and stores the position to interpolate from (MoveRenderObjectsToSubFrame,
//   for every object it does this to, whatever the camera sees; so the picture is the same);
// - a moving object's place in the occlusion map: a cache that IsVisible writes before every read.
void NetSimSettle()
{
	for (int i = 0; i < cObjectList::NumOfWorldObjects; i++) {
		cObject* object = cObjectList::ppMainpObjectList[i];
		cAtomPhysics* physics = object->pPhysicsObject;
		if (!physics) {
			continue;
		}

		if (object->GetControl().GetNoRenderInterp() &&
			!(object->GetControl().EditorSleepAll | object->GetControl().GetRenderSleep())) {
			object->GetControl().SetNoRenderInterp(0);
			physics->StoreOldPQ();
		}

		if (object->pRenderObject && physics->IsMobile(0)) {
			object->Occlusion = cOcclusionLink();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a3aa0
void AppMainLoop()
{
	static int FirstTime = 1; // set until the first main loop pass has run

	float dt;
	float time;
	sTimeBarHandle* total = TimeBar_Start(String24("Total Time"));

	if (cApplication::GetApp()->DoNotProcessAppMainLoop()) {
		return;
	}

	cObjectList* list = cObjectList::GetpObjList();
	time = cAtomPhysics::PhysicsDeltaTime;

	if (FirstTime || cApplication::GetApp()->IsEditor()) {
		list->InitialiseAllObjects();
		list = cObjectList::GetpObjList();
	}

	cGameLoopTimeController* frameTimer = GetLoopTimeController();

	InitFpu();

	// PLUS: netplay runs a race's ticks itself
	int netTicks = 0;
	if (gpNetplay) {
		gpNetplay->Frame();
		netTicks = gpNetplay->RunTicks(list, frameTimer, time, dt);
	}

	while (!netTicks && frameTimer->UpdateNewFrame(dt)) {
		if (gpNetplay) {
			gpNetplay->BeforeTick(frameTimer); // PLUS
		}
#ifdef LR2_ROLLBACK_TEST
		RollbackBeforeTick(list, frameTimer, time); // PORT: rollback experiment (NETWORKING.md "Rollback")
#endif
		sTimeBarHandle* handle = TimeBar_Start(String24("Move All Time"));
		list->DoNetworkStoreRecall(&frameTimer->m_Ticks);

		if (cObjectList::PhysicalAndCollidablesValid != 1) {
			list->ValidatePhysicalAndCollidables();
		}

		SubFrame::BeginTick(); // PLUS
		list->StoreOldPQ();
		list->MoveAllObjects(time);
		TimeBar_Stop(handle);

		handle = TimeBar_Start(String24("Update All Time"));
		list->UpdateAllObjects(time);

		if (cApplication::GetApp()->IsEditor()) {
			list->InitialiseAllObjects();
		}

		if (NetSim()) {
			NetSimSettle(); // PLUS
		}

		frameTimer->m_Ticks++;
		TimeBar_Stop(handle);
#ifdef LR2_ROLLBACK_TEST
		RollbackAfterTick();
#endif
		if (gpNetplay && gpNetplay->AfterTick(frameTimer)) {
			dt = 0.0f; // PLUS: the two sides start together
			break;
		}
	}

	SubFrame::EndTicks(); // PLUS

	// PLUS: /netsim: drawing and the other per-frame code draw from the cosmetic random stream, which ticks use too; a
	// re-run tick has no frames, so the frames' draws do not move the stream.
	cRandom* random = NetSim() ? g_pRandomMade : 0; // not GetRandomWrapper: making it seeds it
	cRandqfloat cosmeticFloat;
	cRandomInt cosmeticInt;
	if (random) {
		cosmeticFloat = random->m_Float1;
		cosmeticInt = random->m_Int1;
	}

	sTimeBarHandle* handle = TimeBar_Start(String24("Update Sound Time"));
	cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(frameTimer->m_Ticks);
	TimeBar_Stop(handle);
	gPauseMode.UpdatePauseMode();

	if (cObjectList::PhysicalAndCollidablesValid != 1) {
		list->ValidatePhysicalAndCollidables();
	}

	SubFrame::BeginDraw(dt); // PLUS
	list->RenderAllObjects(dt);
	SubFrame::EndDraw(); // PLUS
	if (random) { // PLUS
		random->m_Float1 = cosmeticFloat;
		random->m_Int1 = cosmeticInt;
		NetSimSettle();
	}

	cApplication::GetApp()->EndAppMainLoop();
	FirstTime = 0;
	TimeBar_Stop(total);
}

// FUNCTION: LEGORACERS2 0x4a3ca0
void AppShutDown()
{
	cObjectList::GetpObjList()->ShutDownAllObjects();
}
