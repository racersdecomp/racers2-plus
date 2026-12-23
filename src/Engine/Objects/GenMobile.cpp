#include "Game Code/Game Objects/Plus Vehicle.h" // PLUS
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Render/Camera.h"

// Static initialisers: 0x4bcd90/0x4bcda0 (2 pi, from maths.h); 0x4bcdd0 constructs gTheReplayChecker
// (0x4bcde0) and registers its destructor (0x4bcdf0 / 0x4bce00); 0x4bd010/0x4bd020 build the
// factory. 0x4bcd80 (sub ecx, 0x58; jmp 0x4391c0) before this unit is the cAtomPhysics adjustor thunk
// of the checkpoint unit's deleting destructor.


// FUNCTION: LEGORACERS2 0x4bcdb0
cGeneralMobileReplayChecker::cGeneralMobileReplayChecker()
{
	SetMobileReplayCheckerMode(0);
	m_NumRegistered = 0;
	m_pUberChunk = 0;
}

// Empty: the linker shares it with the other empty functions (0x479030).
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cGeneralMobileReplayChecker::~cGeneralMobileReplayChecker()
{
}

// Empty on PC; the linker shared the body with the other empty `ret 4` functions.
// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cGeneralMobileReplayChecker::SetMobileReplayCheckerMode(int)
{
}

// Empty on PC; shares the `ret 8` body kept in the weapon pickup unit.
// FUNCTION: LEGORACERS2 0x489970 FOLDED
void cGeneralMobileReplayChecker::DoMobileReplayCheck(int, int)
{
}

// STAND-IN: constants of this unit that nothing reads; the code that did was discarded (the replay checker is
// a debug tool). Only the values and the place are known. UNSURE-NAME, UNSURE-TYPE
// GLOBAL: LEGORACERS2 0x536254
extern const int g_replayCheckerConstants[4] = {20, 0, 0, 32};

// Defined after its constructor: the initialiser 0x4bcde0 follows the constructor in the original.
// GLOBAL: LEGORACERS2 0x67a090
cGeneralMobileReplayChecker gTheReplayChecker;

// FUNCTION: LEGORACERS2 0x4bce10
cGeneralMobile::cGeneralMobile(eObjType p_type, sInitGeneralMobile* p_desc)
	: cObject(p_type, p_desc, (cAtomPhysics*) (cMobilePhysics*) this), cMobilePhysics(this, &p_desc->m_Body)
{
	CreateRenderObject(p_desc->m_Model, GetPos(), GetRot(), p_desc->m_MobileFlags.m_Bit0);
}

// FUNCTION: LEGORACERS2 0x4bcea0
cGeneralMobile::~cGeneralMobile()
{
	DeleteRenderObject();
}

// FUNCTION: LEGORACERS2 0x4bced0
void cGeneralMobile::InitialiseObject()
{
	pRenderObject->Initialise();
	InitMobilePhysics(this);
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4bcef0 FOLDED
void cGeneralMobile::ShutDownObject()
{
	cObject::ShutDownObject();
	pRenderObject->ShutDown();
}

// FUNCTION: LEGORACERS2 0x4bcf10
int cGeneralMobile::UpdatePhysics()
{
	return StandardUpdatePhysics();
}

// FUNCTION: LEGORACERS2 0x4bcf20
int cGeneralMobile::PreparePhysics()
{
	return StandardPreparePhysics();
}

// FUNCTION: LEGORACERS2 0x4bcf30
void cGeneralMobile::RelinkToOcclusion(cOcclusionDeterminer* p_a)
{
	p_a->GetOcclusionLink(pRenderObject->Pos, GetObjectRadius(), Occlusion);
}

// FUNCTION: LEGORACERS2 0x4bcf60
void cGeneralMobileFadable::Render()
{
	if (pRenderObject && (m_RenderInAllCameras || gpCurrentCamera == m_pRenderCam)) {
		if (PlusVehicle::Count && PlusVehicle::Draw(this)) {
			return; // PLUS
		}
		if (PlusBrickWalker::Count && PlusBrickWalker::Draw(this)) {
			return; // PLUS
		}

		if (IsVisible() == 1) {
			if (m_FadeValue > 0.0f) {
				SetModelFade(pRenderObject, m_FadeValue);
			}

			if (m_FadeValue < 1.0f) {
				pRenderObject->Render();
			}
		}
		else {
			if (m_FadeValue > 0.0f) {
				SetModelFade(pRenderObject, m_FadeValue);
			}

			if (m_FadeValue < 1.0f) {
				pRenderObject->RenderShadow();
			}
		}
	}
}

// GLOBAL: LEGORACERS2 0x67a070
cRegisterGenMobile gRegisterGenMobile = cRegisterGenMobile("cGeneralMobile");

// GLOBAL: LEGORACERS2 0x54a430
cObjectFactory* pRegisterGenMobile = &gRegisterGenMobile;

// STAND-IN, size fitted: PS2 cGeneralMobileReplayChecker::GenerateFilename is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cGeneralMobileReplayChecker::GenerateFilename(int p_chunk)
{
}

// STAND-IN, size fitted: PS2 cGeneralMobileReplayChecker::RegisterMobileForChecking is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cGeneralMobileReplayChecker::RegisterMobileForChecking(cGeneralMobile* p_mobile)
{
	volatile int fill;

	rand();
	fill++;
}

// STAND-IN, size fitted: PS2 cGeneralMobileReplayChecker::DumpCheckObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cGeneralMobileReplayChecker::DumpCheckObject(char* p_text, cMobilePhysics* p_physics)
{
	rand(); rand();
}

// STAND-IN, size fitted: PS2 cGeneralMobileReplayChecker::ReadInOneUberChunk is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cGeneralMobileReplayChecker::ReadInOneUberChunk(int p_chunk)
{
	volatile int fill;

	rand(); rand(); rand();
	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cGeneralMobileReplayChecker::WriteOutOneUberChunk is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cGeneralMobileReplayChecker::WriteOutOneUberChunk(int p_chunk)
{
}
