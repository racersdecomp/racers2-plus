#ifndef CUTSCENE_H
#define CUTSCENE_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Terrain/Terrain.h"

class cSoundVoice;

// Unit 0x47ee30 - 0x480360: cEventList, a scripted cutscene. It is parsed from a script into a time line of up
// to 256 events, drives up to 12 actors, 8 named sounds and two spline linkers, and can pause for a yes/no
// question or the Sparky menu. Loaded lists are kept in a global table and found by script name.

class cLegoRacer;
class cSpline;
class cGeneralMobile;
class cScriptedEvent;
class cScriptActor;
class cFoyerStartPos; // foyer.h: script position marker (Scripted Events.h)
class cSplineLinker;

// Four ints cleared from the last to the first (0xa2c - 0xa38 of cEventList).
struct sCutsceneZero4 {
	sCutsceneZero4() { FUN_inline_Clear(); }

	// A member rather than loose stores, so the stores may alias the caller's own member stores.
	void FUN_inline_Clear()
	{
		m_I[3] = 0;
		m_I[2] = 0;
		m_I[1] = 0;
		m_I[0] = 0;
	}

	int m_I[4];
};

// One named sound of the script, 0xa8 bytes (Script Parsing.cpp KeywordSetSound fills it in).
// SIZE 0xa8
struct sCutsceneSlot {
	sCutsceneSlot() : m_Looped(0) {}

	String24 m_Name;     // 0x00
	sFileName m_File;   // 0x18
	cObject* m_pObj;     // 0x98 the object the sound is attached to (the event list itself if none)
	int m_HasObj;       // 0x9c
	int m_Looped;       // 0xa0
	cSoundVoice* m_pSound; // 0xa4 from the sound manager's slot 0x44
};

// The state object at 0x554470: cSecondaryManager (Secondary Manager.h).

// gTheGameManager.m_pNPCTextManager: cNPCTextManager (Bonus Games Common.h). gTheGameManager.m_pFoyerManager: cFoyerManager (Hotspots.h).

// cScriptActor::m_Speed: Script Actor.h.
extern const float g_eventPreRollTime; // UNSURE-NAME
extern const float g_fastForwardDelay; // UNSURE-NAME
extern const float g_ffRampTime;
extern const float g_ffMaxSpeed;


// gTheGameManager.m_pSecondaryEffectsManager: cSecondaryEffectsManager (Secondary Effects Manager.h); its m_pScreenFades is the cEffectScreenFades.

// Flag helpers FUN_inline_SetFlag / FUN_inline_ClearFlag: Object Flags.h.

// cHUDManager (gTheGameManager.m_pHUDManager): Bonus Games Common.h.

// cMenuManager: Menu Manager.h.


// The object a cutscene is attached to is the racer (Lego Racer.h cLegoRacer; PS2 cEventList::Activate(cLegoRacer*, int)).

// UNSURE-NAME: cEventList::m_result, how the script ended (skip button; "$yesno" answer).
enum eEventListResult {
	tEventListResultSkipped = 1,
	tEventListResultYes = 2,
	tEventListResultNo = 3
};

// cEventList::m_state, named after the ProcessState* function UpdateObject runs. UNSURE-NAME
enum eEventListState {
	tEventListStateInactive = 0,
	tEventListStateStart = 1,     // the lead-in is over: Start(), then Active
	tEventListStateActive = 2,
	tEventListStateYesNo = 3,
	tEventListStateSparkyMenu = 4
};

// cEventList::m_fastForwardState, the hold-to-fast-forward button (ProcessFastForward). UNSURE-NAME
enum eFastForwardState {
	tFastForwardOff = 0,
	tFastForwardPressed = 1, // held, not yet long enough
	tFastForwardOn = 2
};

// SIZE 0xae0
// VTABLE: LEGORACERS2 0x5332e8
class cEventList : public cObject {
public:
	static cEventList* GetEventList(const char* p_name); // 0x47f990 (PS2 cEventList::GetEventList)
	static void Destroy(sFileName& p_name); // 0x47f910 (PS2 cEventList::Destroy)
	static cEventList* Create(sFileName& p_name); // 0x47f820 (PS2 cEventList::Create)
private: // the access letter is part of the .bss key: only private puts it between the 2 pi constant and NoName
	static char m_Keyword[0x40]; // PS2 cEventList::m_Keyword (0x572f28)

public:
	// PS2 cEventList::m_pListsLoaded (0x572e1c). This stand-in identifier is UNVERIFIED: its decorated name is
	// chosen so the array lands at the original .bss position (the PS2 name would sort elsewhere).
	static cEventList* m_pEventTable[64];
	static int m_numLoaded; // PS2 cEventList::m_numLoaded (0x572f80)
	static char* m_pBuffer; // PS2 cEventList::m_pBuffer (0x572f84)
	static char* m_pCurrent; // PS2 cEventList::m_pCurrent (0x572f88)
	static char* m_pEnd; // PS2 cEventList::m_pEnd (0x572f8c)
	static float m_TimeStamp; // PS2 cEventList::m_TimeStamp (0x572f90)
	static int m_bAnyScriptActive; // PS2 cEventList::m_bAnyScriptActive (0x572f94)
	cEventList(sFileName& p_name); // 0x47efa0
	~cEventList();                 // 0x47f0a0

	void InitialiseObject();          // 0x47f0b0 slot 4: initialise
	int UpdateObject(float p_time); // VTable0x18: 0x47f420 slot 6: update by state
	void ShutDownObject();          // 0x47f330 slot 7: shut down

	int ProcessStateActive(float p_time);
	int ProcessStateYesNo(float p_time);
	int ProcessStateSparkyMenu(float p_time);
	void FlushPositionEvents();
	void ExecutePendingEvents();
	void Activate(cLegoRacer* p_target, int p_a);
	void DeActivate();
	void Start();
	void End();
	void UpdateActors(float p_time);
	void StartSound(int p_slot) const;
	void ProcessFastForward(float& p_time);
	void SetSpeed(float p_speed);
	void EnterYesNoState();
	void EnterSparkyMenuState();
	void StartSplineLinker(int p_i, cGeneralMobile* p_a, cSpline* p_b, int p_c, float p_f);
	cObject* GetActorSkeleton(int p_i) const;
	int IsRunning() const;
	uintptr_t GetTriggerObject(); // PORT: pointer-sized
	int HasValidTriggerObject() const;
	void PushEvents(float p_after, float p_delta);
	void StretchEvents(float p_from, float p_to, float p_new);
	int FindEventWithTime(float p_time);

	// The script parser (Script Key Value Pairs.cpp: unit 0x47ca60; Script Parsing.cpp: unit 0x47cc30).
	int ValueForKey(int p_table); // keyword lookup in a table (unit 0x47ca60)

	void Barf(); // unknown keyword; empty (folded into the shared ret 0x479030)

	void __NewEvent(cScriptedEvent* p_event); // add an event
	void Build();                       // Build
	int GetSecondaryKeyword();                 // PS2 name: read a token, true unless it is "$end"
	cObject* GetObject(int p_flag);  // read a token, find the object of that name
	float GetFloat();               // read a float
	int GetInt();                 // read an int
	int GetValue(int p_table);      // read a token, look it up
	void GetVector(float* p_out);    // read three floats
	int GetActor();                 // actor index by the actor keyword table
	float GetNextEventTime(float p_time, int p_a) const;
	void KeywordActor();
	void KeywordCinematic();
	void KeywordGlobal();
	void KeywordSetSound();
	void KeywordSound();
	void KeywordSubtitle();
	void KeywordTime();
	void KeywordYesNo();
	void KeywordEffect();
	void KeywordFade();
	void KeywordShake();
	void KeywordSmoke();
	void KeywordSpinner();
	void KeywordMobile();
	void KeywordJibber();
	void KeywordRenderSleep();
	void KeywordSparkyMenu();

	int m_State;                      // 0x58
	int m_ViewportState;                    // 0x5c the racer's viewport state before the cutscene, restored after. UNSURE-NAME
	cLegoRacer* m_pRacer;            // 0x60 the racer the cutscene is activated on. UNSURE-NAME
	int m_RacerMode;                    // 0x64 that racer's mode on activation. UNSURE-NAME
	intptr_t m_ValidTriggerObject;               // 0x68 PORT: an object (by name), else an actor index
	cScriptActor* m_pActors;           // 0x6c array of 12
	int m_ActorCount;                 // 0x70
	sCutsceneSlot m_Sounds[8];        // 0x74
	int m_SoundCount;                 // 0x5b4
	cScriptedEvent* m_Events[0x100];  // 0x5b8
	int m_numEvents;                  // 0x9b8
	int m_NextEvent;                  // 0x9bc
	float m_EndTime;                  // 0x9c0
	float m_Time;                     // 0x9c4
	int m_CanCancel;                   // 0x9c8 the skip buttons end the script; cleared by "$nocancel". UNSURE-NAME
	int m_FadeIn;                   // 0x9cc fade in on ending even when not skipped; cleared by "$dontfade". UNSURE-NAME
	int m_SkipArmed;                   // 0x9d0 the skip buttons have been seen released. UNSURE-NAME
	cFoyerStartPos* m_pCarPosition;    // 0x9d4 UNSURE-NAME: "$carposition" marker
	Vector m_CarDirection;            // 0x9d8 UNSURE-NAME: z axis of the marker's rotation
	cFoyerStartPos* m_pFigPosition;    // 0x9e4 UNSURE-NAME: "$figposition" marker
	int m_HasCarPosition;             // 0x9e8 UNSURE-NAME
	int m_HasFigPosition;             // 0x9ec UNSURE-NAME
	int m_SavePositions;                   // 0x9f0 "$savepositions": put the racer back afterwards. UNSURE-NAME
	Vector m_SavedPosition;                 // 0x9f4 UNSURE-NAME
	Quaternion m_SavedOrientation;                 // 0xa00 UNSURE-NAME
	int m_FastForwardState;                   // 0xa10 eFastForwardState. UNSURE-NAME
	float m_Speed;                 // 0xa14 playback rate (1.0 normal). UNSURE-NAME
	float m_FastForwardTime;                 // 0xa18 how long the button has been held in the current state. UNSURE-NAME
	cSplineLinker* m_Overlays[2];      // 0xa1c
	float m_LinkerSpeeds[2];              // 0xa24 each spline linker's unscaled speed. UNSURE-NAME
	sCutsceneZero4 m_LinkerData;        // 0xa2c UNSURE-NAME
	int m_Result;                   // 0xa3c eEventListResult. UNSURE-NAME
	sFileName m_Name;                 // 0xa40
	String24 m_ScriptName;               // 0xac0 "$name", the GetEventList key. UNSURE-NAME
	int m_StoryScript;                   // 0xad8 "$story": story continuation script to play first. UNSURE-NAME
	int m_JumpPointWorld;                   // 0xadc "$hotspot": activating runs that jump point's script instead. UNSURE-NAME
};


void OnFootHack(cLegoRacer* p_target);

#endif // CUTSCENE_H
