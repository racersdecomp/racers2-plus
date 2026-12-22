#ifndef TBWEAPON_H
#define TBWEAPON_H

#include "Game Code/Weapons/Weapon.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Engine/Render/Texture UV.h"

class cSoundVoice;

// Unit 0x48e470 - 0x48fd30: a weapon whose sounds are "tbfire.vag", "tbdrop.vag" and
// "loops\tbcharge.vag" (the class name is a guess: "TB" is all the strings give). It charges, then
// blows an expanding, wobbling bubble sphere (texture "bubble.tga") around the kart; every other
// racer caught inside the sphere is hit once (the racer's slot 0x80, kind 6). Kind 6 at +0x180,
// 0x258 bytes, four of them are made by hand (not through a factory) by the pool at 0x48e4f0's
// caller. Names are guesses.

// cMobilePhysics (the part at +0x58 of a cGeneralMobile) with the method this unit calls.
class cTBBody : public cMobilePhysics {
public:
	// UpdateVelAndw (the velocity update) is cMobilePhysics's (Rigid Physics.cpp).

};

// The effects manager's cExplosionManager (cFlare.h: gTheGameManager.m_pEffectsManager->m_pExplosionManager) with the spawner this unit calls.
class cTBEffects : public cExplosionManager {
};

// UNSURE-NAME: states of cWeaponThunderBall::m_state, named after what the code does in each.
enum eThunderBallState {
	tThunderBallStateReady = 0,
	tThunderBallStateCharging = 2,
	tThunderBallStateBlast = 3,
	tThunderBallStateFading = 4
};

// UNSURE-NAME: the charge phases of cWeaponThunderBall::m_phase.
enum eThunderBallPhase {
	tThunderBallPhaseWaiting = 0,
	tThunderBallPhaseReleased = 1,
	tThunderBallPhaseCharging = 2
};

// UNSURE-NAME: GenerateVertices' p_mode: build the sphere, wobble it, or scale it evenly.
enum eThunderBallMesh {
	tThunderBallMeshBuild = 0,
	tThunderBallMeshWobble = 1,
	tThunderBallMeshSmooth = 2
};

// SIZE 0x258
// VTABLE: LEGORACERS2 0x533ed8 cObject
// VTABLE: LEGORACERS2 0x533e88 cMobilePhysics
class cWeaponThunderBall : public cWeapon {
public:
	cWeaponThunderBall(sInitLegoWeapon* p_desc); // 0x48e4f0
	~cWeaponThunderBall();                          // 0x48e550 (the scalar deleting destructor 0x48e530 is generated)

	void InitialiseObject();            // slot 4: 0x48e570 build the mesh, textures and sounds
	int UpdateObject(float p_time);   // VTable0x18: slot 6: 0x48f1d0
	void ShutDownObject();            // slot 7: 0x48efc0
	void Render();            // slot 12: 0x48fbf0 queue for drawing
	void RenderDirectly(void* p_a);       // VTable0x34: slot 13: 0x48fc80 draw
	// FUNCTION: LEGORACERS2 0x48e510 FOLDED
	virtual int GetObjectSize() { return sizeof(cWeaponThunderBall); }
	// FUNCTION: LEGORACERS2 0x48e520
	virtual float GetTotalWeaponEffectTime() { return m_ThunderBuildTime + m_ThunderFireTime; }

	static const float m_ThunderBuildTime; // PS2 names
	static const float m_ThunderFireTime;
	// The ball's mesh: a grid of m_XComplexity x m_YComplexity quads. Only the two deltas are read at run time; the
	// five ints fold into every use and stay in .rdata unreferenced (0x533e6c - 0x533e7c), as on PS2.
	static const int m_XComplexity;
	static const int m_YComplexity;
	static const int m_NumIndices;
	static const int m_NumTriangles;
	static const int m_NumVectors;
	static const float m_GV_UDelta;
	static const float m_GV_VDelta;
private: // the two angle steps sort into their .bss places only as private members
	static const float m_GV_Delta;
	static const float m_GV_DeltaY;
public:
	virtual void ActivateWeapon(cLegoRacer* p_a);  // 0x48f060
	virtual void UseWeapon();      // 0x48f0d0
	virtual void DeactivateWeapon();      // 0x48f190

	int RadiusCollisionCheck(int p_state, int p_value);
	void GenerateVertices(float p_radius, int p_mode);

	int m_unused0x194;               // 0x194 UNSURE-NAME
	int m_unused0x198;               // 0x198 UNSURE-NAME
	float m_Time;                 // 0x19c seconds since the shot
	float m_Radius;               // 0x1a0 radius of the sphere
	int m_unused0x1a4;               // 0x1a4 UNSURE-NAME
	float m_RadiusSpeed;          // 0x1a8
	float m_Fade;                 // 0x1ac 0 - 1
	eThunderBallState m_State;                  // 0x1b0 2 charging / flying, 3 blast, 4 fading
	int m_Phase;                  // 0x1b4 0 waiting, 1 released, 2 charging
	int m_WavePhase;              // 0x1b8 0 - 16, rotates the wobble
	int m_Hit[8];                 // 0x1bc per racer: already hit
	cRenderGroup* m_pMesh;           // 0x1dc
	float* m_pParams;              // 0x1e0 the material's colours
	int m_Material;               // 0x1e4
	int m_Tex1;                   // 0x1e8 bubble texture
	int m_Tex2;                   // 0x1ec sky box texture
	sColour m_Color0; // 0x1f0
	sColour m_Color1; // 0x200
	cBGRA m_BlastColor0;         // 0x210
	cBGRA m_BlastColor1;         // 0x214
	Vector m_Pos;                  // 0x218
	Vector m_Angle;                // 0x224
	Vector m_AngleSpeed;           // 0x230
	Quaternion m_Quat;                 // 0x23c
	cSoundVoice* m_pFire;          // 0x24c "Fire"
	cSoundVoice* m_pDrop;          // 0x250 "Drop"
	cSoundVoice* m_pCharge;        // 0x254 "Charge"
};

#endif // TBWEAPON_H
