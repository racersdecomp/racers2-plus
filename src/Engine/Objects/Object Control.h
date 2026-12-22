#ifndef OBJECTLIST_H
#define OBJECTLIST_H

#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/maths.h"
class cAtomPhysics;
class cCamera;
class cRenderObject;
struct sFileName;
class Quaternion;
class cOcclusionDeterminer; // Terrain Oclusion.h

// Object type (PS2 eObjType): priority in bits 0-7, main type in bits 8-31. The object list sorts on the whole
// word (PS2 and PC both compare it as one unsigned int).
class eObjType {
public:
	// FUNCTION: LEGORACERS2 0x401410
	eObjType(int p_mainType) { m_priority = 0; m_mainType = (eMainObjType) p_mainType; }

	// The sort order: main type, then priority, as one unsigned word. UNSURE-NAME (operator form)
	int operator>(const eObjType& p_other) const { return *(const unsigned int*) this > *(const unsigned int*) &p_other; }
	int operator<=(const eObjType& p_other) const { return *(const unsigned int*) this <= *(const unsigned int*) &p_other; }

	unsigned int m_priority : 8;   // 0x00 bits 0-7 Priority
	eMainObjType m_mainType : 24;  // 0x00 bits 8-31 MainType (signed: read with sar)
};

// Set of up to 256 bits. UNSURE-NAME
class cLayerMask {
public:
	cLayerMask() {}
	// One bit, or all bits for 0xfc. PS2 multidef (cReverbArea.cpp); the call in cReverbGateway's constructor is a refused inline.
	// FUNCTION: LEGORACERS2 0x43d260
	cLayerMask(unsigned char p_layer)
	{
		unsigned int fill = 0;
		if (p_layer == 0xfc) {
			fill = 0xffffffff;
		}

		for (int i = 0; i < 8; i++) {
			Bits[i] = fill;
		}

		if (p_layer != 0xfc) {
			FlipLayer(p_layer);
		}
	}
	int IsLayerOn(unsigned char p_bit);
	void FlipLayer(unsigned char p_bit);

	unsigned int Bits[8]; // 0x00
};

// Where an object sits in the occlusion map, filled by cOcclusionDeterminer::GetOcclusionLink. It keeps its own
// inline constructor: cObject's member-store order depends on it.
// SIZE 0x04
struct cOcclusionLink {
	cOcclusionLink() : Layer(-1), BitShift(0), Index(0) {}

	signed char Layer;    // 0x00 PS2 Layer, -1 = not in the map (-2 after a failed look-up)
	unsigned char BitShift; // 0x01 PS2 BitShift (signed char on PS2)
	short Index;          // 0x02 PS2 Index
};

// Base game object, 0x58 bytes.
// VTABLE: LEGORACERS2 0x535240
class cObject {
public:
	float GetRadius() const { return Radius; } // bounding radius. UNSURE-NAME
	cObjectControl& GetControl() { return Flags; } // the object's flag word. UNSURE-NAME
	const String24& GetName() const { return Name; } // the object's name. UNSURE-NAME
	static cObject* GetcObject(const String24& p_name, int p_unused, cLayerMask* p_mask); // 0x4a37f0 (PS2 cObject::GetcObject)
	cObject(eObjType p_type, sInitCObject* p_desc, cAtomPhysics* p_physicsObject); // PS2 (eObjType, sInitCObject*, cAtomPhysics*)
	virtual ~cObject();
	virtual void StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot); // vtable+0x04
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void YouveBeenLinked() {}                 // VTable0x08: vtable+0x08: 0x4038d0 (folded ret)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void YouveBeenUnlinked() {}                 // VTable0x0c: vtable+0x0c: 0x4038d0 (folded ret)
	virtual void InitialiseObject();                 // vtable+0x10
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int ReInitialisable() { return 1; }      // VTable0x14: vtable+0x14: 0x403920 (folded return 1)
	// FUNCTION: LEGORACERS2 0x403900 FOLDED
	virtual int UpdateObject(float p_time) { return 0; } // VTable0x18: vtable+0x18: 0x403900 (folded xor eax, eax; ret 4)
	virtual void ShutDownObject();                 // vtable+0x1c
	// Vtable slots 0x20 - 0x4c. Apart from Render and LinkToOcclusion these are trivial defaults, inline so that
	// no stub file needs them.
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int UpdatePhysics() { return 0; }
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int PreparePhysics() { return 0; }
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void UpdateCollision() {} // VTable0x28
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void PreRenderFunc() {}
	virtual void Render(); // vtable+0x30 (Object Rendering.cpp): draw the model instance
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void RenderDirectly(void*) {} // VTable0x34
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetSpecialType() { return 0; } // VTable0x38
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void ProcessMessage(String24& p_event, void* p_data) {} // event notification (0x4038e0): data is the sender or a value
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetCameraMode() { return 0; } // VTable0x40
	// FUNCTION: LEGORACERS2 0x4038f0 FOLDED
	virtual int SpecialCameraControl(cCamera*, int&) { return 0; } // VTable0x44
	virtual void LinkToOcclusion(cOcclusionDeterminer* p_a); // 0x4a30e0: add the model's bounding sphere to an occlusion map (Object Control.cpp)
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void RelinkToOcclusion(cOcclusionDeterminer*) {} // VTable0x4c

	void LinkToParent(cObject* p_parent, int p_flag);
	void UnlinkFromParent(int p_flag);
	// Empty: ForceEngineObjectLinking() calls it so the unit is linked in. UNSURE-SIG (return type)
	void DontUnlinkMe();
	void SetFading(int p_a);
	void UpdateCollObjectPosition();
	void CreateRenderObject(const sFileName& p_a, const Vector* p_b, const Quaternion* p_c, int p_d);
	void DeleteRenderObject();
	int IsVisible();  // Object Rendering.cpp: visibility test, also sets the fade

	static int ObjectsNeedOccluding; // 0x5499b8 (PS2 cObject::ObjectsNeedOccluding): tell the objects about the occlusion map

	eObjType Type;            // 0x04
	cObjectControl Flags;      // 0x08
	cObjectControl SavedFlags; // 0x0c
	String24 Name;            // 0x10
	String24 ParentName;      // 0x28
	cObject* pParent;         // 0x40
	sInitCObject* pDesc;      // 0x44 PS2 pInitData
	cRenderObject* pRenderObject;       // 0x48
	cOcclusionLink Occlusion; // 0x4c PS2 OcclusionData
	float Radius;           // 0x50
	cAtomPhysics* pPhysicsObject;       // 0x54
};

#include "Engine/Physics/Atom Physics.h"

// Object description read from the level files: the sInitCObject head (flags and names, Object Flags.h), then the
// placement.
struct sObjectDesc : public sInitCObject {
	sPlacementDesc m_Placement; // 0x34
	char m_DescPadding[4];          // 0x5c UNSURE-NAME
};

// "Main Object List" manager. The list itself lives in statics; the instance only has two flags.
struct cCollisionInfo; // scPartitionerStatic.h

class cObjectList {
public:
	cObjectList() : m_ObjectsInitialised(0), m_MotionFrozen(0) {}

	static cObjectList* GetpObjList(); // the singleton

	void ReallocList(int p_capacity);
	void AddObjectToList(const cObject* p_object);
	void RemoveObjectFromList(const cObject* p_object);
	void EnsureHeirarchyOrder();
	void ValidatePhysicalAndCollidables();
	void InitialiseAllObjects();
	void ReInitialiseAllObjects();
	void UpdateAllObjects(float p_time);
	void ShutDownAllObjects();
	cObject* GetcObject(const String24* p_name, int p_unused, cLayerMask* p_mask);

	void MoveAllObjects(float p_time);
	int RespondToCollisions(struct cCollisionInfo*& p_out); // PS2 signature; collect the contacts and resolve them; returns their number
	void StoreOldPQ();
	void PassPositionInfoToCollisionSystem(); // PS2 name: update the collision bodies of the collidable objects
	void DoNetworkStoreRecall(unsigned int* p_frame); // Platform Support.cpp
	void MoveRenderObjectsToSubFrame(float p_dt); // Object Rendering.cpp
	void RenderAllObjects(float p_dt);
	int GetNumWorldCameras();               // Object Rendering.cpp
	cCamera* GetWorldCamera(int p_index); // Object Rendering.cpp

	// The object lists (.data / .bss order follows this declaration order).
	static int StaticBuff;                    // the list is still the static StaticObjList buffer
	static cObject** ppMainpObjectList;         // every object
	static unsigned int MaxObjects;           // capacity of MainpObjectList
	static int NumOfWorldObjects;
	static int NumCollidableObjects;
	static int NumPhysicalObjects;
	static cObject** ppMainpPhysicalList;
	static cObject** ppMainpCollidableList;
	static int PhysicalAndCollidablesValid;   // the two sub-lists match the main list

	int m_ObjectsInitialised; // 0x00 UNSURE-NAME
	int m_MotionFrozen; // 0x04 UNSURE-NAME
	void CalcCollisionPointsOnOtherObjects(cCollisionInfo* p_info, int p_count); // PS2, unreferenced (no PC code)
	void CalcCollisionVel(cCollisionInfo* p_info); // PS2, unreferenced (no PC code)
	void GetTotalVel(cAtomPhysics* p_physics, const Vector& p_pos, Vector& p_out); // PS2, unreferenced (no PC code)
	void SetLayerSleep(unsigned char p_layer, int p_sleep); // PS2, dead-stripped; STAND-IN body
};


// The game loop timer: real time to whole physics ticks (PS2 cGameLoopTimeController).
class cGameLoopTimeController {
public:
	cGameLoopTimeController() { ResetTimer(0); }

	void ResetTimer(int p_a);
	int UpdateNewFrame(float& p_dt);

	unsigned int m_Sec;      // 0x00
	unsigned int m_Usec;     // 0x04
	unsigned int m_LastSec;  // 0x08
	unsigned int m_LastUsec; // 0x0c
	unsigned int m_Ticks;    // 0x10
};

// The frame timer, shared by cObjectList's frame function, the pause mode and the movement update. PS2 owns it in
// cGameLoopTimeController::GetLoopTimeController; here a free function: VC6 gives a static member's local static a
// per-unit $S guard, and the original has one shared guard.
inline cGameLoopTimeController* GetLoopTimeController()
{
	// The guard of LoopTimeControl.
	// GLOBAL: LEGORACERS2 0x6ff500
	// ??_B?1??GetLoopTimeController@@YAPAVcGameLoopTimeController@@XZ@51

	// GLOBAL: LEGORACERS2 0x6ff520
	// ?LoopTimeControl@?1??GetLoopTimeController@@YAPAVcGameLoopTimeController@@XZ@4V2@A
	static cGameLoopTimeController LoopTimeControl;
	return &LoopTimeControl;
}

void AppMainLoop();
void AppShutDown();

#endif // OBJECTLIST_H
