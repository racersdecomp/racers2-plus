#ifndef PICKUPMANAGER_H
#define PICKUPMANAGER_H

#include "Engine/Render/Renderer.h"

#include "Game Code/Foyer/foyer.h"
#include "Engine/Render/Particles.h"

// Unit 0x48fd30 - 0x491800: the pickup manager (category 7 object, 0x498 bytes, vtable 0x534150).
// It creates the pickups of a race (see 0x490290), hands them out to racers (0x4905a0 picks a type
// at random with the per-position weights of 0x4906f0) and owns two glow effects drawn around
// them: the "pickup band"/"pickup shell" ring (cWeaponPickupBandRenderer, 0x5341b8) and the "bonus game pickup"
// sprite (cBonusPickupRenderer, 0x5341a4). All names are guesses from behaviour; the member names of the two renderers and the
// manager's pickup list are UNSURE-NAME.

class cWeaponsManager;
class cWeaponPickup;
class cBonusPickup;

// The weapons the manager owns are cLegoWeapon (Lego Weapons.h; m_kind the kind 1 - 7, m_state eWeaponState, tWeaponStateReleased = used up).
class cLegoWeapon;

// PS2 name; one probability per weapon kind.
struct sLegoWeaponProbSpread {
	float m_Prob[7];
};

class cLegoRacer;

// The "pickup band" / "pickup shell" glow (a PS2 cEffectRenderer).
// SIZE 0xd8
// VTABLE: LEGORACERS2 0x5341b8
class cWeaponPickupBandRenderer : public cEffectRenderer {
public:
	cWeaponPickupBandRenderer() : m_BandMaterialId(-1), m_BandTextureId(-1), m_pBandGroup(0), m_ShellMaterialId(-1), m_ShellTextureId(-1), m_pShellGroup(0) {}

	virtual void Initialise();             // 0x490830: load the textures
	virtual int Update();              // 0x490e50
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Render() {}               // 0x4038d0
	virtual void RenderDirectly(void* p_object); // 0x491040: draw
	virtual void Shutdown();             // 0x490dc0: shut down

	// Two rings of the same shape: the band (material, texture, angle ... at 0x08) and the shell
	// (the same fields at 0x70). The euler angles turn by the speed each update, the colour is
	// looked up from the angle.
	int m_BandSegments;                         // 0x04 segments of the band
	int m_BandMaterialId;                         // 0x08 band material
	int m_BandTextureId;                         // 0x0c band texture
	int m_BandHue;                         // 0x10 hue angle, 0x1680000 = a full turn
	int m_BandHueSpeed;                         // 0x14 its speed
	Vector m_BandAngles;                       // 0x18 euler angles
	Vector m_BandAngleSpeed;                       // 0x24 their speed
	Matrix m_BandMatrix;                   // 0x30
	cRenderGroup* m_pBandGroup;                 // 0x54
	cMaterial* m_pBandMaterial;               // 0x58 the band's material
	sColour m_BandColour;        // 0x5c colour of the band
	float m_BandBrightness;                       // 0x6c brightness of the band's colour
	int m_ShellMaterialId;                         // 0x70 shell material
	int m_ShellTextureId;                         // 0x74 shell texture
	int m_ShellHue;                         // 0x78 hue angle
	int m_ShellHueSpeed;                         // 0x7c its speed
	Vector m_ShellAngles;                       // 0x80 euler angles
	Vector m_ShellAngleSpeed;                       // 0x8c their speed
	Matrix m_ShellMatrix;                   // 0x98
	cRenderGroup* m_pShellGroup;                 // 0xbc
	cMaterial* m_pShellMaterial;               // 0xc0 the shell's material
	sColour m_ShellColour;        // 0xc4 colour of the shell
	float m_ShellBrightness;                       // 0xd4 brightness of the shell
};

// The "bonus game pickup" sprite.
// SIZE 0x9c
// VTABLE: LEGORACERS2 0x5341a4
class cBonusPickupRenderer : public cEffectRenderer {
public:
	cBonusPickupRenderer() : m_MaterialId(-1), m_TextureId(-1), m_pGroup(0) {}

	virtual void Initialise();             // 0x491220
	virtual int Update();              // 0x4914b0
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Render() {}               // 0x4038d0
	virtual void RenderDirectly(void* p_object); // 0x491650
	virtual void Shutdown();             // 0x491460

	int m_MaterialId;                         // 0x04
	int m_TextureId;                         // 0x08
	int m_Angle;                           // 0x0c fixed point angle, 0x1680000 = a full turn
	int m_AngleSpeed;                      // 0x10
	Vector m_Rot;                           // 0x14
	Vector m_RotSpeed;                      // 0x20
	Matrix m_MatrixA;                   // 0x2c
	Matrix m_MatrixB;                   // 0x50
	cRenderGroup* m_pGroup;                 // 0x74
	cMaterial* m_pMaterial;               // 0x78 material
	sColour m_ColourA;                 // 0x7c
	sColour m_ColourB;                 // 0x8c
};

// An item and the racer it was given to (0x490170).
struct sPickupPair {
	cLegoWeapon* m_pItem;  // 0x00
	cLegoRacer* m_pOwner;     // 0x04
};

// PS2 sInitWeaponsManager (cWeaponsManager::cWeaponsManager(sInitWeaponsManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitWeaponsManager : public sInitCObject {
	sInitWeaponsManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// SIZE 0x498
// VTABLE: LEGORACERS2 0x534150
class cWeaponsManager : public cObject {
public:
	cWeaponsManager(sInitWeaponsManager* p_desc);
	virtual ~cWeaponsManager();

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	void ProcessMessage(String24& p_name, void* p_data); // event handler
	// FUNCTION: LEGORACERS2 0x48fe60
	virtual int GetObjectSize() { return sizeof(*this); }

	void RegisterPickup(cWeaponPickup* p_pickup);
	int GiveRacerAWeapon(cLegoRacer* p_racer);
	int RacerDemandsAWeapon(cLegoRacer* p_racer, int p_type);
	cLegoWeapon* DoesRacerHaveAWeapon(cLegoRacer* p_racer); // PS2 signature
	void WeaponIsActive(cLegoWeapon* p_item, cLegoRacer* p_racer);
	void WeaponIsInactive(cLegoWeapon* p_item, cLegoRacer* p_unused);
	void WeaponIsStolen(cLegoWeapon* p_item, cLegoRacer* p_unused);
	// PS2, unreferenced (dead-stripped there, no PC code found): complete PS2 member set.
	void RemoveWeaponFromActiveList(cLegoWeapon* p_weapon);
	void GiveRacerStolenWeapon(cLegoWeapon* p_item, cLegoRacer* p_racer);
	void CreateAllWeaponsForThisGame();
	void DestroyAllWeaponsForThisGame();
	int WeaponBlackBoxAllocator(cLegoRacer* p_racer);
	void WeaponInstantAllocator(cLegoRacer* p_racer, int p_type);
	void FindProbabilitySpread(sLegoWeaponProbSpread& p_out, cLegoRacer* p_racer);
	void DeActivateAllWeapons();
	void RenderPickupBand(cWeaponPickup* p_object);
	void RenderBonusPickup(cBonusPickup* p_object);

	int m_Count;                   // 0x58
	cLegoWeapon* m_Items[80];      // 0x5c
	int m_PairCount;               // 0x19c
	sPickupPair m_Pairs[16];       // 0x1a0
	cWeaponPickupBandRenderer m_PickupBandFx;              // 0x220
	cBonusPickupRenderer m_BonusPickupFx;              // 0x2f8
	int m_PickupCount;                // 0x394
	cWeaponPickup* m_Pickups[64];  // 0x398
	// PORT: the original's table ends at 16 entries, unchecked, and 42 weapons exist: the 17th overwrote m_PickupBandFx.
	// The rest sit here so the offsets above stay the original's (tools/rtobjects.txt compares by offset).
	sPickupPair m_MorePairs[80 - 16]; // as many as m_Items in all

	// PORT: entry i of the table of active weapons.
	sPickupPair& Pair(int i) { return i < 16 ? m_Pairs[i] : m_MorePairs[i - 16]; }
};

// The weapon event names 0x576f80 / 0x576ff8 / 0x577010: Lego Object Messages.h.

#endif // PICKUPMANAGER_H
