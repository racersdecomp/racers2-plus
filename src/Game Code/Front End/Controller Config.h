#ifndef CONTROLCONFIG_H
#define CONTROLCONFIG_H

#include "Engine/Input/Input Device.h"
#include "Game Code/Game Control/Game Data.h" // eLanguageType

#include "Game Code/Front End/Menu Items.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Engine/Core/Vec2.h"

struct cFont;
class cTextString;

// The "controller configuration" screen (0x4131c0 - 0x416b00): a HUD widget (vtable 0x52fae4)
// that lists the nine bindable actions of one player's configuration and lets the player rebind
// them. The names are guesses from the behaviour: a configuration holds a device type (1:
// keyboard, 3: a pad / mouse device) and nine { kind, value } pairs per action; the widget shows
// the key name of every binding and waits for a key press when a row is activated.
//
// The unit also holds the tables of the key names: sButtonString entries (a short text, or a
// localised string id when the id is not -1) and sKeyMap entries (the character a key produces
// for each of the nine languages).

// A text of at most 15 characters stored as UTF-16, or a localised string id.
// SIZE 0x24
struct sButtonString {
	// FUNCTION: LEGORACERS2 0x4132c0
	sButtonString(const char* p_text, int p_id)
	{
		if (p_text != 0) {
			const char* src = p_text;
			wchar_t* dest = &m_Text[0];
			do {
				*dest = *src;
				dest++;
			} while (*src++);
			m_Id = p_id;
			return;
		}

		m_Text[0] = 0;
		m_Id = p_id;
	}

	// The text to show: m_Text, or the localised string; a pad button of a pad device gets its number appended
	// (PS2 sButtonString::GetString(eDeviceType,int,int); its third int is not read by any inlined copy).
	wchar_t* GetString(eDeviceType p_type, int p_index);

	wchar_t m_Text[16]; // 0x00
	int m_Id;           // 0x20 localisation index, -1: use m_text
};

// One character, written as a pair of shorts (the second one is the terminator).
// SIZE 0x04
struct sKeyChar {
	// One constructor with a default argument: arrays are built through its default constructor
	// closure (0x4154d0, annotated in Controller Config.cpp).
	sKeyChar(unsigned char p_ch = 0) : m_Ch(p_ch), m_End(0) {}

	wchar_t m_Ch;  // 0x00
	wchar_t m_End; // 0x02
};

// The character produced by one key for each of the nine languages.
// SIZE 0x28
struct sKeyMap {
	// FUNCTION: LEGORACERS2 0x4153d0
	sKeyMap(int p_key, unsigned char p_c0, unsigned char p_c1, unsigned char p_c2, unsigned char p_c3,
	        unsigned char p_c4, unsigned char p_c5, unsigned char p_c6, unsigned char p_c7, unsigned char p_c8)
	    : m_Key(p_key)
	{
		m_Chars[0] = sKeyChar(p_c0);
		m_Chars[1] = sKeyChar(p_c1);
		m_Chars[2] = sKeyChar(p_c2);
		m_Chars[3] = sKeyChar(p_c3);
		m_Chars[4] = sKeyChar(p_c4);
		m_Chars[5] = sKeyChar(p_c5);
		m_Chars[6] = sKeyChar(p_c6);
		m_Chars[7] = sKeyChar(p_c7);
		m_Chars[8] = sKeyChar(p_c8);
	}

	int m_Key;           // 0x00
	sKeyChar m_Chars[9]; // 0x04
};

// UNSURE-NAME: the rows of the screen (cControllerConfig::m_selected): the device list, the analogue list,
// the bindings, "set defaults" and the done row.
enum eControllerConfigRow {
	tControllerConfigRowDevice = 0,
	tControllerConfigRowAnalog = 1,
	tControllerConfigRowFirstBinding = 2,
	tControllerConfigRowLastBinding = 12,
	tControllerConfigRowDefaults = 13,
	tControllerConfigRowDone = 14,
	tControllerConfigRowCount = 15
};

// UNSURE-NAME: the entries of the device list; an entry the other player holds is left out.
enum eDeviceChoice {
	tDeviceChoiceJoystick1 = 0,
	tDeviceChoiceJoystick2 = 1,
	tDeviceChoiceKeyboard = 2,
	tDeviceChoiceCount = 3
};

// A widget (vtable 0x52fafc, 0xac bytes) that lets the player choose one of a few entries
// (the controller type); it lives in the next unit and is only used through its virtual functions
// here.
typedef cStringSelect cHudChoiceList; // = Menu Items.h cStringSelect (w/g21)

// SIZE 0x18c
// VTABLE: LEGORACERS2 0x52fae4
class cControllerConfig : public cHudWidget {
public:
	static wchar_t* GetUnicodeStringFromMapping(eDeviceType p_type, const sLegoControllerMappings::sMapping& p_binding); // 0x4155b0 (PS2 cControllerConfig::GetUnicodeStringFromMapping)
	cControllerConfig();                                                     // 0x415760

	virtual void FindMenuItemBounds();                                          // 0x416130 slot 0
	virtual void Initialise(cFont* p_font);                                   // 0x4157f0 slot 1
	virtual void ShutDown();                                          // 0x4158b0 slot 2
	virtual void End();                                          // 0x415a60 slot 3
	virtual int Update(int& p_out, const sEdgeControlData& p_input);                    // 0x415ae0 slot 4
	virtual void SetClipWindow(const sPoint& p_a, const sPoint& p_b);                    // 0x416090 slot 5

	void Begin(int p_id, const sPoint& p_pos, int p_index, const sLegoControllerMappings& p_config, const sLegoControllerMappings* p_other,
	                  int p_wrap);
	void SetUpOptions();
	void HighlightOption(int p_index, int p_on);
	float GetMaxOptionStringWidth();
	float GetMaxButtonStringWidth();
	void GetMapping(sLegoControllerMappings& p_out); // 0x416a80 (PS2 cControllerConfig::GetMapping)
	int HasOtherPlayerAlreadyMappedThisButton(int p_value, int p_kind, eDeviceType p_type) const;

	sPoint m_Pos;                  // 0x48
	float m_ExtentL;              // 0x50
	float m_ExtentR;              // 0x54
	sLegoControllerMappings m_Config;          // 0x58
	const sLegoControllerMappings* m_pOther;    // 0x104 the other player's configuration
	int m_Index;                  // 0x108 player index
	cTextString* m_Texts[15];    // 0x10c
	int m_Selected;               // 0x148 selected row
	cTextString* m_Binds[11];    // 0x14c
	int m_Editing;                // 0x178 row being rebound, -1: none
	cHudChoiceList* m_pList1;      // 0x17c
	cHudChoiceList* m_pList2;      // 0x180
	float m_MaxTextWidth;             // 0x184. UNSURE-NAME
	int m_Waiting;                // 0x188
};
extern wchar_t g_buttonNameBuffer[]; // UNSURE-NAME

#endif // CONTROLCONFIG_H
