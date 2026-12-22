#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Scripting/Script Parsing.h"
#include "Engine/Objects/Positional Object.h"

#include "Game Code/Load World.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Scripting/Script Actor.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Scripting/Scripted Events.h"
#include "Game Code/Foyer/foyer.h"
#include "Game Code/Utilities/Ascii Parser.h"
#include "Engine/Sound/PC Sound Engine.h"

// Unit 0x47cc30 - 0x47e130. Static initialisers: 0x47cc30/0x47cc40 (2 pi, from maths.h),
// 0x47cc50/0x47cc60 (NoName), 0x47cc70/0x47cc80, 0x47cca0/0x47ccb0.

// cEventList's statics are defined in Scripted Event List.cpp (PS2 Scripted Event List.cpp).

// FUNCTION: LEGORACERS2 0x47ccd0
void cEventList::__NewEvent(cScriptedEvent* p_event)
{
	m_Events[m_numEvents] = p_event;
	m_numEvents++;
}

// FUNCTION: LEGORACERS2 0x47cd00
void cEventList::Build()
{
	cFile file(m_Name.Name, tFileRead, 0);
	int size = file.Size();
	cEventList::m_pBuffer = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "cEventList::Build - temp mem buffer");
	file.Read(cEventList::m_pBuffer, size, 1);
	cEventList::m_pEnd = cEventList::m_pBuffer + size - 1;
	cEventList::m_pCurrent = cEventList::m_pBuffer;
	cEventList::m_TimeStamp = 0.0f;
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);

	while (cEventList::m_Keyword[0]) {
		switch (ValueForKey(tEventTableKeyword)) {
		case tEventKeywordGlobal:
			KeywordGlobal();
			break;
		case tEventKeywordTime:
			KeywordTime();
			break;
		case tEventKeywordSound:
			KeywordSound();
			break;
		case tEventKeywordCinematic:
			KeywordCinematic();
			break;
		case tEventKeywordActor:
			KeywordActor();
			break;
		case tEventKeywordSubtitle:
			KeywordSubtitle();
			break;
		default:
			Barf();
			break;
		case tEventKeywordYesNo:
			KeywordYesNo();
			break;
		case tEventKeywordEffect:
			KeywordEffect();
			break;
		case tEventKeywordSpinner:
			KeywordSpinner();
			break;
		case tEventKeywordMobile:
			KeywordMobile();
			break;
		case tEventKeywordJibber:
			KeywordJibber();
			break;
		case tEventKeywordRenderSleep:
			KeywordRenderSleep();
			break;
		case tEventKeywordSparkyMenu:
			KeywordSparkyMenu();
			break;
		}

		cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(cEventList::m_pBuffer);
}

// FUNCTION: LEGORACERS2 0x47cee0
int cEventList::GetSecondaryKeyword()
{
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	return strcmp(cEventList::m_Keyword, "$end") != 0;
}

// FUNCTION: LEGORACERS2 0x47cf50
cObject* cEventList::GetObject(int p_flag)
{
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	return cObject::GetcObject(String24(cEventList::m_Keyword), p_flag, 0);
}

// FUNCTION: LEGORACERS2 0x47cfa0
float cEventList::GetFloat()
{
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	return atof(cEventList::m_Keyword);
}

// FUNCTION: LEGORACERS2 0x47cfd0
int cEventList::GetInt()
{
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	return atoi(cEventList::m_Keyword);
}

// FUNCTION: LEGORACERS2 0x47d000
int cEventList::GetValue(int p_table)
{
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	return ValueForKey(p_table);
}

// FUNCTION: LEGORACERS2 0x47d040
void cEventList::GetVector(float* p_out)
{
	p_out[0] = GetFloat();
	p_out[1] = GetFloat();
	p_out[2] = GetFloat();
}

// FUNCTION: LEGORACERS2 0x47d070
int cEventList::GetActor()
{
	int id = ValueForKey(tEventTableActor);
	int i = 0;
	int count = m_ActorCount;

	if (0 < count) {
		do {
			if (m_pActors[i].m_Mode != id) {
				i++;
			}
			else {
				return i;
			}
		} while (i < count);
	}

	return -1;
}

// FUNCTION: LEGORACERS2 0x47d0b0
float cEventList::GetNextEventTime(float p_time, int p_type) const
{
	int i = 0;
	int count = m_numEvents;
	cScriptedEvent* event;

	if (0 < count) {
		cScriptedEvent* const* slot = m_Events;
		for (; i < count; i++, slot++) {
			event = *slot;
			if (event->m_Type == p_type && event->m_Time > p_time) {
				goto found;
			}
		}
	}

	return m_EndTime;

found:
	return event->m_Time;
}

// Called for a keyword the parser does not expect; empty, and shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cEventList::Barf()
{
}

// FUNCTION: LEGORACERS2 0x47d100
void cEventList::KeywordActor()
{
	int actor = GetInt();

	while (GetSecondaryKeyword()) {
		switch (ValueForKey(tEventTableKeyword)) {
		case tEventKeywordAnimation: {
			sInitAnimationEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pActor = &m_pActors[actor];
			cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
			if (strcmp(cEventList::m_Keyword, "CB_IDLE") != 0) {
				desc.m_Name = String24(cEventList::m_Keyword);
			}
			else {
				desc.m_Name = String24("IDLE_LOOP");
			}

			desc.m_Duration = GetFloat();
			desc.m_Speed = GetFloat();
			__NewEvent(new cAnimationEvent(desc));
			break;
		}
		default:
			Barf();
			break;
		case tEventKeywordExpression: {
			sInitExpressionEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pActor = &m_pActors[actor];
			desc.m_Expression = GetValue(tEventTableExpression);
			desc.m_Length = GetFloat();
			if (actor != 0) {
				desc.m_pActor->SetFaceTexturesRequired();
			}

			__NewEvent(new cExpressionEvent(desc));
			break;
		}
		case tEventKeywordPosition: {
			sInitActorPositionEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pActor = &m_pActors[actor];
			desc.m_pMarker = (cFoyerStartPos*) GetObject(1);
			__NewEvent(new cActorPositionEvent(desc));
			break;
		}
		case tEventKeywordMotion: {
			sInitActorMotionEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pActor = &m_pActors[actor];
			desc.m_pSpline = (cSpline*) GetObject(1);
			__NewEvent(new cActorMotionEvent(desc));
			break;
		}
		case tEventKeywordLinkTo: {
			sInitActorLinkEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pActor = &m_pActors[actor];
			desc.m_pMobile = (cGeneralMobile*) GetObject(1);
			GetVector(&desc.m_Offset.x);
			__NewEvent(new cActorLinkEvent(desc));
			break;
		}
		}
	}
}

// FUNCTION: LEGORACERS2 0x47d420
void cEventList::KeywordCinematic()
{
	sInitCinematicEvent desc;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pList = this;

	while (GetSecondaryKeyword()) {
		switch (ValueForKey(tEventTableKeyword)) {
		case tEventKeywordShot: {
			desc.m_Kind = GetValue(tEventTableShot);
			intptr_t firstActor = (intptr_t) GetObject(0); // PORT
			if (!firstActor) {
				firstActor = GetActor();
			}
			desc.m_FirstObject = firstActor;

			if (desc.m_Kind != tShotObjectStatic) {
				intptr_t secondActor = (intptr_t) GetObject(0);
				if (!secondActor) {
					secondActor = GetActor();
				}
				desc.m_SecondObject = secondActor;
			}
			break;
		}
		case tEventKeywordZoom:
			desc.m_ZoomMode = GetValue(tEventTableZoom);
			if (desc.m_ZoomMode == tEventZoomValue || desc.m_ZoomMode == tEventZoomCustomSize) {
				desc.m_ZoomValue = GetFloat();
			}
			break;
		case tEventKeywordLength:
			desc.m_maxDuration = GetFloat();
			break;
		case tEventKeywordTracking:
			desc.m_TrackingRate = GetFloat();
			break;
		case tEventKeywordStartRelative:
			desc.m_StartMode = tShotStartRelative;
			GetVector(&desc.m_StartOffset.x);
			break;
		case tEventKeywordEndRelative:
			GetVector(&desc.m_EndOffset.x);
			break;
		case tEventKeywordTargetOffset:
			GetVector(&desc.m_Offset.x);
			break;
		default:
			Barf();
			break;
		}
	}

	if (desc.m_EndOffset == Vector(0.0f, 0.0f, 0.0f)) {
		desc.m_EndOffset = desc.m_StartOffset;
	}

	__NewEvent(new cCinematicEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47d650
void cEventList::KeywordGlobal()
{
	while (GetSecondaryKeyword()) {
		switch (ValueForKey(tEventTableKeyword)) {
		case tEventKeywordName:
			cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 1, 1, 1);
			m_ScriptName = String24(cEventList::m_Keyword);
			break;
		case tEventKeywordLength:
			m_EndTime = GetFloat();
			break;
		case tEventKeywordCarPosition: {
			m_HasCarPosition = 1;
			m_pCarPosition = (cFoyerStartPos*) GetObject(1);
			Matrix matrix;
			matrix = m_pCarPosition->m_Rot;
			float x = matrix.m[0][2];
			m_CarDirection.x = x;
			float y = matrix.m[1][2];
			m_CarDirection.y = y;
			float z = matrix.m[2][2];
			m_CarDirection.z = z;
			break;
		}
		case tEventKeywordFigPosition:
			m_HasFigPosition = 1;
			m_pFigPosition = (cFoyerStartPos*) GetObject(1);
			break;
		case tEventKeywordSetActor: {
			cObject* obj = GetObject(0);
			m_pActors[m_ActorCount].SetSkeleton((cSkeleton*) (void*) obj);
			if (!obj) {
				m_pActors[m_ActorCount].m_Mode = ValueForKey(tEventTableActor);
			}

			cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
			if (strcmp(cEventList::m_Keyword, "CB_IDLE") != 0) {
				m_pActors[m_ActorCount].m_NameA = String24(cEventList::m_Keyword);
			}
			else {
				m_pActors[m_ActorCount].m_NameA = String24("IDLE_LOOP");
			}

			m_ActorCount++;
			break;
		}
		case tEventKeywordSetSound:
			KeywordSetSound();
			break;
		case tEventKeywordSavePositions:
			m_SavePositions = 1;
			break;
		case tEventKeywordStory:
			m_StoryScript = GetValue(tEventTableStory);
			break;
		case tEventKeywordNoCancel:
			m_CanCancel = 0;
			break;
		case tEventKeywordTrigger:
			m_ValidTriggerObject = (intptr_t) GetObject(0); // PORT
			if (!m_ValidTriggerObject) {
				m_ValidTriggerObject = GetActor();
			}
			break;
		case tEventKeywordHotspot:
			m_JumpPointWorld = GetInt();
			break;
		case tEventKeywordDontFade:
			m_FadeIn = 0;
			break;
		default:
			Barf();
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x47d8e0
void cEventList::KeywordSetSound()
{
	sCutsceneSlot* entry = &m_Sounds[m_SoundCount++];
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	entry->m_Name = String24(cEventList::m_Keyword);

	while (GetSecondaryKeyword()) {
		switch (ValueForKey(tEventTableKeyword)) {
		case tEventKeywordSample:
			cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 1, 1, 1);
			entry->m_File = sFileName(cEventList::m_Keyword);
			break;
		case tEventKeywordLooped:
			entry->m_Looped = 1;
			break;
		case tEventKeywordBindTo: {
			cObject* obj = GetObject(0);
			entry->m_pObj = obj ? obj : (cObject*) this;
			entry->m_HasObj = obj != 0;
			break;
		}
		default:
			Barf();
			break;
		}
	}

	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sInitSoundEffect desc(entry->m_Name, entry->m_File, String24(""));
	desc.m_Positional = entry->m_HasObj;
	desc.m_Looped = entry->m_Looped;
	sound->SfxAddSound(&desc, entry->m_pObj, 0);
	entry->m_pSound = sound->SfxGetSound(entry->m_pObj, &entry->m_Name);
}

// FUNCTION: LEGORACERS2 0x47db60
void cEventList::KeywordSound()
{
	sInitSoundEvent desc;
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	String24 name(cEventList::m_Keyword);

	int i = 0;
	sCutsceneSlot* entry = m_Sounds;

	if (0 < m_SoundCount) {
		do {
			if (name == entry->m_Name) {
				desc.m_Time = cEventList::m_TimeStamp;
				desc.m_pList = this;
				desc.m_SoundIndex = i;
				__NewEvent(new cSoundEvent(desc));
				return;
			}

			i++;
			entry++;
		} while (i < m_SoundCount);
	}
}

// FUNCTION: LEGORACERS2 0x47dc30
void cEventList::KeywordSubtitle()
{
	sInitTextBoxEvent desc;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pList = this;
	desc.m_Speaker = GetValue(tEventTableSpeaker);
	cAsciiParser::GetNextString(cEventList::m_pCurrent, cEventList::m_pEnd, cEventList::m_Keyword, 0, 1, 1);
	desc.m_Name = String24(cEventList::m_Keyword);
	desc.m_Duration = GetFloat();
	__NewEvent(new cTextBoxEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47dce0
void cEventList::KeywordTime()
{
	cEventList::m_TimeStamp = GetFloat();
}

// FUNCTION: LEGORACERS2 0x47dcf0
void cEventList::KeywordYesNo()
{
	sInitScriptedEvent desc;
	desc.m_pList = this;
	desc.m_Time = cEventList::m_TimeStamp;
	__NewEvent(new cYesNoEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47dd40
void cEventList::KeywordEffect()
{
	switch (GetValue(tEventTableKeyword)) {
	case tEventKeywordFade:
		KeywordFade();
		break;
	case tEventKeywordShake:
		KeywordShake();
		break;
	case tEventKeywordSmoke:
		KeywordSmoke();
		break;
	}
}

// FUNCTION: LEGORACERS2 0x47dd70
void cEventList::KeywordFade()
{
	sInitScreenFadeEvent desc;
	desc.m_pList = this;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_FadeDirection = GetValue(tEventTableFade);
	__NewEvent(new cScreenFadeEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47ddd0
void cEventList::KeywordShake()
{
	sInitScriptedEvent desc;
	desc.m_pList = this;
	desc.m_Time = cEventList::m_TimeStamp;
	__NewEvent(new cCameraShakeEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47de20
void cEventList::KeywordSmoke()
{
	sInitSmokeEvent desc;
	desc.m_pList = this;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pMarker = (cFoyerStartPos*) GetObject(1);
	__NewEvent(new cSmokeEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47de80
void cEventList::KeywordSpinner()
{
	sInitSpinnerEvent desc;
	desc.m_pList = this;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pSpinner = (cSpinner*) GetObject(1);
	desc.m_Speed = GetFloat();
	__NewEvent(new cSpinnerEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47dee0
void cEventList::KeywordMobile()
{
	cObject* obj = GetObject(1);

	while (GetSecondaryKeyword()) {
		cScriptedEvent* ev;

		switch (ValueForKey(tEventTableKeyword)) {
		default:
			Barf();
			continue;
		case tEventKeywordFade: {
			sInitMobileFadeEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pObject = obj;
			desc.m_Fading = GetInt();
			ev = new cMobileFadeEvent(desc);
			break;
		}
		case tEventKeywordMotion: {
			sInitMobileMotionEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_Linker = GetInt();
			desc.m_pMobile = (cGeneralMobile*) obj;
			desc.m_pSpline = (cSpline*) GetObject(1);
			desc.m_Flag = GetInt();
			desc.m_Duration = GetFloat();
			ev = new cMobileMotionEvent(desc);
			break;
		}
		case tEventKeywordPosition: {
			sInitMobilePositionEvent desc;
			desc.m_Time = cEventList::m_TimeStamp;
			desc.m_pList = this;
			desc.m_pMobile = (cGeneralMobile*) obj;
			desc.m_pMarker = (cFoyerStartPos*) GetObject(1);
			ev = new cMobilePositionEvent(desc);
			break;
		}
		}

		__NewEvent(ev);
	}
}

// FUNCTION: LEGORACERS2 0x47e020
void cEventList::KeywordJibber()
{
	sInitJibberEvent desc;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pList = this;
	desc.m_Jibber = GetValue(tEventTableJibber);
	__NewEvent(new cJibberEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47e080
void cEventList::KeywordRenderSleep()
{
	sInitRenderSleepEvent desc;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pList = this;
	desc.m_pObject = GetObject(1);
	desc.m_RenderSleep = GetInt();
	__NewEvent(new cRenderSleepEvent(desc));
}

// FUNCTION: LEGORACERS2 0x47e0e0
void cEventList::KeywordSparkyMenu()
{
	sInitScriptedEvent desc;
	desc.m_Time = cEventList::m_TimeStamp;
	desc.m_pList = this;
	__NewEvent(new cSparkyMenuEvent(desc));
}
