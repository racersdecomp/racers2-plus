#ifndef EVENT_H
#define EVENT_H

#include "Engine/Objects/Object Control.h"
#include "Game Code/Cinematics/CinematicCamera.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Game Code/Scripting/Script Actor.h"
#include "Engine/Objects/cSpinner.h"

class cCinematicSpline;
class cScriptActor;
class cEventList;
typedef cCinematicSpline cEventBuffer;
typedef cScriptActor cEventActor;

// cScriptedEvent::m_type, named after the subclass that passes it (16: class not identified). UNSURE-NAME
enum eEventType {
	tEventSound = 0,
	tEventCinematic = 1,
	tEventTextBox = 2,
	tEventAnimation = 3,
	tEventExpression = 4,
	tEventActorPosition = 5,
	tEventActorMotion = 6,
	tEventActorLink = 7,
	tEventYesNo = 8,
	tEventScreenFade = 9,
	tEventCameraShake = 10,
	tEventSmoke = 11,
	tEventSpinner = 12,
	tEventMobilePosition = 13,
	tEventMobileMotion = 14,
	tEventMobileFade = 15,
	tEventJibber = 17,
	tEventRenderSleep = 18,
	tEventSparkyMenu = 19
};

// A bit view of cObject::m_flags (only Script Trigger.cpp still uses it).
struct sFlagBits {
	unsigned int m_Bit0 : 1;
	unsigned int m_Bit1 : 1;
	unsigned int m_Bit2 : 1;
	unsigned int m_Bit3 : 1;
	unsigned int m_Bit4 : 1;
};

// Script position markers ("$position" / "$carposition" / "$figposition" / "$smoke" name an object read for its
// position 0x58 and rotation 0x64): world objects of class cFoyerStartPos (foyer.h; game data: every
// $carposition marker and most of the others name one). UNSURE-TYPE: PS2 reads the members directly, no call
// names the class.
class cFoyerStartPos;

// Unit 0x480360 - 0x481020: the event classes of the cinematic / animation script ("$shot", "$sound",
// "$trigger" ... in the script files under GAME DATA\SCRIPTS). The script parser (0x47c000 - 0x480360)
// fills in an sInit*Event on the stack and constructs one of these (each constructor is out of line and
// returns this). The base class is the PS2 cScriptedEvent (LR2.MAP: __NewEvent(cScriptedEvent*), its
// Initialise / Shutdown / Stretch); the subclass names are the PS2 ones.

// Descriptions of the events as built by the parser (Script Parsing.cpp), one per event type. The names are the PS2
// ones (constructor signatures in the PS2 map: every event constructor takes its sInit*Event by reference; no
// DWARF layouts, so the members are ours, UNSURE-NAME, from the constructors' reads). Yes/no, camera shake and
// sparky menu events take the bare head sInitScriptedEvent.
class cSpline;
class cGeneralMobile;
class cMobilePhysics;
class cScriptActor;

// SIZE 0x8
struct sInitScriptedEvent {
	cEventList* m_pList; // 0x00 (Scripted Event List.h)
	float m_Time;       // 0x04
};

// SIZE 0xc
struct sInitSoundEvent : public sInitScriptedEvent {
	int m_SoundIndex; // 0x08 index into the list's sounds
};

// A camera shot ("$cinematic"); the constructor (out of line) fills in the defaults.
// SIZE 0x4c
struct sInitCinematicEvent : public sInitScriptedEvent {
	sInitCinematicEvent();

	int m_Kind;          // 0x08 eShotKind
	int m_ZoomMode;      // 0x0c eEventZoom
	float m_ZoomValue;   // 0x10
	intptr_t m_FirstObject;  // 0x14 PORT: actor index (< 0xc) or object pointer
	intptr_t m_SecondObject; // 0x18 PORT: actor index (< 0xc) or object pointer
	float m_maxDuration; // 0x1c
	int m_StartMode;     // 0x20 eShotStart
	Vector m_StartOffset; // 0x24
	Vector m_EndOffset;  // 0x30
	Vector m_Offset;     // 0x3c
	float m_TrackingRate; // 0x48
};

// SIZE 0x28
struct sInitTextBoxEvent : public sInitScriptedEvent {
	int m_Speaker;    // 0x08 eNPCType
	String24 m_Name;  // 0x0c text id
	float m_Duration; // 0x24
};

// SIZE 0x2c
struct sInitAnimationEvent : public sInitScriptedEvent {
	cScriptActor* m_pActor; // 0x08
	String24 m_Name;       // 0x0c animation
	float m_Duration;      // 0x24
	float m_Speed;         // 0x28
};

// SIZE 0x14
struct sInitExpressionEvent : public sInitScriptedEvent {
	cScriptActor* m_pActor; // 0x08
	int m_Expression;      // 0x0c
	float m_Length;        // 0x10
};

// SIZE 0x10
struct sInitActorPositionEvent : public sInitScriptedEvent {
	cScriptActor* m_pActor;   // 0x08
	cFoyerStartPos* m_pMarker;  // 0x0c
};

// SIZE 0x10
struct sInitActorMotionEvent : public sInitScriptedEvent {
	cScriptActor* m_pActor; // 0x08
	cSpline* m_pSpline;     // 0x0c
};

// SIZE 0x1c
struct sInitActorLinkEvent : public sInitScriptedEvent {
	cScriptActor* m_pActor;    // 0x08
	cMobilePhysics* m_pMobile; // 0x0c
	Vector m_Offset;          // 0x10
};

// SIZE 0xc
struct sInitScreenFadeEvent : public sInitScriptedEvent {
	int m_FadeDirection; // 0x08 (fade table: idle / up / down)
};

// SIZE 0x10
struct sInitSpinnerEvent : public sInitScriptedEvent {
	cSpinner* m_pSpinner; // 0x08
	float m_Speed;       // 0x0c
};

// SIZE 0x1c
struct sInitMobileMotionEvent : public sInitScriptedEvent {
	int m_Linker;             // 0x08 overlay (spline linker) index
	cGeneralMobile* m_pMobile; // 0x0c
	cSpline* m_pSpline;        // 0x10
	int m_Flag;               // 0x14 StartMotion's flag
	float m_Duration;         // 0x18
};

// SIZE 0x10
struct sInitMobilePositionEvent : public sInitScriptedEvent {
	cGeneralMobile* m_pMobile; // 0x08
	cFoyerStartPos* m_pMarker;   // 0x0c
};

// SIZE 0xc
struct sInitJibberEvent : public sInitScriptedEvent {
	int m_Jibber; // 0x08 (jibber table)
};

// SIZE 0x10
struct sInitRenderSleepEvent : public sInitScriptedEvent {
	cObject* m_pObject;  // 0x08
	int m_RenderSleep;  // 0x0c
};

// SIZE 0xc
struct sInitSmokeEvent : public sInitScriptedEvent {
	cFoyerStartPos* m_pMarker; // 0x08
};

// SIZE 0x10
struct sInitMobileFadeEvent : public sInitScriptedEvent {
	cObject* m_pObject; // 0x08
	int m_Fading;      // 0x0c
};

// Base of the events, vtable 0x53335c (slot 0 is pure).
// SIZE 0x10
// VTABLE: LEGORACERS2 0x53335c
class cScriptedEvent {
public:
	cScriptedEvent(int p_type, sInitScriptedEvent& p_desc) : m_Type(p_type), m_Time(p_desc.m_Time), m_pList(p_desc.m_pList) {}

	virtual void Execute() = 0; // run
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Initialise() {}
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Shutdown() {}
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void Stretch(float p_scale) {}

	void SetTime(float p_time) { m_Time = p_time; }

	int m_Type;        // 0x04
	float m_Time;      // 0x08
	cEventList* m_pList; // 0x0c
};

// Type 0.
// VTABLE: LEGORACERS2 0x53334c
class cSoundEvent : public cScriptedEvent {
public:
	cSoundEvent(sInitSoundEvent& p_desc);
	void Execute();

	int m_SoundIndex; // 0x10 // UNSURE-NAME
};

// Type 1: a camera shot (the parser's "$shot"). Its state is the 0x5c bytes at +0x10, copied from
// cCinematicOperator::m_ClearShot (CinematicDirector.h).
// SIZE 0x7c
// VTABLE: LEGORACERS2 0x53336c
class cCinematicEvent : public cScriptedEvent {
public:
	cCinematicEvent(sInitCinematicEvent& p_desc);
	void Execute();
	void Initialise();
	void Shutdown();
	void Stretch(float p_scale);

	cAtomPhysics* MakePhysics(cObject* p_object);
	cEventBuffer* MakePath(cObject* p_a);

	sCinematicShot m_Shot; // 0x10
	uintptr_t m_FirstObject;  // 0x6c PORT: // UNSURE-NAME
	uintptr_t m_SecondObject; // 0x70 PORT: // UNSURE-NAME
	int m_OwnsFirstPath;     // 0x74 // UNSURE-NAME
	int m_OwnsSecond;     // 0x78 // UNSURE-NAME
};

// Type 2.
// VTABLE: LEGORACERS2 0x53337c
class cTextBoxEvent : public cScriptedEvent {
public:
	cTextBoxEvent(sInitTextBoxEvent& p_desc);
	void Execute();
	void Initialise();

	int m_Speaker;   // 0x10 // UNSURE-NAME
	String24 m_Name;  // 0x14
	float m_Duration; // 0x2c // UNSURE-NAME
};

// Type 3.
// VTABLE: LEGORACERS2 0x53338c
class cAnimationEvent : public cScriptedEvent {
public:
	cAnimationEvent(sInitAnimationEvent& p_desc);
	void Execute();
	void Stretch(float p_scale);

	cEventActor* m_pActor; // 0x10 // UNSURE-NAME
	String24 m_Name;         // 0x14
	float m_Duration;        // 0x2c // UNSURE-NAME
	float m_Speed;        // 0x30 // UNSURE-NAME
};

// Type 4.
// VTABLE: LEGORACERS2 0x53339c
class cExpressionEvent : public cScriptedEvent {
public:
	cExpressionEvent(sInitExpressionEvent& p_desc);
	void Execute();
	void Stretch(float p_scale);

	cEventActor* m_pActor; // 0x10 // UNSURE-NAME
	int m_Expression;          // 0x14 // UNSURE-NAME
	float m_Length;        // 0x18 // UNSURE-NAME
};

// Type 5.
// VTABLE: LEGORACERS2 0x5333ac
class cActorPositionEvent : public cScriptedEvent {
public:
	cActorPositionEvent(sInitActorPositionEvent& p_desc);
	void Execute();

	cEventActor* m_pActor; // 0x10 // UNSURE-NAME
	cFoyerStartPos* m_pMarker; // 0x14 // UNSURE-NAME
};

// Type 6.
// VTABLE: LEGORACERS2 0x5333bc
class cActorMotionEvent : public cScriptedEvent {
public:
	cActorMotionEvent(sInitActorMotionEvent& p_desc);
	void Execute();

	cEventActor* m_pActor; // 0x10 // UNSURE-NAME
	cSpline* m_pSpline;     // 0x14 // UNSURE-NAME
};

// Type 7.
// VTABLE: LEGORACERS2 0x5333cc
class cActorLinkEvent : public cScriptedEvent {
public:
	cActorLinkEvent(sInitActorLinkEvent& p_desc);
	void Execute();

	cEventActor* m_pActor; // 0x10 // UNSURE-NAME
	cMobilePhysics* m_pMobile;  // 0x14 // UNSURE-NAME
	Vector m_Offset;        // 0x18 // UNSURE-NAME
};

// Type 8.
// VTABLE: LEGORACERS2 0x5333dc
class cYesNoEvent : public cScriptedEvent {
public:
	cYesNoEvent(sInitScriptedEvent& p_desc);
	void Execute();
};

// Type 9.
// VTABLE: LEGORACERS2 0x5333ec
class cScreenFadeEvent : public cScriptedEvent {
public:
	cScreenFadeEvent(sInitScreenFadeEvent& p_desc);
	void Execute();

	int m_FadeDirection; // 0x10 // UNSURE-NAME
};

// Type 10.
// VTABLE: LEGORACERS2 0x5333fc
class cCameraShakeEvent : public cScriptedEvent {
public:
	cCameraShakeEvent(sInitScriptedEvent& p_desc);
	void Execute();
};

// Type 0xc.
// VTABLE: LEGORACERS2 0x53340c
class cSpinnerEvent : public cScriptedEvent {
public:
	cSpinnerEvent(sInitSpinnerEvent& p_desc);
	void Execute();

	cSpinner* m_pSpinner; // 0x10 // UNSURE-NAME
	float m_Speed;         // 0x14 // UNSURE-NAME
};

// Type 0xe.
// VTABLE: LEGORACERS2 0x53341c
class cMobileMotionEvent : public cScriptedEvent {
public:
	cMobileMotionEvent(sInitMobileMotionEvent& p_desc);
	void Execute();
	void Stretch(float p_scale);

	int m_Linker;   // 0x10 // UNSURE-NAME
	cGeneralMobile* m_pMobile; // 0x14 // UNSURE-NAME
	cSpline* m_pSpline;        // 0x18 // UNSURE-NAME
	int m_LinkerFlag;   // 0x1c UNSURE-NAME
	float m_Duration; // 0x20 // UNSURE-NAME
};

// Type 0xd.
// VTABLE: LEGORACERS2 0x53342c
class cMobilePositionEvent : public cScriptedEvent {
public:
	cMobilePositionEvent(sInitMobilePositionEvent& p_desc);
	void Execute();

	cGeneralMobile* m_pMobile; // 0x10 the mobile moved (PS2 Execute: SetPosition / SetOrientation through its cMobilePhysics) // UNSURE-NAME
	cFoyerStartPos* m_pMarker; // 0x14 // UNSURE-NAME
};

// Type 0x11.
// VTABLE: LEGORACERS2 0x53343c
class cJibberEvent : public cScriptedEvent {
public:
	cJibberEvent(sInitJibberEvent& p_desc);
	void Execute();

	int m_Jibber; // 0x10 // UNSURE-NAME
};

// Type 0x12.
// VTABLE: LEGORACERS2 0x53344c
class cRenderSleepEvent : public cScriptedEvent {
public:
	cRenderSleepEvent(sInitRenderSleepEvent& p_desc);
	void Execute();

	cObject* m_pObject; // 0x10 // UNSURE-NAME
	int m_RenderSleep;           // 0x14 // UNSURE-NAME
};

// Type 0xb.
// VTABLE: LEGORACERS2 0x53345c
class cSmokeEvent : public cScriptedEvent {
public:
	cSmokeEvent(sInitSmokeEvent& p_desc);
	void Execute();

	cFoyerStartPos* m_pMarker; // 0x10 // UNSURE-NAME
};

// Type 0x13.
// VTABLE: LEGORACERS2 0x53346c
class cSparkyMenuEvent : public cScriptedEvent {
public:
	cSparkyMenuEvent(sInitScriptedEvent& p_desc);
	void Execute();
};

// Type 0xf.
// VTABLE: LEGORACERS2 0x53347c
class cMobileFadeEvent : public cScriptedEvent {
public:
	cMobileFadeEvent(sInitMobileFadeEvent& p_desc);
	void Execute();

	cObject* m_pObject; // 0x10 // UNSURE-NAME
	int m_Fading;      // 0x14 // UNSURE-NAME
};

#endif // EVENT_H
