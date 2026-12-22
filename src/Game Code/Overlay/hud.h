#ifndef HUD_H
#define HUD_H

class cSoundVoice;

#include "Engine/Objects/GenMobile.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Core/Vec2.h"


// The global game state at 0x53e3c0 (sRaceData): Terrain.h.



// Text scanning helpers (unit 0x45dc90).

// In-race heads-up display (0x42dd50 - 0x4334a0): the HUD object (strings "HUD %d", "%d/%d"), the
// HUD manager that creates one HUD per player ("HUD 0", "HUD 1") and the 3D arrow object. All class
// names are guesses. The Game Manager members the HUD reads (gpRaceData sRaceData, gpGameData
// sGameData, 0x554474 Race Manager, 0x554484 cStoryManager, 0x554488 sprite table, 0x5544a4
// cWeaponsManager, 0x5544b0 chat box, 0x5544b4 cBonusGameManager, 0x5544c4 font holder): Game Data.h.

enum eHUDMode { HUDModeRace = 0, HUDModeBonusGame = 1, HUDModeNeitherRaceNorBonusGame = 2 };

class cGreenHudArrowThing;
// The "HUD Manager" (0x3f4 bytes, ctor 0x432e40), built from a description with one more field. PS2 name; the head
// is the base, as in PS2 sInitAmbientLight.
struct sInitHUDManager : public sInitCObject {
	sInitHUDManager(const sInitCObject& p_head, int p_mode) : sInitCObject(p_head), m_Mode(p_mode) {}

	int m_Mode;               // 0x34
};
class cHUDManager;

// HUD element layout read from "HUD Positions<split><language>.txt". Embedded in cHUDManager at 0x64.
// The name is a guess.
// SIZE 0x36c
class cHUDPositions {
public:
	void InitialiseHUDPositions();
	void GetHUDPosFileName(sFileName& p_name);
	void ReadHUDPositionsFromFile(const sFileName& p_name);
	float ConvertStringToFloat(const char* p_str); // parse a decimal number (does not use this)
	sPoint* GetHUDPosition(int p_index);

	sPoint Pos[0x49]; // 0x000
	int Flag[0x49];    // 0x248 set when the line has a "POS" token
};

// The progress record of a racer is CheckPoint.h's cCheckPointObjectInfo (the table is the
// cCheckPointSupervisor at +0x64 of the Race Manager).
struct cCheckPointObjectInfo;
typedef cCheckPointObjectInfo sHudRacer;

class cLegoRacer;
class cLegoWeapon;

// A screen position as plain floats (sPoint's default constructor is a call).
// FloatToInt (fistp with the current rounding mode): maths.h.

// A float passed through a by-value float parameter of an inlined function (exists only for the build to match).
// UNSURE-NAME: invented helper name.
inline float PassFloat(float p_f)
{
	return p_f;
}

// Shows or hides an object: its RenderSleep bit.
// UNSURE-NAME: invented helper name.
inline void SetObjectVisible(cObject* p_object, int p_visible)
{
	p_object->GetControl().SetRenderSleep(p_visible == 0);
}

// 3D arrow object ("%s CPArrow"), a cGeneralMobileFadable (GenMobile.h) with a particle / effect handle.
// SIZE 0x194
// VTABLE: LEGORACERS2 0x530830 cObject
// VTABLE: LEGORACERS2 0x5307e0 cMobilePhysics
class cGreenHudArrowThing : public cGeneralMobileFadable {
public:
	// FUNCTION: LEGORACERS2 0x42f140
	cGreenHudArrowThing(eObjType p_type, sInitGeneralMobile* p_desc)
		: cGeneralMobileFadable(p_type, p_desc), OnTop(0), MaterialIndex(-1)
	{
	}

	void InitialiseObject();  // 0x433160
	void ShutDownObject();  // 0x4332b0
	void Render();   // 0x4332d0
	void SetZTesting(int p_a);

	int MaterialIndex; // 0x18c
	int OnTop; // 0x190
};

// UNSURE-NAME: invented helper name.
inline void SetArrowCamera(cGreenHudArrowThing* p_arrow, int p_visible, cCamera* p_camera)
{
	p_arrow->m_pRenderCam = p_camera;
	p_arrow->m_RenderInAllCameras = p_visible;
}


// The HUD object, one per player. SIZE 0x208.
// PS2 eHUDState (cHUD::HudState).
enum eHUDState {
	HUDStateOff = 0,
	HUDStateFadeUp = 1,
	HUDStateStartRace = 2,
	HUDStateNormal = 3,
	HUDStateFinished = 4,
	HUDStateWaitForPress = 5,
	HUDStateReplay = 6,
	HUDStateInactive = 7
};

// The description of one HUD (PS2 sInitHUD: cHUD::cHUD(sInitHUD*), hud.cpp HIGH). No PS2 layout; the head is the base as
// in PS2 sInitAmbientLight (DWARF) and every other sInitX here.
// SIZE 0x38
struct sInitHUD : public sInitCObject {
	sInitHUD(const sInitCObject& p_head, cHUDManager* p_owner) : sInitCObject(p_head), m_pOwner(p_owner) {}

	cHUDManager* m_pOwner; // 0x34
};

// VTABLE: LEGORACERS2 0x530788
class cHUD : public cObject {
public:
	cHUD(sInitHUD* p_desc); // 0x42dfa0
	~cHUD();                   // 0x42e060, deleting destructor 0x42e040

	void InitialiseObject();          // 0x42e070: build the HUD (4289 bytes)
	int UpdateObject(float p_time); // VTable0x18: 0x430300: update (1145 bytes)
	void ShutDownObject();          // 0x42f3f0: shut down
	// FUNCTION: LEGORACERS2 0x4472f0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50: 0x4472f0 (shared with another class of size 0x208)

	void StartHUD(cLegoRacer* p_car); // 0x42f490: attach to a car
	void EndHUD();               // 0x42f600
	void SetOverlayCameraType(int p_value);    // 0x4302c0
	void SetUpCarUpgrades();               // 0x430090: show the lap / position text of all three players
private: // the access letter is part of its static's .bss key
	int UpdateLap();                // 0x4309c0

public:
	void UpdateMap();               // 0x42d6e0, not in this unit
	void UpdateRaceTimes();               // 0x430ad0
	void UpdateBonusTimer();               // 0x430b80
	void UpdateRecordLapDisplay(float p_time);   // 0x430bf0
	void SetRecordText();               // 0x430d20
	void UpdateNetworkRaceResultsText();               // 0x4307a0: name and time of every finisher
	void UpdateRacePosition();               // 0x430ee0
	void UpdateSpeedo();               // 0x430f60
	void UpdateCPArrow(float p_time);   // 0x4310a0 (3660 bytes): move the arrow
	void UpdateRageGauge(float p_time);   // 0x431f10 (723 bytes)
	void UpdateWeaponIcon(float p_time);   // 0x432310 (1435 bytes)
	void SetUpHUD();               // 0x42f620 (2662 bytes)
	void UpdateStealWeaponIcons();               // 0x4328d0 (517 bytes)
	void UpdateTarget();               // 0x432ae0 (327 bytes)
	int CalcScreenPosOfObject(cObject* p_object, sPoint& p_screen, float& p_distance); // 0x432c30 (345 bytes): project an object to the screen
	void UpdateGoldenBrick();               // 0x4321f0
	void ClearHUD();               // 0x432d90
	float CalcCountDownTimeForWeapon(cLegoWeapon* p_weapon);  // 0x432260
	float CalcPulseTimeForWeapon(cLegoWeapon* p_weapon);  // 0x4322a0
	int GetSTNDTHTextID(int p_a);         // 0x432e00

	eHUDState HudState;        // 0x58 PS2 HudState
	float Timer;            // 0x5c time in the current state
	class cHUDManager* m_manager; // 0x60
	cLegoRacer* pRacer;         // 0x64 the car this HUD follows
	sHudRacer* pCPObjectInfo;       // 0x68
	cCamera* pCamera;         // 0x6c the camera of the car
	cTextString* pStrings[0x11];    // 0x70
	cOverlay* pOverlays[0x3b]; // 0xb4
	cGreenHudArrowThing* pCPArrow;         // 0x1a0
	float ArrowTimer;           // 0x1a4 timer / bob phase of the arrow
	int ArrowMode;             // 0x1a8
	Vector ArrowVel;           // 0x1ac velocity of the arrow
	int ArrowCPIndex;             // 0x1b8
	float RageValue;           // 0x1bc
	float RecordTime;           // 0x1c0
	float NewRecordTimer;           // 0x1c4
	float WeaponTimer;           // 0x1c8 time in the place display state
	float WeaponCountDownTimer;           // 0x1cc
	int WeaponMode;             // 0x1d0 state of the place display (-1: idle)
	int LastWeaponID;             // 0x1d4
	int NumWeaponsCycled;             // 0x1d8
	float WeaponsCycleChangeTime;           // 0x1dc
	float CountDownTime;           // 0x1e0
	int WeaponTimerCount;             // 0x1e4
	float PulseTime;           // 0x1e8
	float InvPulseTime;           // 0x1ec
	int PulseCount;             // 0x1f0
	float CurrentSpeed;           // 0x1f4
	float SchmittTimer;           // 0x1f8
	cSoundVoice* m_pSFXPowerSpin;    // 0x1fc sound playing for this HUD
	float m_ScreenProjectionScaleX;           // 0x200
	float m_ScreenProjectionScaleY;           // 0x204
};


// The HUD manager (the Game Manager's 0x88 "HUD Manager" = gTheGameManager.m_pHUDManager, Game Data.h), creates
// one cHUD per player ("HUD %d"); also holds the layout table and the map projection (HUD Map.cpp).
// SIZE 0x3f4
// VTABLE: LEGORACERS2 0x530940
class cHUDManager : public cObject {
public:
	cHUDManager(sInitHUDManager* p_desc); // 0x432e40 (the int at +0x34 of the description goes to 0x3d0)
	~cHUDManager();                   // 0x432eb0, deleting destructor 0x432e90

	void InitialiseObject(); // 0x432ec0: create the HUDs
	void ShutDownObject(); // 0x433000
	// FUNCTION: LEGORACERS2 0x432e80
	virtual int GetObjectSize() { return sizeof(*this); }

	void CalcMapParameters();               // 0x42d270, not in this unit
	void CalcMapPosition(Vector& p_pos, sPoint& p_out); // 0x42d5f0 (HUD Map.cpp)
	void GetHUDForRacer(cLegoRacer* p_car); // 0x433050: attach the first HUD of type 7 to a car
	void ClearAllHUDs();               // 0x433090
	void SetHUDArrowEnabled(cLegoRacer* p_car, int p_flag); // 0x4330c0
	void NotifyBonusHasBeenAwarded();               // 0x433130

	// UNSURE-NAME: invented helper name.
	void RotateToMap(float p_x, float p_y, float p_z, sPoint* p_out)
	{
		sPoint p;
		p.m_X = p_x;
		p.m_Y = p_z;
		p -= MapOrigin;
		// Every product bracketed once (natural style, not a device; was mis-tagged DOUBLE-PAREN).
		p_out->m_X = (p.m_X * CosTheta) + (p.m_Y * SinTheta);
		p_out->m_Y = (p.m_X * SinTheta) - (p.m_Y * CosTheta);
	}

	cHUD* pHUDs[2];            // 0x58
	int NumHUDs;                // 0x60
	cHUDPositions HUDPositions;  // 0x64
	sPoint* GetHUDPosition(int p_index) { return HUDPositions.GetHUDPosition(p_index); } // hud.cpp + HUD Map.cpp copies. UNSURE-NAME
	eHUDMode HUDMode;        // 0x3d0 (nonzero: front-end use, no race HUD)
	float CosTheta;           // 0x3d4
	float SinTheta;           // 0x3d8
	sPoint MapOrigin;             // 0x3dc PS2 DWARF: sPoint MapOrigin
	sPoint MapSize;               // 0x3e4 PS2 DWARF: sPoint MapSize
	float MapScaleX;             // 0x3ec
	float MapScaleY;             // 0x3f0
};

#endif // HUD_H
