#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Controller Config.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Engine/Core/Localisation Strings.h"
#include "Engine/Core/maths.h"

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Core/Vec2.h"
#include "Game Code/Front End/Menu.h"

// 0x4131b0 (jmp thunk) / 0x4131c0: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x55ed48), from maths.h. Not annotated. The thunks at 0x4131d0 - 0x415730 and the
// initialisers behind them build the globals below, in this order.

// GLOBAL: LEGORACERS2 0x52fa80
const float g_ccTextScale = 0.75f; // controller config text scale. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa84
const float g_ccTitleGap = 0.02f; // gap below the controller config title. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa88
const float g_buttonStringMargin = 0.1f; // UNSURE-NAME
// 0x52fb1c is the pooled literal 0.06f (also used by Menu.cpp 0x41dec0): written as a literal (D2).

// Names of the sixteen pad buttons / the 256 keys: the string id of the key name when the id is
// not -1, otherwise the text. Entries 0 - 15 of the first table all use the same string id.
// GLOBAL: LEGORACERS2 0x55e658
sButtonString JoypadLookupTable[16] = {
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c),
	sButtonString(0, 0x23c)
};

// Named after JoypadLookupTable; the name (D10 bucket 0x320, after TWOPI 0x2bb) also gives the
// original .bss order: TWOPI right after g_keyMapsTable, this table last (0x4155b0 loop end).
// GLOBAL: LEGORACERS2 0x55ed50
sButtonString KeyboardLookupTable[256] = {
	sButtonString("", -1),
	sButtonString(0, 844),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("~~BACK", -1),
	sButtonString(0, 845),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("E", -1),
	sButtonString("R", -1),
	sButtonString("T", -1),
	sButtonString("", -1),
	sButtonString("U", -1),
	sButtonString("I", -1),
	sButtonString("O", -1),
	sButtonString("P", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("~~X", -1),
	sButtonString(0, 846),
	sButtonString("", -1),
	sButtonString("S", -1),
	sButtonString("D", -1),
	sButtonString("F", -1),
	sButtonString("G", -1),
	sButtonString("H", -1),
	sButtonString("J", -1),
	sButtonString("K", -1),
	sButtonString("L", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 847),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("X", -1),
	sButtonString("C", -1),
	sButtonString("V", -1),
	sButtonString("B", -1),
	sButtonString("N", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 848),
	sButtonString(0, 849),
	sButtonString(0, 850),
	sButtonString(0, 851),
	sButtonString(0, 852),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 853),
	sButtonString("", -1),
	sButtonString(0, 854),
	sButtonString(0, 855),
	sButtonString(0, 856),
	sButtonString(0, 857),
	sButtonString(0, 858),
	sButtonString(0, 859),
	sButtonString(0, 860),
	sButtonString(0, 861),
	sButtonString(0, 862),
	sButtonString(0, 863),
	sButtonString(0, 864),
	sButtonString(0, 865),
	sButtonString(0, 866),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 867),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 868),
	sButtonString(0, 869),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 870),
	sButtonString("", -1),
	sButtonString(0, 871),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 872),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString(0, 873),
	sButtonString(0, 874),
	sButtonString(0, 875),
	sButtonString("", -1),
	sButtonString(0, 876),
	sButtonString("", -1),
	sButtonString(0, 877),
	sButtonString("", -1),
	sButtonString(0, 878),
	sButtonString(0, 879),
	sButtonString(0, 880),
	sButtonString(0, 881),
	sButtonString(0, 882),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1),
	sButtonString("", -1)
};

// The characters that the keys 2 - 0x56 produce in the nine languages.
// GLOBAL: LEGORACERS2 0x55e8e8
sKeyMap g_keyMapsTable[28] = {
	sKeyMap(2, 49, 49, 49, 49, 38, 49, 49, 49, 49),
	sKeyMap(3, 50, 50, 50, 50, 233, 50, 50, 50, 50),
	sKeyMap(4, 51, 51, 51, 51, 34, 51, 51, 51, 51),
	sKeyMap(5, 52, 52, 52, 52, 39, 52, 52, 52, 52),
	sKeyMap(6, 53, 53, 53, 53, 40, 53, 53, 53, 53),
	sKeyMap(7, 54, 54, 54, 54, 45, 54, 54, 54, 54),
	sKeyMap(8, 55, 55, 55, 55, 232, 55, 55, 55, 55),
	sKeyMap(9, 56, 56, 56, 56, 95, 56, 56, 56, 56),
	sKeyMap(10, 57, 57, 57, 57, 231, 57, 57, 57, 57),
	sKeyMap(11, 48, 48, 48, 48, 224, 48, 48, 48, 48),
	sKeyMap(12, 43, 47, 45, 45, 41, 223, 39, 39, 43),
	sKeyMap(13, 180, 176, 61, 61, 61, 180, 236, 161, 180),
	sKeyMap(16, 113, 113, 113, 113, 97, 113, 113, 113, 113),
	sKeyMap(17, 119, 119, 119, 119, 122, 119, 119, 119, 119),
	sKeyMap(21, 121, 121, 121, 121, 121, 122, 121, 121, 121),
	sKeyMap(26, 229, 168, 91, 91, 94, 252, 232, 96, 229),
	sKeyMap(27, 168, 42, 93, 93, 36, 43, 43, 43, 168),
	sKeyMap(30, 97, 97, 97, 97, 113, 97, 97, 97, 97),
	sKeyMap(39, 230, 43, 59, 59, 109, 246, 242, 241, 246),
	sKeyMap(40, 248, 180, 39, 39, 249, 228, 224, 180, 228),
	sKeyMap(41, 189, 64, 96, 96, 178, 94, 92, 186, 167),
	sKeyMap(43, 39, 60, 35, 92, 42, 35, 249, 231, 39),
	sKeyMap(44, 122, 122, 122, 122, 119, 121, 122, 122, 122),
	sKeyMap(50, 109, 109, 109, 109, 44, 109, 109, 109, 109),
	sKeyMap(51, 44, 44, 44, 44, 59, 44, 44, 44, 44),
	sKeyMap(52, 46, 46, 46, 46, 58, 46, 46, 46, 46),
	sKeyMap(53, 45, 45, 47, 47, 33, 45, 45, 45, 45),
	sKeyMap(86, 60, 93, 92, 92, 60, 60, 60, 60, 60)
};

// GLOBAL: LEGORACERS2 0x55e8a0
sButtonString g_axisLookupNames[2] = {
	sButtonString("~~DOWNDIR", -1),
	sButtonString("~~UPDIR", -1)
};

// The arrays of sKeyChar above are built through the compiler's default constructor closure (the
// one constructor has a default argument), a void function: hence no `mov eax, ecx`.
// SYNTHETIC: LEGORACERS2 0x4154d0
// sKeyChar::`default constructor closure'

// FUNCTION: LEGORACERS2 0x415570
const wchar_t* cSecondaryManager::GetButtonString(const sLegoControllerMappings& p_mappings, int p_button)
{
	const sMapping* pairs;
	if (p_mappings.m_ChosenDevice == tJoystick) {
		pairs = p_mappings.m_JoystickButtonMappings;
	} else {
		pairs = p_mappings.m_KeyboardButtonMappings;
	}
	return cControllerConfig::GetUnicodeStringFromMapping(p_mappings.m_ChosenDevice, *(pairs + p_button));
}

// The text of entry p_index of a key-name table: the entry's own text, or its localised string; pad buttons of
// the pad type (3) get their number appended (in the function-local buffer UnicodeString, which lands in the
// common block at the end of .bss, 0x6ff400, right before the frame timer's guard).
inline wchar_t* sButtonString::GetString(eDeviceType p_type, int p_index)
{
	// GLOBAL: LEGORACERS2 0x6ff400
	// ?UnicodeString@?1??GetString@sButtonString@@QAEPAGW4eDeviceType@@H@Z@4PAGA
	static wchar_t UnicodeString[0x80];

	wchar_t* text = 0;
	if (m_Id == -1) {
		text = m_Text;
	}
	else {
		gOverlayManager.pLocalisationManager->GetString(m_Id, text);
		if ((m_Id == 0x23c || m_Id == 0x390) && p_type == tJoystick && p_index != -1) {
			int number = p_index + 1;
			wchar_t* dest = UnicodeString;
			const wchar_t* src = text;
			do {
				*dest = *src;
				dest++;
			} while (*src++ != 0);
			dest--;
			*dest = 0x20;
			dest++;
			if (number > 9) {
				*dest = (wchar_t) ((number / 10) % 10) + 0x30;
				dest++;
			}
			*dest = (wchar_t) (number % 10) + 0x30;
			dest++;
			*dest = 0;
			text = UnicodeString;
		}
	}
	return text;
}

// FUNCTION: LEGORACERS2 0x4155b0
wchar_t* cControllerConfig::GetUnicodeStringFromMapping(eDeviceType p_type, const sLegoControllerMappings::sMapping& p_binding)
{
	sButtonString* table = (p_type == tJoystick) ? JoypadLookupTable : KeyboardLookupTable;

	int index = p_binding.Value;
	int kind = p_binding.Kind;
	wchar_t* result = 0;
	if (kind != tMappingButton) {
		result = g_axisLookupNames[kind - 1].GetString(tUnknownDevice, kind - 1);
	}
	else if (table != 0) {
		result = table[index].GetString(p_type, index);
	}

	if (result != 0 && *result != 0) {
		return result;
	}

	int language = gTheGameManager.pSecondaryManager->m_KeyboardLayoutLanguage;
	sKeyMap* map = g_keyMapsTable;
	for (int i = 0; (intptr_t) map < (intptr_t) &g_keyMapsTable[28] /* PORT */; i++, map++) {
		if (map->m_Key == index) {
			return &g_keyMapsTable[i].m_Chars[language].m_Ch;
		}
	}

	return result;
}

// GLOBAL: LEGORACERS2 0x55e898
float g_ccLineGap = g_ccTextScale * 0.05f;

// FUNCTION: LEGORACERS2 0x415760
cControllerConfig::cControllerConfig()
	: cHudWidget(-1), m_Index(0), m_pList1(0), m_pList2(0)
{
	for (int i = 0; i < 15; i++) {
		m_Texts[i] = 0;
	}

	for (int j = 0; j < 11; j++) {
		m_Binds[j] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4157f0
void cControllerConfig::Initialise(cFont* p_font)
{
	pFont = p_font;
	m_pList1 = new cHudChoiceList;
	m_pList1->Initialise(p_font);
	m_pList2 = new cHudChoiceList;
	m_pList2->Initialise(p_font);
}

// FUNCTION: LEGORACERS2 0x4158b0
void cControllerConfig::ShutDown()
{
	if (m_pList2 != 0) {
		m_pList2->ShutDown();
		delete m_pList2;
		m_pList2 = 0;
	}

	if (m_pList1 != 0) {
		m_pList1->ShutDown();
		delete m_pList1;
		m_pList1 = 0;
	}
}

// FUNCTION: LEGORACERS2 0x415930
void cControllerConfig::Begin(int p_id, const sPoint& p_pos, int p_index, const sLegoControllerMappings& p_config,
                                  const sLegoControllerMappings* p_other, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_Pos.m_X = p_pos.m_X;
	m_Pos.m_Y = p_pos.m_Y;
	m_Config = p_config;
	m_Editing = -1;
	m_Index = p_index;
	m_pOther = p_other;
	m_Waiting = 0;
	m_Selected = 0;

	sTextStringProps desc;
	desc.m_font = pFont;
	desc.Layer = 9;
	desc.Scale = g_ccTextScale;

	for (int i = 0; i < 15; i++) {
		if (m_Texts[i] == 0) {
			m_Texts[i] = gOverlayManager.GetTextString(desc, -1);
		}
	}

	for (int j = 0; j < 11; j++) {
		if (m_Binds[j] == 0) {
			m_Binds[j] = gOverlayManager.GetTextString(desc, -1);
		}
	}

	FindMenuItemBounds();
	SetUpOptions();
}

// FUNCTION: LEGORACERS2 0x415a60
void cControllerConfig::End()
{
	if (m_pList2 != 0) {
		m_pList2->End();
	}

	if (m_pList1 != 0) {
		m_pList1->End();
	}

	cTextString** bind = &m_Binds[10];
	for (int i = 0; i < 11; i++, bind--) {
		if (*bind != 0) {
			(*bind)->Free();
			*bind = 0;
		}
	}

	cTextString** text = &m_Texts[14];
	for (int j = 0; j < 15; j++, text--) {
		if (*text != 0) {
			(*text)->Free();
			*text = 0;
		}
	}

	cMenuItem::End();
}

// Two mappings are the same binding when both the input and its kind agree.
static inline int SamePair(const sMapping& p_a, const sMapping& p_b)
{
	return p_a.Value == p_b.Value && p_a.Kind == p_b.Kind;
}

// FUNCTION: LEGORACERS2 0x415ae0
int cControllerConfig::Update(int& p_out, const sEdgeControlData& p_input)
{
	int device = 0;
	p_out = -1;
	if (m_Waiting != 0) {
		if (p_input.Buttons & 1) {
			return 0;
		}

		m_Waiting = 0;
	}

	if (m_Editing > -1) {
		eDeviceType type = m_Config.m_ChosenDevice;
		int count;
		sButtonString* table;
		if (type == tKeyboard) {
			count = 0x100;
			table = KeyboardLookupTable;
		}
		else {
			device = m_Config.m_JoystickDeviceIndex;
			count = 0x10;
			table = JoypadLookupTable;
		}

		if (table == 0) {
			m_Editing = -1;
			return 0;
		}

		cInputDevice* pad = gpInputSystem->GetNextDevice(device, type);
		if (pad == 0) {
			m_Editing = -1;
			return 0;
		}

		int found = 0;
		int pressed = count;
		int i;
		for (i = 0; i < count; i++) {
			if (pad->IsButtonDown(i)) {
				pressed = count;
				if (!found) {
					pressed = i;
				}

				found = 1;
			}
		}

		int kind = tMappingButton;
		if (pressed >= count) {
			int axes = pad->GetAxesNum();
			for (i = 1; i < axes; i++) {
				float v = pad->GetAxisPosition(i);
				if (v < -0.5f) {
					kind = tMappingAxisNegative;
					pressed = i;
					break;
				}

				if (v > 0.5f) {
					kind = tMappingAxisPositive;
					pressed = i;
					break;
				}
			}
		}

		if (HasOtherPlayerAlreadyMappedThisButton(pressed, kind, type) != 0 || pressed >= count ||
		    pressed == gTheGameManager.pSecondaryManager->pControls->GetPauseButton(type)) {
			if (p_input.EdgeButtons == 0 && p_input.EdgeAxesBits == 0) {
				return 0;
			}

			p_out = 2;
			return 0;
		}

		{
			int slot = m_Editing;
			sMapping* base;
			int row;
			if (type == tKeyboard) {
				row = 0;
				if (slot < 2) {
					base = m_Config.m_KeyboardAxisMappings;
				}
				else {
					base = m_Config.m_KeyboardButtonMappings;
					slot -= 2;
				}
			}
			else {
				base = m_Config.m_JoystickButtonMappings;
				row = 2;
				slot -= 2;
			}

			sMapping replacement;
			replacement.Kind = kind;
			replacement.Value = pressed;
			sMapping old = base[slot];
			wchar_t* name = cControllerConfig::GetUnicodeStringFromMapping(type, replacement);
			if (name == 0 || *name == 0) {
				return 0;
			}

			for (; row < 0xb; row++) {
				if (row != m_Editing) {
					// y = the pairs1/pairs2 row, the pairs0 slot written as y + 2 (= row). c2's IV
					// merge keeps the walker with more copy uses, ties go to row*8; a y-family default gives the
					// original's (row-2)*8 walker with y still eliminated. UNSURE-IVMERGE: author form unverified.
					sMapping* other;
					int y = row - 2;
					int other_slot = y + 2;
					if (type == tKeyboard && row < 2) {
						other = m_Config.m_KeyboardAxisMappings;
					}
					else {
						other = type == tKeyboard ? m_Config.m_KeyboardButtonMappings : m_Config.m_JoystickButtonMappings;
						other_slot = y;
					}

					if (SamePair(other[other_slot], replacement)) {
						other[other_slot] = old;
						wchar_t* oldName = cControllerConfig::GetUnicodeStringFromMapping(type, old);
						if (oldName != 0) {
							m_Binds[row]->SetText(oldName, 0xd, 0);
						}

						break;
					}
				}
			}

			base[slot] = replacement;
			wchar_t* newName = cControllerConfig::GetUnicodeStringFromMapping(type, replacement);
			if (newName != 0) {
				m_Binds[m_Editing]->SetText(newName, 0xd, 0);
			}

			m_Editing = -1;
			p_out = 0;
			return 0;
		}
	}

	if (m_Selected == tControllerConfigRowDevice) {
		m_pList1->Update(p_out, p_input);
		if (p_out != -1) {
			int selected = m_pList1->m_Selected;
			int j = 0;
			for (int k = 0; k < tDeviceChoiceCount; k++) {
				switch (k) {
				case tDeviceChoiceJoystick1:
					if (m_pOther->m_ChosenDevice != tJoystick || m_pOther->m_JoystickDeviceIndex != 0) {
						if (selected == j) {
							m_Config.m_ChosenDevice = tJoystick;
							m_Config.m_JoystickDeviceIndex = 0;
						}

						j++;
					}
					break;
				case tDeviceChoiceJoystick2:
					if (m_pOther->m_ChosenDevice != tJoystick || m_pOther->m_JoystickDeviceIndex != 1) {
						if (selected == j) {
							m_Config.m_ChosenDevice = tJoystick;
							m_Config.m_JoystickDeviceIndex = 1;
						}

						j++;
					}
					break;
				case tDeviceChoiceKeyboard:
					if (selected == j) {
						m_Config.m_ChosenDevice = tKeyboard;
						m_Config.m_JoystickDeviceIndex = 0;
					}

					j++;
					break;
				}
			}

			SetUpOptions();
			return 0;
		}
	}

	if (m_Selected == tControllerConfigRowAnalog) {
		m_pList2->Update(p_out, p_input);
		if (p_out != -1) {
			m_Config.m_Analog = m_pList2->m_Selected == 0;
		}
	}

	int step = 0;
	if (p_input.EdgeAxesBits & 4) {
		step = -1;
	}
	else if (p_input.EdgeAxesBits & 8) {
		step = 1;
	}

	int current = m_Selected;
	int next = current;
	do {
		next += step;
		if (next < 0) {
			next = 0xe;
		}
		else if (next >= 0xf) {
			next = 0;
		}
	} while (m_Texts[next]->Text[0] == 0);

	if (next != current) {
		HighlightOption(current, 0);
		HighlightOption(next, 1);
		m_Selected = next;
		p_out = 3;
	}

	if (p_input.EdgeButtons & 1) {
		switch (m_Selected) {
		case tControllerConfigRowDevice:
		case tControllerConfigRowAnalog:
			break;
		case tControllerConfigRowDefaults: {
			int dev;
			if (m_Config.m_ChosenDevice == tJoystick) {
				dev = m_Config.m_JoystickDeviceIndex;
			}
			else {
				dev = m_Index;
			}

			gTheGameManager.SetDefaultControllerMappings(&m_Config, m_Config.m_ChosenDevice, dev);
			SetUpOptions();
			p_out = 0;
			break;
		}
		case tControllerConfigRowDone:
			p_out = 0;
			return eMenuItemResultSelect;
		default:
			if (m_Selected >= tControllerConfigRowFirstBinding && m_Selected <= tControllerConfigRowLastBinding) {
				int dev = 0;
				if (m_Config.m_ChosenDevice == tJoystick) {
					dev = m_Config.m_JoystickDeviceIndex;
				}

				if (gpInputSystem->GetNextDevice(dev, m_Config.m_ChosenDevice)) {
					m_Editing = m_Selected - tControllerConfigRowFirstBinding;
					m_Binds[m_Editing]->SetText(-1, 0, 0);
					m_Waiting = 1;
					p_out = 0;
				}
			}
		}
	}

	if ((p_input.EdgeButtons & 0x202) && m_Editing == -1) {
		p_out = 1;
		return eMenuItemResultBack;
	}

	if (p_out == -1 && (p_input.EdgeButtons != 0 || p_input.EdgeAxesBits != 0)) {
		p_out = 2;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x416090
void cControllerConfig::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	cTextString** text = m_Texts;
	for (int i = 0; i < 15; i++, text++) {
		if (*text != 0) {
			(*text)->SetClipWindow(p_min, p_max);
		}
	}

	cTextString** bind = m_Binds;
	for (int j = 0; j < 11; j++, bind++) {
		if (*bind != 0) {
			(*bind)->SetClipWindow(p_min, p_max);
		}
	}

	if (m_pList1 != 0 && m_pList1->Active != 0) {
		m_pList1->SetClipWindow(p_min, p_max);
	}

	if (m_pList2 != 0 && m_pList2->Active != 0) {
		m_pList2->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x416130
void cControllerConfig::FindMenuItemBounds()
{
	MenuItemTabBoundMin = sPoint(1.0f, 1.0f);
	MenuItemTabBoundMax = sPoint(0.0f, 0.0f);
	float width = GetMaxOptionStringWidth();
	float height = GetMaxButtonStringWidth();
	float diff = (width - height) * 0.5f;
	float margin = g_buttonStringMargin * 0.5f;
	BoundsMin = m_Pos;
	BoundsMax = m_Pos;
	m_ExtentL = (width * 0.5f + margin) - diff;
	m_ExtentR = height * 0.5f + margin + diff;
	BoundsMin.m_X = BoundsMin.m_X - ((margin + width) - diff);
	BoundsMax.m_X = ((margin + diff) + height) + BoundsMax.m_X;
	BoundsMax.m_Y = g_ccLineGap * 15.0f + BoundsMax.m_Y;
	BoundsMax.m_Y = BoundsMax.m_Y + g_ccTitleGap;
}

// FUNCTION: LEGORACERS2 0x416210
void cControllerConfig::SetUpOptions()
{
	eDeviceType type = m_Config.m_ChosenDevice;
	for (int i = 0; i < 15; i++) {
		m_Texts[i]->SetText(-1, 0, 0);
	}

	for (int j = 0; j < 11; j++) {
		m_Binds[j]->SetText(-1, 0, 0);
	}

	float left = m_Pos.m_X - m_ExtentL;
	float right = m_ExtentR + m_Pos.m_X;
	wchar_t number[2];
	number[0] = m_Index + 0x31;
	number[1] = 0;
	cTextString* title = m_Texts[0];
	sPoint pos(left, m_Pos.m_Y);
	pos.m_Y = (g_ccTitleGap + pos.m_Y) + g_ccLineGap;
	title->SetText(0xa9, 0xd, 0);
	title->CatText(number, 1);
	title->SetPosition(pos, -1);
	pos.m_X = right;

	int vals[3];
	int ids[3];
	int count = 0;
	int selected = 0;
	for (int list = 0; list < tDeviceChoiceCount; list++) {
		switch (list) {
		case tDeviceChoiceJoystick1:
			if (m_pOther->m_ChosenDevice != tJoystick || m_pOther->m_JoystickDeviceIndex != 0) {
				if (m_Config.m_ChosenDevice == tJoystick && m_Config.m_JoystickDeviceIndex == 0) {
					selected = count;
				}

				ids[count] = 0xe4;
				vals[count] = 1;
				count++;
			}
			break;
		case tDeviceChoiceJoystick2:
			if (m_pOther->m_ChosenDevice != tJoystick || m_pOther->m_JoystickDeviceIndex != 1) {
				if (m_Config.m_ChosenDevice == tJoystick && m_Config.m_JoystickDeviceIndex == 1) {
					selected = count;
				}

				ids[count] = 0xe4;
				vals[count] = 2;
				count++;
			}
			break;
		case tDeviceChoiceKeyboard:
			if (m_Config.m_ChosenDevice == tKeyboard) {
				selected = count;
			}

			ids[count] = 0xe5;
			vals[count] = -1;
			count++;
			break;
		}
	}

	if (m_pList1->Active != 0) {
		m_pList1->End();
	}

	m_pList1->Begin(-1, pos, ids, count, selected, vals, 1, g_ccTextScale, m_MaxTextWidth, 1);
	if (m_pList2->Active != 0) {
		m_pList2->End();
	}

	sMapping* pairs;
	int row;
	if (type == tJoystick) {
		cTextString* text = m_Texts[1];
		pos.m_Y = g_ccLineGap + pos.m_Y;
		pos.m_X = left;
		text->SetText(0x33d, 9, 0);
		text->SetPosition(pos, -1);
		int ids2[2];
		ids2[0] = 0xe6;
		ids2[1] = 0xe7;
		pos.m_X = right;
		m_pList2->Begin(-1, pos, ids2, 2, m_Config.m_Analog == 0, 0, 1, g_ccTextScale, m_MaxTextWidth, 1);
	}
	else if (type == tKeyboard) {
		for (row = 0; row < 2; row++) {
			int textIndex;
			int bindIndex;
			int label;
			if (row == 0) {
				textIndex = 2;
				bindIndex = 0;
				label = 0xe8;
			}
			else {
				textIndex = 3;
				bindIndex = 1;
				label = 0xe9;
			}

			cTextString* text = m_Texts[textIndex];
			text->SetText(label, 9, 0);
			pos.m_Y = g_ccLineGap + pos.m_Y;
			pos.m_X = left;
			text->SetPosition(pos, -1);
			wchar_t* name = cControllerConfig::GetUnicodeStringFromMapping(tKeyboard, m_Config.m_KeyboardAxisMappings[row]);
			cTextString* bind = m_Binds[bindIndex];
			if (name != 0) {
				bind->SetText(name, 9, 0);
			}

			pos.m_X = right;
			bind->SetPosition(pos, -1);
		}

	}

	if (type == tKeyboard) {
		pairs = m_Config.m_KeyboardButtonMappings;
	}
	else {
		pairs = m_Config.m_JoystickButtonMappings;
	}

	for (row = 0; row < 9; row++) {
		sMapping* pair = &pairs[row];
		int label;
		switch (row) {
		case 0:
			label = 0xea;
			break;
		case 1:
			label = 0xeb;
			break;
		case 2:
			label = 0xec;
			break;
		case 3:
			label = 0xed;
			break;
		case 4:
			label = 0x338;
			break;
		case 5:
			label = 0x33e;
			break;
		case 6:
			label = 0x337;
			break;
		case 7:
			label = 0x1e4;
			break;
		case 8:
			label = 0x1e5;
			break;
		default:
			label = -1;
		}

		cTextString* text = m_Texts[row + 4];
		text->SetText(label, 9, 0);
		pos.m_Y = g_ccLineGap + pos.m_Y;
		pos.m_X = left;
		text->SetPosition(pos, -1);
		wchar_t* name = cControllerConfig::GetUnicodeStringFromMapping(type, *pair);
		cTextString* bind = m_Binds[row + 2];
		if (name != 0) {
			bind->SetText(name, 0xd, 0);
		}

		pos.m_X = right;
		bind->SetPosition(pos, -1);
	}

	cTextString* text = m_Texts[13];
	text->SetText(0x39c, 9, 0);
	pos.m_Y = g_ccLineGap + pos.m_Y;
	pos.m_X = left;
	text->SetPosition(pos, -1);
	text = m_Texts[14];
	text->SetText(6, 9, 0);
	pos.m_Y = g_ccLineGap + pos.m_Y;
	pos.m_X = left;
	text->SetPosition(pos, -1);

	while (m_Texts[m_Selected]->Text[0] == 0) {
		m_Selected = m_Selected + 1;
		if (m_Selected >= 0xf) {
			m_Selected = 0;
		}
	}

	for (int n = 0; n < 15; n++) {
		if (m_Texts[n]->Text[0] != 0) {
			if (n == m_Selected) {
				HighlightOption(n, 1);
			}
			else {
				HighlightOption(n, 0);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x416700
void cControllerConfig::HighlightOption(int p_index, int p_on)
{
	cTextString* text = m_Texts[p_index];
	cBGRA colour;
	if (p_on != 0) {
		if ((~gTheGameManager.pMenuManager->ActivePlayers & 1) == 0) {
			colour = NiceRedColour;
		}
		else {
			colour = NiceBlueColour;
		}

		text->SetColour(colour);
		text->Desc.TextFlags |= 0x40;
		return;
	}

	colour = cBGRA(0xffffffffu);
	text->SetColour(colour);
	text->Desc.TextFlags &= 0xffffffbf;
}

// FUNCTION: LEGORACERS2 0x416780
float cControllerConfig::GetMaxOptionStringWidth()
{
	static const int OptionTextIDs[] = {0xa9, 0x33d, 0xe8, 0xe9, 0x1e4, 0x1e5, 0xea, 0xeb, 0xec, 0xed, 0x338, 0x33e, 0x337, 0x39c, 6};
	static const int NumOptionTextIDs = sizeof(OptionTextIDs) / sizeof(OptionTextIDs[0]); // UNSURE-NAME

	cTextString* text = m_Texts[14];
	float width = 0.0f;
	for (int i = 0; i < NumOptionTextIDs; i++) {
		text->SetText(OptionTextIDs[i], 0xc, 0);
		if (i == 0) {
			text->CatText((unsigned char*) "1", 1);
		}

		float itemWidth = text->StringWidth;
		if (itemWidth > width) {
			width = itemWidth;
		}
	}

	return width;
}

// FUNCTION: LEGORACERS2 0x4167e0
float cControllerConfig::GetMaxButtonStringWidth()
{
	static const int TextIDs[] = {0xe5, 0xe4, 0xe6, 0xe7}; // UNSURE-NAME
	static const int NumTextIDs = sizeof(TextIDs) / sizeof(TextIDs[0]);

	cTextString* measure = m_Binds[10];
	float widest = 0.0f;
	int i;
	for (i = 0; i < 16; i++) {
		wchar_t* text = JoypadLookupTable[i].GetString(m_Config.m_ChosenDevice, i);
		if (*text != 0) {
			measure->SetText(text, 0xc, 0);
			float textWidth = measure->StringWidth;
			if (textWidth > widest) {
				widest = textWidth;
			}
		}
	}

	sButtonString* keys = KeyboardLookupTable;
	if (keys != 0) {
		for (i = 0; i < 256; i++) {
			wchar_t* text = keys[i].GetString(tUnknownDevice, i);
			if (*text != 0) {
				measure->SetText(text, 8, 0);
				float textWidth = measure->StringWidth;
				if (textWidth > widest) {
					widest = textWidth;
				}
			}
		}
	}

	for (i = 0; i < 2; i++) {
		wchar_t* text = g_axisLookupNames[i].GetString(tUnknownDevice, i);
		if (*text != 0) {
			measure->SetText(text, 0xc, 0);
			float textWidth = measure->StringWidth;
			if (textWidth > widest) {
				widest = textWidth;
			}
		}
	}

	m_MaxTextWidth = 0.0f;
	for (i = 0; i < NumTextIDs; i++) {
		measure->SetText(TextIDs[i], 0xc, 0);
		if (i == 1) {
			measure->CatText((unsigned char*) "1", 1);
		}

		float textWidth = measure->StringWidth;
		if (textWidth > m_MaxTextWidth) {
			m_MaxTextWidth = textWidth;
		}

		textWidth = (0.06f * g_ccTextScale) + (0.06f * g_ccTextScale) + textWidth;
		if (textWidth > widest) {
			widest = textWidth;
		}
	}

	return widest;
}

// FUNCTION: LEGORACERS2 0x416a80
void cControllerConfig::GetMapping(sLegoControllerMappings& p_out)
{
	p_out = m_Config;
}

// FUNCTION: LEGORACERS2 0x416aa0
int cControllerConfig::HasOtherPlayerAlreadyMappedThisButton(int p_value, int p_kind, eDeviceType p_type) const
{
	if (p_type != tJoystick) {
		int i;
		for (i = 0; i < 2; i++) {
			if (m_pOther->m_KeyboardAxisMappings[i].Value == p_value && m_pOther->m_KeyboardAxisMappings[i].Kind == p_kind) {
				return 1;
			}
		}
		for (i = 0; i < 9; i++) {
			if (m_pOther->m_KeyboardAxisMappings[i + 2].Value == p_value && m_pOther->m_KeyboardAxisMappings[i].Kind == p_kind) {
				return 1;
			}
		}
	}

	return 0;
}

