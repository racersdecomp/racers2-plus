#ifndef GOLDENBRICK_H
#define GOLDENBRICK_H

#include "Engine/Objects/GenStatic.h"
#include "Engine/Render/Models.h"
#include "Engine/Core/ClassRegister.h"

struct cCollisionInfo;
class cRenderObject;
class cParticle;

// UNSURE-NAME: states of cGoldenBrick::m_state, named after what the code does in each.
enum eGoldenBrickState {
	tBrickStateIdle = 0,
	tBrickStateCollected = 1,
	tBrickStateFadingOut = 2,
	tBrickStateFadingIn = 3
};

// Description of a golden brick: the general static head and nothing of its own (the constructor reads no field past
// sInitGeneralStatic). PS2: cGoldenBrick::cGoldenBrick(sInitGoldenBrick*) (pair MEDIUM); no DWARF layout.
struct sInitGoldenBrick : public sInitGeneralStatic {
};

// Unit 0x43b370 - 0x43c230: the golden bricks ("cGoldenBrick", factory string at 0x541e6c, factory
// object RegisterGoldenBrick at 0x56cbd0). Three of them (numbered 1-3 by the last character of the
// object's name) are hidden in each world; once collected they are recorded in the save game and
// are not created again.
//
// The brick is a cGeneralStatic with a collision body (cAtomPhysics part at +0x58) and no model of its
// own: when it is alive it draws six copies of one of two shard models ("gbshard_01.MD2" /
// "gbshard_02.MD2", alternating) arranged in a ring that spins around it, plus a trail of dust
// sprites from the particle pool (85 slots, texture "snowflake2.tga"). Hitting it while it is in
// state 1 sends the "HIT A GOLDEN BRICK" event to the other body (LRMSG_HitGoldenBrick) and the
// receiver (the player's car) calls StartFade(1) to start the fade-out.
//
// m_state (0xb4):  0 = visible and idle, 1 = fully faded out / collected (collision still reports),
//                  2 = fading out (m_fade 1 -> 0), 3 = fading in (m_fade 0 -> 1).
//                  A brick that is already in the save game never gets a model (see InitialiseObject).
//
// External callers (other units, 18 of them through the cTextureBlend constructor 0x43b860 plus the save game
// code through cStoryManager::m_tracked (Story Control.h)) only need StartFade / GoldenBrickCollected
// and the vtables; everything else is internal.
//
// SIZE 0x128
// VTABLE: LEGORACERS2 0x530f3c cObject
// VTABLE: LEGORACERS2 0x530eec cAtomPhysics
class cGoldenBrick : public cGeneralStatic {
public:
private:
	// PS2 names in PS2 order. private: the .bss order of the two dynamically initialised ones needs the access letter 0.
	static const int m_NumShards;           // 0x530ec0; every use folds, as on PS2
	static const float m_ShardRotSpeed;     // 0x530ec4
	static const float m_ShardRadius;       // 0x530ec8
	static const float m_ShardOffsetY;      // 0x530ecc
	static const float m_ShardTiltAngle;    // 0x56cc00 angle between the tilt of consecutive shards (radians)
	static const float m_ShardBounceFreq;   // 0x56cbf0 speed of the bobbing (radians per second)
	static const float m_ShardBounceSize;   // 0x530ed0
	static const float m_ShardBounceDeltaAng; // 0x530ed4
public:

	cGoldenBrick(sInitGoldenBrick* p_desc); // 0x43b4e0, out of line (called from the factory)

	// Slot 4 of the cObject vtable (0x43b550): clears the render flags (SwitchVisOnOff) or, when the
	// brick is still in the world, builds the model instance, the shard models, the rotations and
	// the particle slots. Ends with cGeneralStatic::InitialiseObject.
	void InitialiseObject();
	// Slot 6 (0x43b980): per-frame update. Spins the rotation, spawns dust sprites into the ring buffer
	// m_nodes (one every m_spawnInterval ticks), ages the live ones and runs the fade. Returns 0.
	int UpdateObject(float p_time); // VTable0x18
	// Slot 7 (0x43b8c0): releases the texture, the sprite slots, the shard models, the model instance and
	// unregisters from the save game. Starts with cGeneralStatic::ShutDownObject.
	void ShutDownObject();
	// Slot 12 (0x43bce0): draws the six shards, then queues the sprites (RenderDirectly) with the renderer.
	void Render();
	// Slot 13 (0x43bee0): the render queue callback; draws the dust sprites (cObject::RenderDirectly(void*)).
	void RenderDirectly(void* p_a); // VTable0x34
	// Slot 20 (0x43b540): returns 0x128.
	// FUNCTION: LEGORACERS2 0x43b540
	virtual int GetObjectSize() { return sizeof(*this); }

	// cAtomPhysics slot 13 (0x43c100): collision response. In state 1 it notifies the other object.
	// The original function is entered with this = the cAtomPhysics part (this - 0x58 is the brick); here
	// the compiler generates an adjusting thunk instead.
	int PreventCollisionImpulse(cCollisionInfo* p_contact);
	void SwitchVisOnOff(int p_on); // 0x439b50 (one copy per class, folded); 0 sets the render/active sleep bits, non-zero clears them

	// 0x43c140: p_collected 0 = fade in (state 3), non-zero = hide and fade out (state 2).
	void StartFade(int p_collected); // PS2 name: start the fade-out (1) or fade-in (0)
	// 0x43c190: StartFade(0). Called by cStoryManager (Story Control.cpp) on its m_tracked bricks.
	void GoldenBrickCollected();
	// 0x43c1a0: p_out = quaternion for a rotation of p_angle (radians) around p_axis (not normalised).
	// A member in the original (ecx is passed but unused).
	void CalculateRotationQuat(Quaternion& p_out, const Vector& p_axis, float p_angle);
	// 0x43c060: draws one shard: temporarily installs the brick's own instance (m_inst) as pRenderObject,
	// places it at p_pos with rotation p_rot and the model p_model, and queues the model.
	void RenderShard(const Vector& p_pos, const Quaternion& p_rot, cModel* p_model);
	// SwitchVisOnOff (a cObject member, Bonus Vortex.cpp) sets or clears the render/active flag bits.

	eGoldenBrickState m_State;                 // 0xb4
	float m_Fade;                // 0xb8 1 = fully shown
	cModel* m_Shards[2];         // 0xbc the two shard models
	cRenderObject* m_pInst;            // 0xc4 model instance that draws the shards
	Quaternion m_Rot;                 // 0xc8 current orientation of the ring
	Quaternion m_Spin;                // 0xd8 rotation applied between consecutive shards
	Quaternion m_Step;                // 0xe8 per-frame rotation of m_rot
	Quaternion m_Tilt;                // 0xf8 fixed tilt of every shard
	float m_Angle;               // 0x108 phase of the vertical bobbing of the shards, 0 - 2 pi
	float m_SpawnTimer;          // 0x10c
	float m_SpawnInterval;       // 0x110 20.0f
	int m_Head;                  // 0x114 next slot of m_nodes
	int m_Count;                 // 0x118 0x55
	cParticle** m_ppNodes;  // 0x11c
	int m_Texture;               // 0x120 "snowflake2.tga"
	int m_Counter;               // 0x124 updates since the last re-normalisation of m_rot
};

// VTABLE: LEGORACERS2 0x530edc
class cRegisterGoldenBrick : public cObjectFactory {
public:
	cRegisterGoldenBrick(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43b4b0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cGoldenBrick((sInitGoldenBrick*) p_desc); }
};

extern cRegisterGoldenBrick RegisterGoldenBrick; // 0x56cbd0

// The save game (gTheGameManager.m_pStoryManager) is Story Control.h cStoryManager; it keeps the bricks in m_tracked.
extern cObjectFactory* pRegisterGoldenBrick;

#endif // GOLDENBRICK_H
