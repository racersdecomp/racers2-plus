#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Scripting/Scripted Events.h"
#include "Game Code/Foyer/foyer.h"
#include "Game Code/Scripting/Scripted Event List.h"


#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/Localisation Strings.h"
#include "Game Code/Effects/Car Smoke.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/Effects/Camera Shaker.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/NPC/NPC Text.h"

// Static initialisers: 0x480370 (2 pi, maths.h), 0x480390 / 0x4803b0 / 0x4803e0 (Game Statics.h).

// FUNCTION: LEGORACERS2 0x480400
cSoundEvent::cSoundEvent(sInitSoundEvent& p_desc) : cScriptedEvent(tEventSound, p_desc), m_SoundIndex(p_desc.m_SoundIndex)
{
}

// FUNCTION: LEGORACERS2 0x480430
void cSoundEvent::Execute()
{
	m_pList->StartSound(m_SoundIndex);
}

// FUNCTION: LEGORACERS2 0x480440
sInitCinematicEvent::sInitCinematicEvent()
{
	m_Kind = 0;
	m_ZoomMode = 1;
	m_FirstObject = 0;
	m_SecondObject = 0;
	m_maxDuration = 0;
	m_StartOffset.x = 0;
	m_StartOffset.y = 0;
	m_StartOffset.z = 0;
	m_EndOffset.x = 0;
	m_EndOffset.y = 0;
	m_EndOffset.z = 0;
	m_Offset.x = 0;
	m_Offset.y = 0;
	m_Offset.z = 0;
	m_TrackingRate = 16.0f;
}

// FUNCTION: LEGORACERS2 0x480480
cCinematicEvent::cCinematicEvent(sInitCinematicEvent& p_desc)
	: cScriptedEvent(tEventCinematic, p_desc), m_Shot(cCinematicOperator::m_ClearShot), m_FirstObject(p_desc.m_FirstObject), m_SecondObject(p_desc.m_SecondObject),
	  m_OwnsFirstPath(0), m_OwnsSecond(0)
{
	m_Shot.m_Kind = p_desc.m_Kind;
	m_Shot.m_ZoomMode = p_desc.m_ZoomMode;
	m_Shot.m_ZoomValue = p_desc.m_ZoomValue;
	m_Shot.m_maxDuration = p_desc.m_maxDuration;
	m_Shot.m_StartOffset = p_desc.m_StartOffset;
	m_Shot.m_EndOffset = p_desc.m_EndOffset;
	m_Shot.m_Offset = p_desc.m_Offset;
	m_Shot.m_StartMode = p_desc.m_StartMode;
	m_Shot.m_TrackingRate = p_desc.m_TrackingRate;
}

// FUNCTION: LEGORACERS2 0x480540
void cCinematicEvent::Execute()
{
	cCinematicDirector* camera = cCinematicDirector::Instance();
	int v = gpRaceData->RacerData[m_pList->m_pRacer->m_RacerID].Camera;
	if (m_FirstObject < 0xc) {
		m_Shot.m_pLookAtTarget = (cGeneralMobile*) m_pList->GetActorSkeleton(m_FirstObject);
	}

	if (m_SecondObject < 0xc) {
		m_Shot.m_pFollowTarget = (cGeneralMobile*) m_pList->GetActorSkeleton(m_SecondObject);
	}

	camera->SetViewportShot(v, m_Shot);
}

// FUNCTION: LEGORACERS2 0x4805d0
void cCinematicEvent::Initialise()
{
	if (m_Shot.m_maxDuration == 0.0f) {
		m_Shot.m_maxDuration = m_pList->GetNextEventTime(m_Time, 1) - m_Time;
	}

	m_Shot.m_minDuration = m_Shot.m_maxDuration;

	switch (m_Shot.m_Kind) {
	case tShotFixedStatic:
	case tShotFixedObject:
	case tShotFixedPath:
		m_Shot.m_pCamera = (cCinematicCamera*) m_FirstObject;
		break;
	case tShotObjectStatic:
	case tShotObjectObject:
	case tShotObjectPath:
		if (m_FirstObject > 0xc) {
			m_Shot.m_pLookAtTarget = ((cObject*) m_FirstObject)->pPhysicsObject;
		}
		break;
	case tShotPathStatic:
	case tShotPathObject:
	case tShotPathPath:
		m_Shot.m_pSpline = MakePath((cObject*) m_FirstObject);
		m_OwnsFirstPath = 1;
		m_Shot.m_pCamera = (cCinematicCamera*) gpNULLCamera;
		break;
	}

	switch (m_Shot.m_Kind) {
	case tShotFixedStatic:
		m_Shot.m_Kind = tShotFixedObject;
		m_Shot.m_pFollowTarget = MakePhysics((cObject*) m_SecondObject);
		m_OwnsSecond = 1;
		return;
	case tShotPathStatic:
		m_Shot.m_Kind = tShotPathObject;
		m_Shot.m_pFollowTarget = MakePhysics((cObject*) m_SecondObject);
		m_OwnsSecond = 1;
		return;
	case tShotFixedObject:
	case tShotObjectObject:
	case tShotPathObject:
		if (m_SecondObject > 0xc) {
			m_Shot.m_pFollowTarget = ((cObject*) m_SecondObject)->pPhysicsObject;
			return;
		}
		break;
	case tShotFixedPath:
	case tShotObjectPath:
	case tShotPathPath:
		m_Shot.m_pLookAtSpline = MakePath((cObject*) m_SecondObject);
		m_OwnsSecond = 1;
		break;
	}
}

// One-expression placement description (b45 / b49 a): the rotation's vector part is a zero vector
// temporary copied in by struct copy (orig: three zero stores into a frame temporary never read back).



// FUNCTION: LEGORACERS2 0x4806f0
cAtomPhysics* cCinematicEvent::MakePhysics(cObject* p_object)
{
	if (p_object != 0) {
		sPlacementDesc desc(((cPositionalObj*) p_object)->m_Pos, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.0f, 0);
		return new cAtomPhysics(p_object, &desc);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4807d0
cEventBuffer* cCinematicEvent::MakePath(cObject* p_a)
{
	cEventBuffer* buffer = new cEventBuffer;
	buffer->SetSpline((cSpline*) p_a);
	return buffer;
}

// FUNCTION: LEGORACERS2 0x480800
void cCinematicEvent::Shutdown()
{
	if (m_Shot.m_pLookAtSpline && m_OwnsSecond) {
		if (m_Shot.m_pLookAtSpline) {
			delete m_Shot.m_pLookAtSpline;
		}
	}

	if (m_Shot.m_pFollowTarget && m_OwnsSecond) {
		if (m_Shot.m_pFollowTarget) {
			delete m_Shot.m_pFollowTarget;
		}
	}

	if (m_Shot.m_pSpline && m_OwnsFirstPath) {
		if (m_Shot.m_pSpline) {
			delete m_Shot.m_pSpline;
		}
	}
}

// FUNCTION: LEGORACERS2 0x480860
void cCinematicEvent::Stretch(float p_scale)
{
	m_Shot.m_minDuration = p_scale * m_Shot.m_minDuration;
	m_Shot.m_maxDuration = p_scale * m_Shot.m_maxDuration;
}

// FUNCTION: LEGORACERS2 0x480880
cTextBoxEvent::cTextBoxEvent(sInitTextBoxEvent& p_desc)
	: cScriptedEvent(tEventTextBox, p_desc), m_Speaker(p_desc.m_Speaker), m_Name(p_desc.m_Name),
	  m_Duration(p_desc.m_Duration)
{
}

// FUNCTION: LEGORACERS2 0x4808d0
void cTextBoxEvent::Initialise()
{
	if (m_Duration < 0.0f) {
		m_Duration = m_pList->GetNextEventTime(m_Time, 2) - m_Duration;
	}

	cLocalisationStringsManager* table = gOverlayManager.pLocalisationManager;
	float f = gTheGameManager.pTextBoxManager->ResetTextBoxCharTime();
	wchar_t* out;
	table->GetString(m_Name, out);
	f = mywcslen(out) * f;
	if (m_Duration - 0.5f < f) {
		f = f + 0.5f;
		m_pList->PushEvents(m_Duration + m_Time, f - m_Duration);
		m_pList->StretchEvents(m_Time, m_Time + m_Duration, f + m_Time);
		m_Duration = f;
	}
}

// FUNCTION: LEGORACERS2 0x4809b0
void cTextBoxEvent::Execute()
{
	if (m_Speaker == tNPCTypeNone) {
		m_Speaker = tNPCTypePlayer1;
	}

	gTheGameManager.pNPCTextManager->StartNPCText((eNPCType) m_Speaker, m_Name, m_Duration, 0);
}

// FUNCTION: LEGORACERS2 0x4809e0
cAnimationEvent::cAnimationEvent(sInitAnimationEvent& p_desc)
	: cScriptedEvent(tEventAnimation, p_desc), m_pActor(p_desc.m_pActor), m_Name(p_desc.m_Name),
	  m_Duration(p_desc.m_Duration), m_Speed(p_desc.m_Speed)
{
}

// FUNCTION: LEGORACERS2 0x480a30
void cAnimationEvent::Execute()
{
	m_pActor->SetNextAnim(m_Name, m_Speed, m_Duration);
}

// FUNCTION: LEGORACERS2 0x480a50
void cAnimationEvent::Stretch(float p_scale)
{
	m_Duration = p_scale * m_Duration;
	m_Speed = m_Speed / p_scale;
}

// FUNCTION: LEGORACERS2 0x480a70
cExpressionEvent::cExpressionEvent(sInitExpressionEvent& p_desc) : cScriptedEvent(tEventExpression, p_desc), m_pActor(p_desc.m_pActor), m_Expression(p_desc.m_Expression), m_Length(p_desc.m_Length)
{
}

// FUNCTION: LEGORACERS2 0x480ab0
void cExpressionEvent::Execute()
{
	m_pActor->SetNextExpression(m_Expression, m_Length);
}

// FUNCTION: LEGORACERS2 0x480ad0
void cExpressionEvent::Stretch(float p_scale)
{
	m_Length = p_scale * m_Length;
}

// FUNCTION: LEGORACERS2 0x480ae0
cActorPositionEvent::cActorPositionEvent(sInitActorPositionEvent& p_desc) : cScriptedEvent(tEventActorPosition, p_desc), m_pActor(p_desc.m_pActor), m_pMarker(p_desc.m_pMarker)
{
}

// FUNCTION: LEGORACERS2 0x480b20
void cActorPositionEvent::Execute()
{
	m_pActor->SetPosition(m_pMarker->m_Pos);
	m_pActor->SetOrientation(m_pMarker->m_Rot);
}

// FUNCTION: LEGORACERS2 0x480b50
cActorMotionEvent::cActorMotionEvent(sInitActorMotionEvent& p_desc) : cScriptedEvent(tEventActorMotion, p_desc), m_pActor(p_desc.m_pActor), m_pSpline(p_desc.m_pSpline)
{
}

// FUNCTION: LEGORACERS2 0x480b90
void cActorMotionEvent::Execute()
{
	m_pActor->StartMotion(m_pSpline);
}

// FUNCTION: LEGORACERS2 0x480ba0
cActorLinkEvent::cActorLinkEvent(sInitActorLinkEvent& p_desc) : cScriptedEvent(tEventActorLink, p_desc), m_pActor(p_desc.m_pActor), m_pMobile(p_desc.m_pMobile), m_Offset(p_desc.m_Offset)
{
}

// FUNCTION: LEGORACERS2 0x480bf0
void cActorLinkEvent::Execute()
{
	m_pActor->LinkToMobile(m_pMobile, m_Offset);
}

// FUNCTION: LEGORACERS2 0x480c10
cYesNoEvent::cYesNoEvent(sInitScriptedEvent& p_desc) : cScriptedEvent(tEventYesNo, p_desc)
{
}

// FUNCTION: LEGORACERS2 0x480c40
void cYesNoEvent::Execute()
{
	m_pList->EnterYesNoState();
}

// FUNCTION: LEGORACERS2 0x480c50
cScreenFadeEvent::cScreenFadeEvent(sInitScreenFadeEvent& p_desc) : cScriptedEvent(tEventScreenFade, p_desc), m_FadeDirection(p_desc.m_FadeDirection)
{
}

// FUNCTION: LEGORACERS2 0x480c80
void cScreenFadeEvent::Execute()
{
	gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(m_FadeDirection, 0);
}

// FUNCTION: LEGORACERS2 0x480ca0
cCameraShakeEvent::cCameraShakeEvent(sInitScriptedEvent& p_desc) : cScriptedEvent(tEventCameraShake, p_desc)
{
}

// FUNCTION: LEGORACERS2 0x480cd0
void cCameraShakeEvent::Execute()
{
	gTheGameManager.pEffectsManager->m_pCameraShaker->StartGlobalShake(1.0f, 10.0f, 0);
}

// FUNCTION: LEGORACERS2 0x480cf0
cSpinnerEvent::cSpinnerEvent(sInitSpinnerEvent& p_desc) : cScriptedEvent(tEventSpinner, p_desc), m_pSpinner(p_desc.m_pSpinner), m_Speed(p_desc.m_Speed)
{
}

// FUNCTION: LEGORACERS2 0x480d30
void cSpinnerEvent::Execute()
{
	cSpinner* mobile = m_pSpinner;
	float v = m_Speed;
	mobile->m_Speed = v;
	mobile->CalculateRotationQuat();
}

// FUNCTION: LEGORACERS2 0x480d40
cMobileMotionEvent::cMobileMotionEvent(sInitMobileMotionEvent& p_desc) : cScriptedEvent(tEventMobileMotion, p_desc), m_Linker(p_desc.m_Linker), m_pMobile(p_desc.m_pMobile), m_pSpline(p_desc.m_pSpline), m_LinkerFlag(p_desc.m_Flag), m_Duration(p_desc.m_Duration)
{
}

// FUNCTION: LEGORACERS2 0x480d90
void cMobileMotionEvent::Execute()
{
	m_pList->StartSplineLinker(m_Linker, m_pMobile, m_pSpline, m_LinkerFlag, m_Duration);
}

// FUNCTION: LEGORACERS2 0x480db0
void cMobileMotionEvent::Stretch(float p_scale)
{
	m_Duration = m_Duration / p_scale;
}

// FUNCTION: LEGORACERS2 0x480dc0
cMobilePositionEvent::cMobilePositionEvent(sInitMobilePositionEvent& p_desc) : cScriptedEvent(tEventMobilePosition, p_desc), m_pMobile(p_desc.m_pMobile), m_pMarker(p_desc.m_pMarker)
{
}

// FUNCTION: LEGORACERS2 0x480e00
void cMobilePositionEvent::Execute()
{
	m_pMobile->SetPosition(m_pMarker->m_Pos);
	m_pMobile->SetOrientation(m_pMarker->m_Rot);
	cObjectControl& flags = m_pMobile->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetPhysicsSleep(1);

	cCollisionSystem::DisableCollisions((cCollisionObject*) m_pMobile->GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x480e50
cJibberEvent::cJibberEvent(sInitJibberEvent& p_desc) : cScriptedEvent(tEventJibber, p_desc), m_Jibber(p_desc.m_Jibber)
{
}

// FUNCTION: LEGORACERS2 0x480e80
void cJibberEvent::Execute()
{
	gTheGameManager.pNPCTextManager->m_VoiceMode = (eTextBoxJibberFlags) m_Jibber;
}

// FUNCTION: LEGORACERS2 0x480e90
cRenderSleepEvent::cRenderSleepEvent(sInitRenderSleepEvent& p_desc) : cScriptedEvent(tEventRenderSleep, p_desc), m_pObject(p_desc.m_pObject), m_RenderSleep(p_desc.m_RenderSleep)
{
}

// FUNCTION: LEGORACERS2 0x480ed0
void cRenderSleepEvent::Execute()
{
	cObjectControl& render = m_pObject->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	render.SetRenderSleep(m_RenderSleep != 0);
	cObjectControl& update = m_pObject->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	update.SetUpdateSleep(m_RenderSleep != 0);
}

// FUNCTION: LEGORACERS2 0x480f40
cSmokeEvent::cSmokeEvent(sInitSmokeEvent& p_desc) : cScriptedEvent(tEventSmoke, p_desc), m_pMarker(p_desc.m_pMarker)
{
}

// FUNCTION: LEGORACERS2 0x480f70
void cSmokeEvent::Execute()
{
	gTheGameManager.pEffectsManager->m_pFXCarSmoke->MakeSmokeCloud(m_pMarker->m_Pos);
}

// FUNCTION: LEGORACERS2 0x480f90
cSparkyMenuEvent::cSparkyMenuEvent(sInitScriptedEvent& p_desc) : cScriptedEvent(tEventSparkyMenu, p_desc)
{
}

// FUNCTION: LEGORACERS2 0x480fc0
void cSparkyMenuEvent::Execute()
{
	m_pList->EnterSparkyMenuState();
}

// FUNCTION: LEGORACERS2 0x480fd0
cMobileFadeEvent::cMobileFadeEvent(sInitMobileFadeEvent& p_desc) : cScriptedEvent(tEventMobileFade, p_desc), m_pObject(p_desc.m_pObject), m_Fading(p_desc.m_Fading)
{
}

// FUNCTION: LEGORACERS2 0x481010
void cMobileFadeEvent::Execute()
{
	m_pObject->SetFading(m_Fading);
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cLightEvent {
public:
	void Execute();
};

// STAND-IN, size fitted: PS2 cLightEvent::Execute is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLightEvent::Execute()
{
	volatile int fill;

	fill++; fill++;
}
