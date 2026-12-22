#ifndef TEXTBOX_H
#define TEXTBOX_H

#include <stddef.h>
#include "Game Code/Overlay/HUD Widget.h"
#include "Engine/Objects/Object Control.h"

struct cOverlay;
class cTextString;
class cSoundVoice;

// Speech bubbles (0x4377c0 - 0x439070): a text box object (cTextBox, vtable 0x530a10) that shows a
// speaker's text a line at a time inside a nine-patch frame with the speaker's icon and plays the
// speaker's "Jibber" voice clips, and the manager object (cTextBoxManager, vtable 0x530a68, name
// "Text Box Manager") that owns one box. All class and member names are guesses from behaviour.


// The sprite table at 0x554488 is cOverlayTextureManager (Overlay Textures.h): the 9 frame pieces at index 40,
// the cursor at 49, the speaker icons from 50.


// One entry of the speaker table at 0x543728 (63 entries, 0x14 bytes).
// SIZE 0x14
struct sTextBoxSpeaker {
	int m_TextId;       // 0x00 localised text for the speaker's name
	int m_Icon;         // 0x04 index into cOverlayTextureManager::TextureInfo, -1 none
	int m_VoiceSet;     // 0x08 index into g_textBoxVoices
	const char* m_pName; // 0x0c
	int m_Model;      // 0x10 UNSURE-NAME
};

// One entry of the voice set table at 0x5436e0 (0x0c bytes).
// SIZE 0x0c
struct sTextBoxVoiceSet {
	int m_Count;        // 0x00 number of clips
	const char* m_pKey;  // 0x04 sound name prefix; the clip is "<key><n>"
	const char* m_pStem; // 0x08 file stem
};


// Speaker of a text box / NPC text. PS2 names the type; the enumerators are ours (UNSURE-NAME), from the name
// strings of the speaker table g_textBoxSpeakers (entry 38 has an empty name string; named from its name text key NPC_NM_BERG "The Berg").
enum eNPCType {
	tNPCTypeNone = -1,
	tNPCTypeSparky = 0, tNPCTypeMrCunningham = 1, tNPCTypePippin = 2, tNPCTypeBaronRosso = 3, tNPCTypeJohnnyThunder = 4, tNPCTypeCassiopeia = 5,
	tNPCTypeMac = 6, tNPCTypeFrankieSolido = 7, tNPCTypeWorkman2 = 8, tNPCTypePostman = 9, tNPCTypeFireman = 10, tNPCTypePoliceman = 11,
	tNPCTypeWorkman1 = 12, tNPCTypeWorkman3 = 13, tNPCTypeProfessor = 14, tNPCTypeForeman = 15, tNPCTypeDoctor = 16, tNPCTypeNurse = 17,
	tNPCTypeLighthouseKeeper = 18, tNPCTypeJan = 19, tNPCTypeGillian = 20, tNPCTypeSuzie = 21, tNPCTypeSteve = 22, tNPCTypeGenericMale1 = 23,
	tNPCTypeGenericMale2 = 24, tNPCTypeGenericMale3 = 25, tNPCTypeGenericFemale1 = 26, tNPCTypeGenericFemale2 = 27, tNPCTypeGenericFemale3 = 28, tNPCTypeCoastguard = 29,
	tNPCTypeFisherman = 30, tNPCTypeSamSanister = 31, tNPCTypeSlyboots = 32, tNPCTypeAchu = 33, tNPCTypeTribesman1 = 34, tNPCTypeTribesman2 = 35,
	tNPCTypeAlexisSanister = 36, tNPCTypeMike = 37, tNPCTypeBerg = 38, tNPCTypeEskimo1 = 39, tNPCTypeEskimo2 = 40, tNPCTypeRoss = 41,
	tNPCTypeCrystal = 42, tNPCTypeCosmo = 43, tNPCTypeScooter = 44, tNPCTypeArcticDoc = 45, tNPCTypeRigel = 46, tNPCTypeBB = 47,
	tNPCTypeDoc = 48, tNPCTypeVega = 49, tNPCTypeAltair = 50, tNPCTypeScientist = 51, tNPCTypeAntares = 52, tNPCTypeRocketRacer = 53,
	tNPCTypeLightor = 54, tNPCTypeWarrior = 55, tNPCTypeHalloween = 56, tNPCTypeXmas2 = 57, tNPCTypeBeigeRacer = 58, tNPCTypeXmas1 = 59,
	tNPCTypeGreenRacer = 60,
	tNPCTypePlayer1 = 61,
	tNPCTypePlayer2 = 62
};
// UNSURE-ENUM: count from the 63-entry speaker table g_textBoxSpeakers (0..0x3c named speakers,
// 0x3d / 0x3e = player 1 / 2 in cTextBox::Begin) and the -1 default of cTalkEvent; a trailing count enumerator unattested

// Voice mode of a text box (PS2 Text Box.h).
enum eTextBoxJibberFlags {
	tTextBoxJibberFlagNormal = 0,
	tTextBoxJibberFlagNoJibber = 1,
	tTextBoxJibberFlagAngry = 2
};

// Speaker ids 0x3d / 0x3e are the two players ("~~1UP" / "~~2UP"); their icon and voice come from
// the player slot.
// SIZE 0x18e0
// PS2 sInitTextBox (cTextBox::cTextBox(sInitTextBox*), HIGH): the head only, copied from a temporary head
// (no PS2 layout; the manager builds it like sInitTextBoxManager).
struct sInitTextBox : public sInitCObject {
	sInitTextBox(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// VTABLE: LEGORACERS2 0x530a10
class cTextBox : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cTextBox(sInitTextBox* p_desc);
	virtual ~cTextBox();
	void InitialiseObject();           // slot 4: init
	int UpdateObject(float p_dt);    // VTable0x18: slot 6: update
	void ShutDownObject();           // slot 7: shut down
	// FUNCTION: LEGORACERS2 0x4379f0
	virtual int GetObjectSize() { return sizeof(*this); }

	void Begin(wchar_t* p_text, const sPoint& p_pos, const sPoint& p_size, int p_speaker, eTextBoxJibberFlags p_mode,
					  int p_maxLines, int p_player);                          // show a text
	void End();                                                      // hide (not in this unit's scope)
private:
	// private: the .bss order of their local statics needs the access letter A.
	float SplitUpText(wchar_t* p_text, const sPoint& p_width);                // lay out; returns the height
	void CopyOverText(wchar_t* p_text, wchar_t* p_out, int p_max, int& p_consumed, int& p_copied);
public:
	int CheckForButtonString(const wchar_t* p_text, wchar_t*& p_out);           // "~~ACC" etc: control text
	void SetTextSpeed(float p_speed);
	int CheckForDownPress();                                                       // a local human player is pressing a button
	void StartJibber();                                                      // start the voice
	void EndJibber();                                                      // stop the voice
	void UpdateJibber(float p_dt);                                            // keep the voice going
	cSoundVoice* GetRandomJibber(int p_speaker, int& p_last);                    // start a random clip

	int Active;                        // 0x58
	int CurrNPCID;                       // 0x5c index into g_textBoxSpeakers
	int TextFinished;                          // 0x60
	eTextBoxJibberFlags m_JibberFlags;          // 0x64 1: silent, 2: warrior voice
	int m_PlayerIndex;                        // 0x68 player index for "XXX" (name) and the control texts
	float TextSpeed;                       // 0x6c
	cSoundVoice* pJibberSound;                // 0x70
	int CurrJibberIndex;               // 0x74 current jibber clip index, -1 none (PS2 CurrJibberIndex)
	float SoundTimer;                   // 0x78
	cOverlay* pOverlay[11];       // 0x7c 9 frame pieces, icon, cursor
	cTextString* pNameString;                // 0xa8 the speaker's name
	cTextString* pString[4];        // 0xac
	int PrevStringIndex;                          // 0xbc line text used last
	wchar_t Lines[24][0x80];           // 0xc0 the laid out lines
	int MaxLines;                      // 0x18c0 lines shown at a time
	int NumLines;                      // 0x18c4
	int NumLinesDisplayed;                       // 0x18c8 next line to show
	sPoint TextBoxPos;                         // 0x18cc (PS2 sPoint)
	float TextBoxTimer;                       // 0x18d4
	float LineWaitTime;                        // 0x18d8 time until the next line
	float TextBoxCharTime;                   // 0x18dc seconds per character
};

// PS2 sInitTextBoxManager (cTextBoxManager::cTextBoxManager(sInitTextBoxManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitTextBoxManager : public sInitCObject {
	sInitTextBoxManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// SIZE 0x5c
// VTABLE: LEGORACERS2 0x530a68
class cTextBoxManager : public cObject {
public:
	cTextBoxManager(sInitTextBoxManager* p_desc);   // 0x438e50 (another unit's)
	virtual ~cTextBoxManager();
	void InitialiseObject();                    // slot 4: create the box
	void ShutDownObject();                    // slot 7: destroy it
	// FUNCTION: LEGORACERS2 0x438e80
	virtual int GetObjectSize() { return sizeof(*this); }

	// The speech bubble calls of the voice player (NPC Text.cpp; stubs in stubs_ui.cpp).
	cTextBox* StartTextBox(wchar_t* p_text, const sPoint& p_a, const sPoint& p_b, eNPCType p_id, eTextBoxJibberFlags p_jibberFlags, int p_mode, int p_arg);
	void EndAllTextBoxes(); // PS2 name: ends the active box
	void SetTextSpeed(float p_speed);
	void OverrideTextBoxCharTime(float p_speed);
	float ResetTextBoxCharTime();

	cTextBox* Boxes[1]; // 0x58
};

#endif // TEXTBOX_H
