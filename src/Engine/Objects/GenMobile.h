#ifndef GENERALMOBILE_H
#define GENERALMOBILE_H

#include "Engine/Render/Render Object.h"

#include "Engine/Objects/Pause.h" // first: it includes Render Object.h before stubs.h
#include "Engine/Physics/Rigid Physics.h"

// Unit 0x4bcd90 - 0x4bd088: cGeneralMobile, its factory, the slot 0x30 function of a subclass
// (cGeneralMobileFadable) and the static object gTheReplayChecker.

// cAtomPhysics slot 0x14 returns the position; taking a reference (not a pointer) keeps the
// derived-to-base conversion free of a null check.
// UNSURE-NAME: invented helper name.
inline Vector* GetPos(cAtomPhysics& p_body)
{
	return p_body.GetPosition();
}

// The physical part of a cGeneralMobile, at +0x58: cMobilePhysics (Rigid Physics.h).

// Fade setter for the model instance (cRenderObject is in Render Object.h); the float parameter is
// what makes the original copy the value with fld / fstp.
// UNSURE-NAME: invented helper name.
inline void SetModelFade(cRenderObject* p_model, float p_fade)
{
	p_model->Fade = p_fade;
}

// The mobile flags word (description + 0xec), like cObjectControl: a bit-field constructor and a
// whole-word one. The bit form gets the read-modify-write sequence of the original (a signed-bit-field
// store form); the word form is one store, used by the body / weapon / brick / wheel descriptions.
struct sDescMobileFlags {
	sDescMobileFlags(unsigned int p_word) { *(unsigned int*) this = p_word; }
	sDescMobileFlags(unsigned int p_bit0, unsigned int p_bit1, unsigned int p_rest)
	{
		// bit0 named in an int local before the bit-field store (I68): the original merge form. Only bit0:
		// a local for bit1 too makes the ctor 73 IL, over its 68 share inside cExplosionManager::Initialise.
		int v0 = p_bit0;
		m_Bit0 = v0;
		m_Bit1 = p_bit1;
		m_Rest = p_rest;
	}

	unsigned int m_Bit0 : 1; // the model flag cGeneralMobile passes to CreateRenderObject (PS2 lbu + andi 1)
	unsigned int m_Bit1 : 1;
	unsigned int m_Rest : 30;
};

// PS2 sInitGeneralMobile (cGeneralMobile::cGeneralMobile(eObjType, sInitGeneralMobile*),
// cBonusPickup::cBonusPickup(sInitGeneralMobile*)): the object head, the physics description, the model
// file name and the mobile flags. No PS2 DWARF layout: the head is the sInitCObject base (like
// sObjectDesc, sInitSkeleton). One description type for every mobile; subclass descriptions add their
// fields from 0xf0 (sInitCar, sInitWheel, sInitSkeleton, sThrusterMobileDesc, Lego Car Bricks.cpp's sBrickDesc).
// SIZE 0xf0
struct sInitGeneralMobile : public sInitCObject {
	sInitGeneralMobile(const sInitCObject& p_head, const sInitMobilePhysics& p_body, const sFileName& p_model,
		const sDescMobileFlags& p_mobileFlags = 0)
		: sInitCObject(p_head), m_Body(p_body), m_Model(p_model), m_MobileFlags(p_mobileFlags)
	{
	}
	// The flag bits set in place, for descriptions built straight into a global or a local.
	sInitGeneralMobile(const sInitCObject& p_head, const sInitMobilePhysics& p_body, const sFileName& p_model,
		unsigned int p_bit0, unsigned int p_bit1, unsigned int p_rest)
		: sInitCObject(p_head), m_Body(p_body), m_Model(p_model), m_MobileFlags(p_bit0, p_bit1, p_rest)
	{
	}

	sInitMobilePhysics m_Body;      // 0x34
	sFileName m_Model;              // 0x6c
	sDescMobileFlags m_MobileFlags; // 0xec
};

// The object cGeneralMobile::RelinkToOcclusion calls is the occlusion map (Terrain Oclusion.h).
class cOcclusionDeterminer;
#include "Engine/Core/ClassRegister.h"

// Moving scenery object. Its cObject vtable is shared by the subclasses, which keep slots 4, 7, 8, 9
// and 0x13.
// SIZE 0x180
// VTABLE: LEGORACERS2 0x5362b4 cObject
// VTABLE: LEGORACERS2 0x536264 cMobilePhysics
class cGeneralMobile : public cObject, public cMobilePhysics {
public:
	cGeneralMobile(eObjType p_type, sInitGeneralMobile* p_desc);
	~cGeneralMobile();

	void InitialiseObject();
	void ShutDownObject();
	int UpdatePhysics();
	int PreparePhysics();
	void RelinkToOcclusion(cOcclusionDeterminer* p_a); // VTable0x4c

	// UNSURE-NAME: invented helper name.
	float GetObjectRadius() { return cObject::Radius; }

};

// Subclass of cGeneralMobile with an inline constructor whose slot 0x30 is defined in this unit;
// most of the game's mobile classes derive from it.
// SIZE 0x18c
// VTABLE: LEGORACERS2 0x5308d0 cObject
// VTABLE: LEGORACERS2 0x530880 cMobilePhysics
class cGeneralMobileFadable : public cGeneralMobile {
public:
	// Inline; the out-of-line copy is 0x43f8d0 (PS2: no out-of-line constructor).
	// FUNCTION: LEGORACERS2 0x43f8d0
	cGeneralMobileFadable(eObjType p_type, sInitGeneralMobile* p_desc)
		: cGeneralMobile(p_type, p_desc), m_FadeValue(0), m_RenderInAllCameras(1), m_pRenderCam(0)
	{
	}

	// Inline everywhere; 0x440980 is cLegoCar's destructor (out of line, Lego Car.cpp), not this one.
	~cGeneralMobileFadable() {}
	void Render();

	float m_FadeValue; // 0x180 fade
	int m_RenderInAllCameras;   // 0x184
	cCamera* m_pRenderCam;      // 0x188 compared with gpCurrentCamera (Camera.h)
};

// VTABLE: LEGORACERS2 0x536304
class cRegisterGenMobile : public cObjectFactory {
public:
	cRegisterGenMobile(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4bd040
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sObjectDesc*) p_desc)->State.SetUpdateSleep(1);

		return new cGeneralMobile(9, (sInitGeneralMobile*) p_desc);
	}
};

// Static object at 0x67a090 (gTheReplayChecker), checked from cObjectList::MoveAllObjects. PS2 class
// name; the destructor is a shared empty function. 0x138 bytes: PS2 map (gTheReplayChecker, GenMobile.cpp) and the
// original's .bss (0x67a090 - 0x67a1c8) agree.
// SIZE 0x138
class cGeneralMobileReplayChecker {
public:
	cGeneralMobileReplayChecker();
	~cGeneralMobileReplayChecker();
	void SetMobileReplayCheckerMode(int p_mode); // empty on PC (shared bare ret 4); PS2 cGeneralMobileReplayChecker
	void DoMobileReplayCheck(int p_time, int p_a); // empty on PC (shared ret 8)

	// PS2-DECL: the rest of PS2 cGeneralMobileReplayChecker (GenMobile.cpp, dead-stripped there; no PC body).
	// Return types are not in the PS2 symbols (UNSURE: void).
	void RegisterMobileForChecking(cGeneralMobile* p_mobile);
	void CheckMobile(int p_index);
	void DumpCheckObject(char* p_text, cMobilePhysics* p_physics);
	void GenerateFilename(int p_chunk);
	void ReadInOneUberChunk(int p_chunk);
	void WriteOutOneUberChunk(int p_chunk);

	// PS2 cGeneralMobileReplayChecker statics (GenMobile.cpp, dead-stripped on PC); no PC use, never
	// defined here. Types not recorded (UNSURE: counts / flags).
	static int m_MaxChunks;
	static int m_MaxReplayMobiles;
	static int m_ReplaysAreGo;
	static int m_UseMemoryInsteadOfDisk;

	int m_CurrentChunk; // 0x00 UNSURE-NAME
	int m_NumRegistered; // 0x04 UNSURE-NAME
	int m_NumChunks; // 0x08 UNSURE-NAME
	int m_FileHandle; // 0x0c UNSURE-NAME
	int m_pUberChunk; // 0x10 UNSURE-NAME
	char m_CheckState[0x124]; // 0x14 - 0x138: the replay check state (no PC code touches it; fields unknown) UNSURE-NAME
};

extern cGeneralMobileReplayChecker gTheReplayChecker;

extern cObjectFactory* pRegisterGenMobile;

#endif // GENERALMOBILE_H
