#ifndef ICECRYSTAL_H
#define ICECRYSTAL_H

#include "Game Code/Weapons/Weapon.h"
#include "Engine/Core/Debug Handling.h"

// Unit 0x485a10 - 0x486a90: the ice crystal weapon (texture "game data\arctic\textures\icecrystal.tga",
// kind 9 at +0x180). Created directly, not through a factory: a cWeapon subclass with a ring of
// 16 shards, each a one-triangle primitive. The class layout is provisional.

// Two vectors (0x18 bytes). Arrays of them are built by the vector constructor iterator, so the
// default constructor is empty and out of line.
struct sIceVecPair {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sIceVecPair() {}
	Vector m_Position; // UNSURE-NAME
	Vector m_Attributes; // UNSURE-NAME
};

// The primitive header of a shard (D3D Renderer Setup.h cPolygon): the renderer reads type, blend mode,
// flags and texture.
// SIZE 0x10
struct sIceShardHead {
	// Header inline that cWeaponIcespikes' constructor calls: 0x485d00 stands in the flush after it, before GetObjectSize. A call
	// needs a body of about 200 to 290 IL (measured); the two stores are 36.
	// FUNCTION: LEGORACERS2 0x485d00
	sIceShardHead(int p_type)
	{
		m_Type = p_type;
		m_Flags = 0;
		// match-only DEAD-DEBUG-PAD: SIZE-FITTED, not evidence; only the inline size is known. Probably stands for
		// compiled-out validation of the polygon header, or for a larger real constructor (UNVERIFIED).
		if (0) {
			MyPrintf("polygon type %d, blend %d, flags %x, texture %d\n", m_Type, m_Blend, m_Flags, m_Texture);
			if (m_Type < 0 || m_Type > 7) {
				MyPrintf("bad polygon type %d\n", m_Type);
			}
			if (m_Texture < 0) {
				MyPrintf("polygon without texture, blend %d\n", m_Blend);
			}
			if (m_Blend < 0) {
				MyPrintf("bad polygon blend %d, type %d\n", m_Blend, m_Type);
			}
			if (m_Flags & 0x80) {
				MyPrintf("polygon with raw texture slot %d, type %d\n", m_Texture, m_Type);
			}
			if (m_Type >= 4 && m_Blend == 0) {
				MyPrintf("opaque screen polygon type %d, texture %d, flags %x\n", m_Type, m_Texture, m_Flags);
			}
		}
	}

	int m_Type;      // 0x00 ePrimType UNSURE-NAME
	int m_Blend;     // 0x04 eTransparencyType UNSURE-NAME
	short m_Flags;   // 0x08 UNSURE-NAME
	short m_pad0x0a; // 0x0a
	int m_Texture;   // 0x0c UNSURE-NAME
};

// A vertex of a shard's triangle: position, colour, texture coordinates. Overlays
// sIceShard::m_vertices, which is declared as sIceVecPair for its constructor iterator.
struct sIceVertex {
	Vector m_Pos;
	unsigned int m_Color;
	cTextureUV m_Uv;
};

// One of the 16 shards (0x84 bytes).
// SIZE 0x84
struct sIceShard {
	sIceShard() : m_Head(0) {}

	sIceShardHead m_Head;       // 0x00 UNSURE-NAME
	sIceVecPair m_Vertices[3];  // 0x10 three sIceVertex UNSURE-NAME
	Vector m_Centre;            // 0x58 pivot of the spin UNSURE-NAME
	char m_pad0x64[0x0c];       // 0x64
	Vector m_Velocity;          // 0x70 UNSURE-NAME
	float m_SpinSin;            // 0x7c sine of the spin step UNSURE-NAME
	float m_SpinCos;            // 0x80 cosine of the spin step UNSURE-NAME

	// UNSURE-NAME: invented helper name.
	sIceVertex* GetIceVertices() { return (sIceVertex*) m_Vertices; }
};

// Start shape of one shard: the centre offset (0, m_MaxHeight, 0), two outer vertices on a ring of
// radius m_ShardBaseRadius and a third on the half-radius ring.
struct sIceShardDirs {
	sIceShardDirs() {}

	Vector m_Centre; // 0x00 (named members: an array of Vector would need the vector constructor iterator)
	Vector m_Outer1; // 0x0c
	Vector m_Outer2; // 0x18
	Vector m_Inner;  // 0x24
};


// Values of cLegoWeapon::m_subState: the life of the spike after UseWeapon. UNSURE-NAME
enum eIceSpikeState {
	tIceSpikeStateStart = 1,
	tIceSpikeStateRising = 2,
	tIceSpikeStateHolding = 3,
	tIceSpikeStateMelting = 4,
	tIceSpikeStateShattered = 5
};

// SIZE 0x9f8
// VTABLE: LEGORACERS2 0x5337b4 cObject
// VTABLE: LEGORACERS2 0x533764 cMobilePhysics
class cWeaponIcespikes : public cWeapon {
public:
	static int m_PositionsSet; // PS2 cWeaponIcespikes::m_PositionsSet (0x5740a0)
	static sIceShardDirs m_ShardPositions[16]; // PS2 cWeaponIcespikes::m_ShardPositions (0x5741c0)
	static const float m_RiseTime; // PS2 cWeaponIcespikes::m_RiseTime (0x53373c)
	static const float m_HoldTime; // PS2 cWeaponIcespikes::m_HoldTime (0x533740)
	static const float m_MeltTime; // PS2 cWeaponIcespikes::m_MeltTime (0x533744)
	static const float m_ShatterTime; // PS2 cWeaponIcespikes::m_ShatterTime (0x533748)
	static const float m_MaxHeight; // PS2 cWeaponIcespikes::m_MaxHeight (0x53374c)
	static const float m_FudgeVertical; // PS2 cWeaponIcespikes::m_FudgeVertical (0x533750)
	static const float m_ShardSizeRandom; // PS2 cWeaponIcespikes::m_ShardSizeRandom (0x533754)
	static const float m_ShardVelMax; // PS2 cWeaponIcespikes::m_ShardVelMax (0x533758)
	static const float m_ShardMaxRot; // PS2 cWeaponIcespikes::m_ShardMaxRot (0x53375c)
	static const float m_ShardBaseRadius; // PS2 cWeaponIcespikes::m_ShardBaseRadius (0x533760)
	virtual int PreparePhysics(); // out of line (PS2)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponIcespikes(sInitLegoWeapon* p_desc); // 0x485c90
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact); // cMobilePhysics slot 0x34 only: MSVC enters it with this = the cMobilePhysics base (+0x58)

	void InitialiseObject();           // slot 4: 0x485d40
	int UpdateObject(float p_time);  // VTable0x18: slot 6: 0x486080
	void ShutDownObject();           // slot 7: 0x485f90
	int UpdatePhysics();              // slot 8: 0x486a70
	void Render();             // slot 12: 0x4864c0
	// FUNCTION: LEGORACERS2 0x485d20
	virtual int GetObjectSize() { return sizeof(*this); }
	// FUNCTION: LEGORACERS2 0x485d30 FOLDED
	virtual float GetTotalWeaponEffectTime() { return 1.0f; }
	virtual void ActivateWeapon(cLegoRacer* p_a); // 0x488b00 (not in this unit)
	virtual void UseWeapon();     // 0x485fb0
	virtual void DeactivateWeapon();     // 0x486030

	int DropASpike();
	void ShatterSpike();

	int m_TextureHandle;       // 0x194 UNSURE-NAME
	sIceShard m_Shards[16];    // 0x198 UNSURE-NAME
	float m_HeightOffset;      // 0x9d8 height above m_basePosition UNSURE-NAME
	Vector m_BasePosition;     // 0x9dc buried start position UNSURE-NAME
	Vector m_SpikePosition;    // 0x9e8 UNSURE-NAME
	int m_ShardColour;         // 0x9f4 fading vertex colour UNSURE-NAME
};

// 0x576f98 is LRMSG_HitIceSpike (Lego Object Messages.h).

struct sInitLegoWeapon;
extern sInitLegoWeapon DefaultLWIcespikesInit;

#endif // ICECRYSTAL_H
