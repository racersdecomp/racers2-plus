#include "Engine/Core/Speed Conversion.h"
#include "Game Code/NPC/NPC Text.h"
#include "Engine/Core/maths.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Car Builder/Car Builder.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Overlay/Text Box.h"
#include "Engine/Core/Localisation Strings.h"
#include "Game Code/Character Builder/Character Builder.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Engine/Sound/PC Sound Engine.h"

#include <stdio.h>

// Static initialisers of this unit: 0x45f9c0/0x45f9d0 (2 pi, from maths.h).

// The voice file name formats: char arrays at the head of this unit's .data (ahead of the tables below).
// GLOBAL: LEGORACERS2 0x543694
char g_voiceFileFormat[] = "Game Data\\Sounds\\Voices\\%s%d.vag";

// GLOBAL: LEGORACERS2 0x5436b8
char g_voiceFileFormatPadded[] = "Game Data\\Sounds\\Voices\\%s0%d.vag";

// FUNCTION: LEGORACERS2 0x45f9e0
cNPCTextManager::cNPCTextManager(sInitNPCTextManager* p_desc)
	: cObject(tGeneral, p_desc, 0), m_pManager(0), m_Id(-1), m_VoiceMode(tTextBoxJibberFlagNormal)
{
}

// The deleting destructor is at 0x45fa30.
// SYNTHETIC: LEGORACERS2 0x45fa30
// cNPCTextManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x45fa50
cNPCTextManager::~cNPCTextManager()
{
}

// FUNCTION: LEGORACERS2 0x45fa60
void cNPCTextManager::InitialiseObject()
{
	cObject::InitialiseObject();
	m_pManager = gTheGameManager.pTextBoxManager;
}

// FUNCTION: LEGORACERS2 0x45fa80
int cNPCTextManager::UpdateObject(float p_time)
{
	if (m_Id != -1 && m_Time >= 0.0f) {
		m_Time = m_Time - p_time * m_Speed;
		if (m_Time <= 0.0f) {
			RemoveNPCText((eNPCType) m_Id);
		}
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x45fad0
void cNPCTextManager::SetTimerSpeed(float p_speed)
{
	m_Speed = p_speed;
	m_pManager->SetTextSpeed(p_speed);
}

// Bubble position / size for the car builder prompts.
// GLOBAL: LEGORACERS2 0x532618
const float g_npcBubbleX = 0.15f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53261c
const float g_npcBubbleY = 0.8275f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532620
const float g_npcBubbleWidth = 0.7f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532624
const float g_npcBubbleHeight = 0.0f; // UNSURE-NAME

// Show the bubble for a prompt: p_kind selects the text and where the bubble goes.
// FUNCTION: LEGORACERS2 0x45faf0
void cNPCTextManager::StartNPCText(eNPCType p_type, eNPCTextType p_kind, float p_time, int p_arg)
{
	int textId;
	sPoint bubblePos;
	sPoint bubbleSize;
	bubblePos.m_X = 0.0f;
	bubblePos.m_Y = 0.0f;
	bubbleSize.m_X = 0.0f;
	bubbleSize.m_Y = 0.0f;
	eTextBoxJibberFlags flag = tTextBoxJibberFlagNormal;

	if (p_type != tNPCTypeSparky) {
		return;
	}

	switch (p_kind) {
	case tNPCTextSave:
		textId = 0x35;
		bubblePos = sPoint(0.2f, 0.2f);
		bubbleSize = sPoint(0.6f, 0.0f);
		break;
	case tNPCTextTrack1:
		textId = 0x34;
		goto position;
	case tNPCTextBonus:
		textId = 0x8a;
	position:
		{
			cHUDManager* mgr = gTheGameManager.pHUDManager;
			bubblePos = *mgr->HUDPositions.GetHUDPosition(10);
			bubbleSize = *mgr->HUDPositions.GetHUDPosition(11);
		}
		break;
	case tNPCTextCharacterBuilder:
		switch (gTheGameManager.pSecondaryManager->m_pCharacterBuilder->m_Step) {
		case cCharacterBuilderManager::eBuilderHead:
			textId = 0x36;
			break;
		case cCharacterBuilderManager::eBuilderHat:
			textId = 0x37;
			break;
		case cCharacterBuilderManager::eBuilderTorso:
			textId = 0x38;
			break;
		case cCharacterBuilderManager::eBuilderLegs:
			textId = 0x39;
			break;
		case cCharacterBuilderManager::eBuilderConfirm:
			textId = 0x3a;
			break;
		case cCharacterBuilderManager::eBuilderFinished:
			textId = 0x3b;
			break;
		default:
			return;
		}
		bubblePos = sPoint(0.45f, 0.8f);
		bubbleSize = sPoint(0.5f, 0.0f);
		flag = tTextBoxJibberFlagNoJibber;
		break;
	case tNPCTextCarBuilder: {
		cCarBuilderManager* screen = gTheGameManager.pSecondaryManager->pCarBuilder;
		int flags; // the screen's flag bits
		switch (screen->GetState(flags))  {
		case CBP_Intro:
			if (gpRaceData->AdventureMode != 0) {
				switch (gpRaceData->WorldID) {
				case tWorldArctic:
					textId = 0x214;
					break;
				case tWorldDino:
					textId = 0x212;
					break;
				case tWorldMars:
					textId = 0x213;
					break;
				case tWorldXalax:
					textId = 0x215;
					break;
				default:
					textId = 0x3c;
					break;
				}
			}
			else {
				textId = 0x3c;
			}
			break;
		case CBP_TopBar:
			textId = (flags & 0x10) ? 0x3e : 0x3d;
			break;
		case CBP_PreBuiltCar:
			textId = (flags & 0x20) ? 0x40 : 0x3f;
			break;
		case CBP_BuildStart:
			textId = (flags & 0x80) ? 0x44 : 0x43;
			break;
		case CBP_Chassis:
			textId = (flags & 0x400) ? 0x46 : 0x45;
			break;
		case CBP_Bricks:
			textId = (flags & 0x800) ? 0x48 : 0x47;
			break;
		case CBP_PlaceBrick:
			textId = (flags & 0x800) ? 0x4a : 0x49;
			break;
		case CBP_UseCar:
			textId = (flags & 4) ? 0x4b : 0x41;
			break;
		case CBP_Finished:
			textId = (flags & 4) ? 0x4c : 0x42;
			break;
		case CBP_SaveCar:
			textId = 0x219;
			break;
		case CBP_GarageFull:
			textId = 0x21a;
			break;
		default:
			return;
		}
		bubblePos = sPoint(g_npcBubbleX, g_npcBubbleY);
		bubbleSize = sPoint(g_npcBubbleWidth, g_npcBubbleHeight);
		flag = tTextBoxJibberFlagNoJibber;
		break;
	}
	default:
		return;
	}

	RemoveNPCText();
	wchar_t* text = 0;
	gTheGameManager.pLocalisationStringsManager->GetString(textId, text);
	m_Time = p_time;
	m_Id = 0;
	m_pBubble = m_pManager->StartTextBox(text, bubblePos, bubbleSize, tNPCTypeSparky, flag, 2, p_arg);
}

// FUNCTION: LEGORACERS2 0x45fe80
int mywcslen(wchar_t* p_text)
{
	int n = 0;
	while (*p_text++ != 0) {
		n++;
	}
	return n + 5;
}

// FUNCTION: LEGORACERS2 0x45feb0
void cNPCTextManager::StartNPCText(eNPCType p_id, const String24& p_key, float p_time, int p_arg)
{
	cHUDPositions* list = &gTheGameManager.pHUDManager->HUDPositions;
	sPoint bubblePos = *list->GetHUDPosition(10);
	sPoint bubbleSize = *list->GetHUDPosition(11);
	RemoveNPCText();
	wchar_t* text = 0;
	gTheGameManager.pLocalisationStringsManager->GetString(p_key, text);
	m_Time = p_time;
	m_Id = p_id;
	m_pBubble = m_pManager->StartTextBox(text, bubblePos, bubbleSize, p_id, m_VoiceMode, 2, p_arg);
	float speed = m_pManager->ResetTextBoxCharTime();
	int length = mywcslen(text);
	if ((float) length * speed > p_time - 0.5f) {
		m_pManager->OverrideTextBoxCharTime((p_time - 0.5f) / (float) length);
	}
}

// FUNCTION: LEGORACERS2 0x45ffb0
void cNPCTextManager::StartNPCText(eNPCType p_id, int p_textId, float p_time, int p_arg)
{
	cHUDPositions* list = &gTheGameManager.pHUDManager->HUDPositions;
	sPoint bubblePos = *list->GetHUDPosition(10);
	sPoint bubbleSize = *list->GetHUDPosition(11);
	RemoveNPCText();
	wchar_t* text = 0;
	gTheGameManager.pLocalisationStringsManager->GetString(p_textId, text);
	m_Time = p_time;
	m_Id = p_id;
	m_pBubble = m_pManager->StartTextBox(text, bubblePos, bubbleSize, p_id, m_VoiceMode, 2, p_arg);
}

// FUNCTION: LEGORACERS2 0x460050
void cNPCTextManager::RemoveNPCText(eNPCType p_id)
{
	if (m_Id == p_id) {
		RemoveNPCText();
	}
}

// FUNCTION: LEGORACERS2 0x460070
void cNPCTextManager::RemoveNPCText()
{
	if (m_Id != -1) {
		if (m_pBubble && m_pBubble->Active) {
			m_pBubble->End();
			m_pBubble = 0;
		}
		m_Id = -1;
	}
}

// FUNCTION: LEGORACERS2 0x4600a0
int* cNPCTextManager::GetNPCList(int p_world, int& p_count)
{
	int* list;
	p_count = 0;
	switch (p_world) {
	case tWorldSandyBay:
		list = SandyNPCs;
		p_count = NumSandyNPCs;
		break;
	case tWorldArctic:
		list = ArcticNPCs;
		p_count = NumArcticNPCs;
		break;
	case tWorldDino:
		list = DinoNPCs;
		p_count = NumDinoNPCs;
		break;
	case tWorldMars:
		list = MarsNPCs;
		p_count = NumMarsNPCs;
		break;
	case tWorldXalax:
		list = XalaxNPCs;
		p_count = NumXalaxNPCs;
		break;
	default:
		list = SecondaryNPCs;
		p_count = NumSecondaryNPCs;
		break;
	}
	return list;
}

// FUNCTION: LEGORACERS2 0x460130
unsigned int cNPCTextManager::GetJibberMask(int p_speaker)
{
	int count;
	int* list = GetNPCList(p_speaker, count);
	unsigned int mask = 0;
	for (int i = 0; i < count; i++, list++) {
		int bit = g_textBoxSpeakers[*list].m_VoiceSet;
		if (bit != -1) {
			mask |= 1 << bit;
		}
	}
	return p_speaker == -1 ? 0 : (mask | 0x26);
}

// FUNCTION: LEGORACERS2 0x460190
void cNPCTextManager::LoadNPCs(int p_speaker)
{
	gTheGameManager.pOverlayTextureManager->LoadCharacterFaceTextures(p_speaker);
	unsigned int mask = GetJibberMask(p_speaker);
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24 sample;
	sFileName file;
	for (int bit = 0; bit < 6; bit++) {
		int count;
		if ((mask & (1 << bit)) && (count = g_textBoxVoices[bit].m_Count) > 0) {
			int i = 1;
			do {
				sprintf(sample.Name, "%s%d", g_textBoxVoices[bit].m_pKey, i);
				if (i < 10) {
					sprintf(file.Name, g_voiceFileFormatPadded, g_textBoxVoices[bit].m_pStem, i);
				} else {
					sprintf(file.Name, g_voiceFileFormat, g_textBoxVoices[bit].m_pStem, i);
				}
				sInitSoundEffect desc(sample, file, Name, 0);
				sound->SfxAddSound(&desc, this, 0);
				i++;
			} while (i - 1 < count);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4603e0
void cNPCTextManager::DestroyNPCs(int p_speaker)
{
	unsigned int mask = GetJibberMask(p_speaker);
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24 name;
	for (int i = 5; i >= 0; i--) {
		if ((mask & (1 << i))) {
			for (int j = g_textBoxVoices[i].m_Count - 1; j >= 0; j--) {
				sprintf(name.Name, "%s%d", g_textBoxVoices[i].m_pKey, j + 1);
				cSoundVoice* voice = sound->SfxGetSound(this, &name);
				if (voice) {
					sound->SfxRemoveSound(voice);
				}
			}
		}
	}
	gTheGameManager.pOverlayTextureManager->RemoveCharacterFaceTextures(p_speaker);
}
