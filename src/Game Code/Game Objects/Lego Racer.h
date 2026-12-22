#ifndef AISUPERVISOR_H
#define AISUPERVISOR_H

#include "Engine/Vehicles/AI System.h"

#include "Game Code/Game Control/Game Data.h"
#include "Engine/Render/Texture Blend.h"
#include "Game Code/AI/AI Common.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Game Objects/MagnaTrack.h"
#include "Engine/Physics/Physical Surface Properties.h"

class cSoundVoice;
class cAISupervisor;
class cKillSphereSupervisor;

inline int cAIWorld::TestPosition(Vector* p_pos)
{
	return ((cKillSphereSupervisor*) this)->TestPosition(*p_pos);
}

class cGeneralMobile;
class cCheckPointSupervisor;
class cCamera;
struct cCheckPointObjectInfo;

// Unit 0x4483b0 - 0x44b0d0: the abstract base of the AI driver objects (derived classes include
// the cBonusAIObject of 0x447190, vtables 0x5313c4 / 0x53175c / 0x53180c; its own vtable is
// 0x5318b0, shared slot 15 = 0x44a280). Together with the replay recorder cRacerGhostCar. All names
// are guesses.

// The object at 0x5544b4 (virtual 0x68 takes the data of a message, 0x6c nothing).
class cAIOverlay {
public:
	virtual void VTable0x00();
	virtual void VTable0x04();
	virtual void VTable0x08();
	virtual void VTable0x0c();
	virtual void VTable0x10();
	virtual void VTable0x14();
	virtual void VTable0x18();
	virtual void VTable0x1c();
	virtual void VTable0x20();
	virtual void VTable0x24();
	virtual void VTable0x28();
	virtual void VTable0x2c();
	virtual void VTable0x30();
	virtual void VTable0x34();
	virtual void VTable0x38();
	virtual void VTable0x3c();
	virtual void VTable0x40();
	virtual void VTable0x44();
	virtual void VTable0x48();
	virtual void VTable0x4c();
	virtual void VTable0x50();
	virtual void VTable0x54();
	virtual void VTable0x58();
	virtual void VTable0x5c();
	virtual void VTable0x60();
	virtual void VTable0x64();
	virtual void VTable0x68(void* p_data);
	virtual void VTable0x6c();
};

// Data of the "PLAYER WANTS WEAPON" message.
struct sAIMessage {
	void* m_pRacer;  // 0x00 the sender; UNSURE-NAME
	void* m_pPickup; // 0x04 the pickup that was hit, or 0; UNSURE-NAME
};

// 0x554484 is the cStoryManager (Story Control.h, used directly); 0x5544b4 Bonus Games Common.h's cBonusGameManager, viewed here.
class cBonusGameManager;
inline cAIOverlay* FUN_inline_AIOverlay() { return (cAIOverlay*) gTheGameManager.pBonusGameManager; }
// 0x56ec44 / 0x56ec48 / 0x56ec4c: the strongest sound being played, its volume and the object


// One recorded frame: a position and a packed rotation.
// SIZE 0x10
struct sAIReplayEntry {
	Vector m_Pos;       // 0x00
	cCompressedQuat m_Rot; // 0x0c
};

// Replay recorder: records 18000 positions, 0x10 bytes each (a position and a packed rotation)
// and plays them back. Created by cLegoRacer::CreateARacer (0x4487b0; 0x46538 bytes).
// SIZE 0x46538
class cRacerGhostCar {
public:
	cRacerGhostCar(unsigned int p_flags);              // 0x44a590
	void ResetGhostCar(cLegoRacer* p_object);       // restart
	void OverlayGhostDataForFrame(cLegoRacer* p_object);          // play back one frame
	void GenerateGhostDataForFrame();                           // record one frame
	void GhostLapChecker(int p_save);                 // finish recording

	int m_Playing;                          // 0x00 1 while a recording waits to be played; UNSURE-NAME
	int m_numRecorded;                      // 0x04 entries in the recording; UNSURE-NAME
	unsigned int m_Frame;                   // 0x08 frame counter; UNSURE-NAME
	unsigned int m_EntryIndex;              // 0x0c next entry to record or play; UNSURE-NAME
	unsigned int m_LastStep;                // 0x10 frames covered by the last entry (others cover 3); UNSURE-NAME
	sAIReplayEntry m_Entries[18000];  // 0x14
	Vector m_Pos;                           // 0x46514 position of the current frame; UNSURE-NAME
	Quaternion m_Rot;                       // 0x46520 rotation of the current frame; UNSURE-NAME
	int m_GhostMode;                        // 0x46530 eGhostMode; UNSURE-NAME
	int m_PartnerPlayer;                    // 0x46534 player whose ghost recorder receives the finished lap; UNSURE-NAME
};

class cInputDevice; // Input Device.h

// Material description of the shield (0x58 bytes; 0x4c04e0 sets the name).
struct sAIShieldName {
	void SetAnimName(const char* p_name) { ((cMaterial*) this)->SetAnimName((char*) p_name); } // 0x4c04e0 (Models.h)
};
struct sAIShieldDesc {
	int m_unk[27]; // 0x6c bytes; the name is copied to +0x4c (cMaterialProps)
};

// (0x45ba20 is cCinematicDirector::Instance, the singleton accessor)


// Member types of cLegoRacer with the inline constructors the original's constructor 0x4484b0 expands
// (members in the init list, the vptr stored after them, K1).
// The force-feedback record at +0x1ec: the sine-periodic force flag and the device (PS2 stores through the
// sub-object pointer, 0x445640). Its two inline members are defined in Lego Car.cpp, their only user.
struct sLegoCarForceFeedback {
	sLegoCarForceFeedback() : m_SinePlaying(0), m_pDevice(0) {}

	void SetLoad(float p_load, float p_speed);
	void SetRevs(float p_gear, float p_speed);

	int m_SinePlaying;      // 0x00 the sine-periodic force is on
	cInputDevice* m_pDevice; // 0x04 force-feedback device (the controller device when IsAForceFeedbackDevice)
};
// The vectors at +0x130 / +0x14c and the quaternions: assign them through an Vector& / Quaternion& cast (a user
// operator= changes the copy, 0x43e710).
// A vector cleared component-wise in an init list.
// A quaternion built from a vector part (copied whole from a temporary) and w (b49 (a)).
struct sAIQuat : public Quaternion {
	sAIQuat(const Vector& p_v, float p_w)
	{
		V = p_v;
		R = p_w;
	}
};

// The follow camera's state of the last frame (ProcessNormalRacerCamera), inside cLegoRacer at 0x168.
// SIZE 0x24
struct sRacerFollowCamera {
	Vector m_Delta;   // 0x00 eye - target of the last frame
	Vector m_Forward; // 0x0c last car forward not parallel to the lift vector
	Vector m_Eye;     // 0x18 last eye position ((0, 200, 0) at init)
};

// cRacerGhostCar::m_ghostMode (bits 3-4 of the ghost mode flags): 1 records a ghost, 2 plays it back. UNSURE-NAME
enum eGhostMode { tGhostModeRecord = 1, tGhostModePlayback = 2 };

// cLegoRacer::m_mode, named after the PS2 SetModeDriving / SetModeOnFoot / SetModeStanding and BeginCutScene that
// write it (the mech's 6..8 are Lego Mech Racer.cpp's eMechMode). UNSURE-NAME
enum eRacerMode {
	tRacerModeDriving = 1,
	tRacerModeOnFoot = 2,
	tRacerModeStanding = 4,
	tRacerModeCutScene = 5
};

// PLUS: a human in a walker: the turn follows the steering value (the boss turns 100 degrees a second whenever it is
// past 0.1, so a key's ramp down kept turning), up to this many times the boss's rate, at this pace at full turn
const float k_PlayedWalkerTurn = 1.0f;
const float k_PlayedWalkerCornerPace = 0.65f;

namespace PlusWalker
{
struct sModel;
}

// SIZE 0x1f4
// VTABLE: LEGORACERS2 0x5318b0
class cLegoRacer : public cObject {
public:
	// PS2 names the type; UNSURE-NAME: the enumerators are ours, from the .vag list LoadSounds fills m_sounds with.
	enum eRacerSounds { tSoundCheckpoint = 0, tSoundFinalLap = 1, tSoundWin = 2, tSoundLose = 3, tSoundGold = 4, tSoundCarBonus = 5 };
	static cLegoRacer* CreateARacer(int p_player); // 0x4487b0 (PS2 cLegoRacer::CreateARacer)
	static float m_CDMutedForFanfare; // PS2 cLegoRacer::m_CDMutedForFanfare (0x56ec44)
	static float m_CDOrigVolBeforeMute; // PS2 cLegoRacer::m_CDOrigVolBeforeMute (0x56ec48)
	static cLegoRacer* m_pCDMuteLastRacer; // PS2 cLegoRacer::m_CDMuteLastRacer (0x56ec4c)
	int IsControllerStillConnected(); // PS2 name (no PC body; return type not attested)
	int IsStealthy(); // 0x44b0a0
	virtual void InitialiseObject();                   // 0x448980
	virtual int UpdateObject(float p_time);          // VTable0x18: 0x448fc0
	virtual void ShutDownObject();                   // 0x448f40
	virtual void ProcessMessage(String24& p_name, void* p_data); // 0x44a280 (cObject slot 15): handle a message
	// FUNCTION: LEGORACERS2 0x4487a0
	virtual int GetObjectSize() { return sizeof(*this); }
	// position
	// FUNCTION: LEGORACERS2 0x445f10 FOLDED
	virtual Vector* GetPosition() { return &m_Position; }
	// rotation
	// FUNCTION: LEGORACERS2 0x445f20 FOLDED
	virtual Quaternion* GetOrientation() { return &m_Orientation; }
	virtual void SetPosition(const Vector& p_pos, int p_flag) = 0;
	virtual void SetOrientation(const Quaternion& p_rot, int p_flag) = 0;
	virtual void RepairRacer() = 0;
	virtual void HitThePits(float p_a) = 0; // (0x447c10 in cLegoNormalRacer: passed on to cLegoCar::NotifyPitFix)
	virtual void TurboBoost(float p_a) = 0; // (0x447bb0 in cLegoNormalRacer)
	virtual void SetDefaultMode() = 0;
	virtual void StopPlayerMoving(int p_flag) = 0;
	virtual void KillPlayerMotion() = 0;
	virtual void SetIgnorePlayerInputs(int p_flag) = 0; // VTable0x7c
	virtual void HitRacerWithWeapon(int p_a, float p_b, void* p_c) = 0;

	cLegoRacer(sInitLegoRacer* p_desc);

	int ProcessNormalRacerCamera(cCamera* p_camera, int& p_result, float p_distance, float p_height); // follow camera
protected:
	// protected: the .bss order of its RacerSoundNames needs the access letter I.
	void LoadSounds();
public:
	void SetRacerControl(int p_mode);
	void FreezePlayer(int p_flag);
	void ChangeCurrentMobile(cGeneralMobile* p_a, cGeneralMobile* p_b);
	cGeneralMobile* GetCurrentMobile() { return m_pCurrentMobile; }
	// UNSURE-NAME
	int GetPlayerId() const { return m_NetworkID; }
	int GetPlayerKind() const { return m_ControlType; }
	float GetRage() const { return m_Rage; }
	void StartSequenceInitiated();
	void UpdateRage(float p_time);
	void CheckRage(float p_time);
	void BeginCutScene();
	void EndCutScene();
	cControlData* GetControlData(int p_flag);            // PS2 cControlData* (HIGH)
	sEdgeControlData* GetEdgeControlData(int p_flag); // PS2 sEdgeControlData* (HIGH)
	void SetIgnoreControllerInputs(int p_flag);
	int GetCinematicInterestRating();
	void RemoveSounds();
	void PlaySound(eRacerSounds p_index) const;
	void SetForcedTexture(const cTextureBlend* p_texture);
	void SetForcedMaterial(int p_value);
	void ResetForcedTexture();
	void ResetForcedMaterial();
	void InitialiseShield();
	void ShutdownShield();
	void UpdateShield();
	void TriggerShield(float p_unused);
	int CanHaveShield();
	// PLUS: a human in the Mars boss mech or Berg (/playas); the original only has computer drivers in them
	int IsPlayedWalker()
	{
		return m_ControlType == tRacerControlHuman
			&& (m_RacerType == tRacerTypeMarsBoss || m_RacerType == tRacerTypeArcticBoss);
	}
	// PLUS: in the car (not on foot), or a played walker that is not in a cut scene
	int IsDriving() { return m_Mode == tRacerModeDriving || (IsPlayedWalker() && m_Mode != tRacerModeCutScene); }
	cControlData GetWalkerInput(); // PLUS: the frame's input of a walker, empty while a played one is held
	void UpdatePlayedWalker();     // PLUS: what cLegoNormalRacer does for a car's driver: fire, fall off the world
	// Inline getters: other units read the fade value and the shield fade through these.
	float FUN_inline_GetFadeValue() { return m_FadeValue; }
	Quaternion& FUN_inline_GetTilt() { return m_Tilt; } // wheelie tilt
	float FUN_inline_GetShieldFade() { return m_ShieldFade; }
	float FUN_inline_GetRageBoost() { return m_RageBoost; }
	float FUN_inline_GetTorqueScale() { return m_TorqueScale; }
	int FUN_inline_IgnoresController() { return m_RacerFlags & 1; }
	int FUN_inline_IsOnMagnaTrack() { return m_RacerFlags & 4; }
	cRacerGhostCar* FUN_inline_GetGhostCar() { return m_pGhostCar; }
	// Ticks one countdown timer: returns 1 when it ran out.
	int FUN_inline_CountDown(float& p_timer, float p_dt)
	{
		if (p_timer > 0.0f) {
			p_timer = p_timer - p_dt;
			if (p_timer < 0.0f) {
				p_timer = 0.0f;
				return 1;
			}
		}
		return 0;
	}

	int m_RacerID;                          // 0x58 player index; PS2 sInitRacerData::RacerID
	int m_NetworkID;                        // 0x5c network player id; PS2 sInitRacerData::NetworkID
	int m_PhysicsGroup;                     // 0x60 physics group given to the car, driver figure and detached bricks; UNSURE-NAME
	int m_RacerType;                        // 0x64 eRacerType; PS2 sInitRacerData::RacerType
	int GetRacerControl() { return m_RacerControl; }
	int m_RacerControl;                     // 0x68 who drives now (eRacerControl); PS2 SetRacerControl(int) writes it
	int m_ControlType;                      // 0x6c who drives according to the race setup (eRacerControl); PS2 sInitRacerData::ControlType
	float m_FadeValue;                      // 0x70 fade of the car and driver models (ghost playback writes 1.0 / 0.75); UNSURE-NAME
	float m_WheelUpgrade;                   // 0x74 copied to cLegoCar::m_gripBonus; UNSURE-NAME
	float m_ShieldUpgrade;                  // 0x78 shield upgrade: above 0 allows a shield in adventure mode; PS2 sInitRacerData::ShieldUpgrade
	float m_EngineUpgrade;                  // 0x7c engine upgrade: scales the AI and car speed; PS2 sInitRacerData::EngineUpgrade
	int m_RenderInAllCameras;               // 0x80 the racer models render in all cameras; UNSURE-NAME
	cCamera* m_pRenderCamera;                // 0x84 the only camera to render in when m_renderInAllCameras is 0; UNSURE-NAME
	cAISupervisor* m_pAiSupervisor;          // 0x88 the track's AI supervisor; UNSURE-NAME
	cObject* m_pAiObject;                    // 0x8c AI driver registered with the supervisor, owned by the racer; UNSURE-NAME
	String24 m_AiObjectClass;               // 0x90 class name passed to RegisterObject to create m_aiObject; UNSURE-NAME
	cCamera* m_pCamera;                      // 0xa8 the racer's follow camera; UNSURE-NAME
	int m_SnapCamera;                       // 0xac the next camera update jumps to the target without smoothing; UNSURE-NAME
	cControlData m_ControlData;                // 0xb0 controller input of the frame; UNSURE-NAME
	sEdgeControlData m_EdgeControlData;     // 0xb4 edges of m_controlData; UNSURE-NAME
	cControlData m_AiControlData;              // 0xc4 input produced by the AI; UNSURE-NAME
	sEdgeControlData m_AiEdgeControlData;   // 0xc8 edges of m_aiControlData; UNSURE-NAME
	unsigned int m_RacerFlags;              // 0xd8 bits: 1 ignore the controller, 2 set by tornado / disk hits, 4 on magnet track, 0x100 look-back camera, 0x200 played walker held (PLUS); UNSURE-NAME
	int m_Mode;                             // 0xdc eRacerMode (bosses use their own values); UNSURE-NAME
	int m_ModeBeforeCutScene;               // 0xe0 m_mode saved by BeginCutScene; UNSURE-NAME
	sPhysicalSurfaceProps m_Surface;                     // 0xe4 the surface under the racer; UNSURE-NAME
	cMagnaTrack m_MagnaTrack;               // 0xf8 magnet track state; UNSURE-NAME
	float m_GripLoss;                       // 0x110 loss of wheel grip, 0 - 1, fades out (set by the tornado); UNSURE-NAME
	int m_unk0x114;                    // 0x114
	int m_unk0x118;                    // 0x118
	cRacerGhostCar* m_pGhostCar;             // 0x11c ghost recorder / player; UNSURE-NAME
	cCheckPointObjectInfo* m_pRaceProgress;  // 0x120 lap and checkpoint progress; UNSURE-NAME
	float m_StartBoost;                     // 0x124 start-line boost power; UNSURE-NAME
	float m_TorqueScale;                    // 0x128 scales engine and brake torque (catch-up); UNSURE-NAME
	float m_CameraFov;                      // 0x12c smoothed field of view of the wide angle camera; UNSURE-NAME
	Vector m_PositionOffset;                // 0x130 added to the car / figure position to give m_position (wheelie); UNSURE-NAME
	sAIQuat m_Tilt;                // 0x13c
	Vector m_Position;                // 0x14c
	sAIQuat m_Orientation;                // 0x158
	sRacerFollowCamera m_FollowCamera; // 0x168
	int m_unk0x18c;                    // 0x18c
	float m_Rage;                           // 0x190 rage, 0 - 1; UNSURE-NAME
	float m_RageBoost;                      // 0x194 rage boost in effect: 0.25, 0.5 from a full bar, 0 off; UNSURE-NAME
	float m_RageRequested;                  // 0x198 the rage button is held this frame; UNSURE-NAME
	float m_HitTimer;                       // 0x19c seconds since a weapon hit during which further hits are ignored; UNSURE-NAME
	float m_WeaponFiredTimer;               // 0x1a0 seconds the fired weapon keeps the racer interesting to the cine camera; UNSURE-NAME
	float m_PitTimer;                       // 0x1a4 same for a pit stop; UNSURE-NAME
	float m_ShieldTime;                     // 0x1a8 seconds the shield is still up; UNSURE-NAME
	float m_ShieldDuration;                 // 0x1ac total time of the current shield; UNSURE-NAME
	float m_ShieldFade;                     // 0x1b0 value given to the shield animator, ramps the shield in and out; UNSURE-NAME
	int m_ShieldTexture;                    // 0x1b4 shield texture, -1 = no shield; UNSURE-NAME
	int m_ShieldMaterial;                   // 0x1b8 shield material; UNSURE-NAME
	int m_TopDownView;                      // 0x1bc top-down cheat: the overhead camera is active (off under reverb areas and magnet track); UNSURE-NAME
	int m_TopDownSwitchCount;               // 0x1c0 frames the condition has disagreed with m_topDownView; UNSURE-NAME
	cTextureBlend m_ForcedTexture;          // 0x1c4 forced (shield) texture, applied to the model with m_forcedMaterial
	int m_ForcedMaterial;                    // 0x1cc
	cSoundVoice* m_Sounds[6];               // 0x1d0 indexed by eRacerSounds; UNSURE-NAME
	cGeneralMobile* m_pCurrentMobile;        // 0x1e8 the current mobile (ChangeCurrentMobile)
	sLegoCarForceFeedback m_ForceFeedback;  // 0x1ec force feedback state; UNSURE-NAME
	// PS2 cLegoRacer::HasAIReachedTarget() (dead-stripped on PS2, no PC body); int as the AI objects' own
	// HasAIReachedTarget (Berg AI.h, Car AI.h).
	int HasAIReachedTarget();
};

// Concrete AI object classes made by cLegoRacer::CreateARacer (0x4487b0) (0x4472c0 is Lego Normal Racer.h cLegoNormalRacer; the other two are
// cluster ci-ui's (g12 / g22) AI classes: placeholders of the right size).
// The big stompy mech racer (unit 0x445bd0, Lego Mech Racer.cpp / Lego Mech Racer.h): the AI object of the "BIG STOMPY MECH RACER" (vtable 0x53175c).
// SIZE 0x228 (0x445ef0)
class cMechBody;
class cAnimMaster; // Anim Master.h
// VTABLE: LEGORACERS2 0x53175c
class cLegoMechRacer : public cLegoRacer {
public:
	void ModeJumping(float p_time); // empty on PC (Lego Mech Racer.cpp; folded into the shared ret 4 at 0x4ef550)
	cLegoMechRacer(sInitLegoRacer* p_desc);        // 0x445ef0
	virtual void InitialiseObject();                   // 0x445f40
	virtual int UpdateObject(float p_time);          // VTable0x18: 0x4461e0
	virtual void ShutDownObject();                   // 0x446180
	// FUNCTION: LEGORACERS2 0x445f30 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void SetPosition(const Vector& p_pos, int p_flag); // 0x446640
	virtual void SetOrientation(const Quaternion& p_rot, int p_flag); // 0x43e710 (folded with the 0x43e0e0 class's)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RepairRacer() {}
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void HitThePits(float) {}
	virtual void TurboBoost(float p_a); // out of line empty (PS2)
	virtual void SetDefaultMode();                     // 0x4463b0
	virtual void StopPlayerMoving(int p_flag); // out of line empty (PS2)
	virtual void KillPlayerMotion(); // out of line empty (PS2)
	virtual void SetIgnorePlayerInputs(int p_flag);           // VTable0x7c: 0x446630
	virtual void HitRacerWithWeapon(int p_a, float p_b, void* p_c); // 0x4466b0

	// Run animation scale (PS2 cLegoMechRacer statics, the Lego Mech Racer.cpp dead-data list; Lego Mech Racer.cpp)
	static const float m_MinRunScale;
	static const float m_MaxRunScale;
	static const float m_RunScaleAddition;
	static const float m_IdleToRunFade;

	void ChangeMechMode(int p_mode);
	void InitModeStanding();
	void ModeStanding(float p_time);
	void InitModeRunning(); // PS2 name
	void ModeRunning(float p_time);
	void InitModeJumping();
	void SetupFootsteps();
	void SetupPlusFootsteps(const PlusWalker::sModel& p_model); // PLUS
	void ShutdownFootsteps();

	cMechBody* m_pBody;                      // 0x1f4 the walking body; UNSURE-NAME
	cAnimMaster* m_pAnim;                    // 0x1f8 the body's animation master; UNSURE-NAME
	int m_IdleAnimID;                       // 0x1fc IDLE_LOOP animation; UNSURE-NAME
	int m_unk0x200;                  // 0x200
	int m_RunAnimID;                        // 0x204 SUPERRUN_LOOP animation; UNSURE-NAME
	char m_unk0x208[0x214 - 0x208];  // 0x208
	Vector m_unk0x214;                // 0x214
	float m_RunScale;                       // 0x220 playback speed of the run animation; UNSURE-NAME
	float m_RunBlend;                       // 0x224 idle to run blend, 0 - 1; UNSURE-NAME
};

// 0x43e0e0 is Lego Berg Racer.h's cLegoBergRacer (the Berg).

// The preallocated descriptions and the objects of the players.
// 0x5544dc is CinematicDirector.h's int array.
inline cObject** FUN_inline_AIPlayers() { return (cObject**) gTheGameManager.pCameras; }

#endif // AISUPERVISOR_H
