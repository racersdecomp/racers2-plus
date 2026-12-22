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
#include "Engine/Core/Timing.h"
#include "port/glyphs.h"
#include "port/input.h"
#include "port/plus_text.h"

// 0x4131b0 (jmp thunk) / 0x4131c0: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x55ed48), from maths.h. Not annotated. The thunks at 0x4131d0 - 0x415730 and the
// initialisers behind them build the globals below, in this order.

// GLOBAL: LEGORACERS2 0x52fa80
const float g_ccTextScale = 0.75f; // controller config text scale. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa84
const float g_ccTitleGap = 0.02f; // gap below the controller config title. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa88
const float g_buttonStringMargin = 0.1f; // UNSURE-NAME (PLUS: unused)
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

// PLUS: from here on the screen is ours, in the original's layout (Controller Config.h).
namespace
{
const float c_lineGap = g_ccTextScale * 0.05f;
const float c_columns[3] = {-0.225f, 0.0f, 0.215f}; // the middles of the actions and of their bindings, from the screen's
const float c_halfWidth = 0.35f;
const float c_listWidth = 0.17f;
const unsigned long c_captureTime = 5000; // ms
} // namespace

// FUNCTION: LEGORACERS2 0x415760
cControllerConfig::cControllerConfig()
	: cHudWidget(-1), m_Selected(0), m_Index(0), m_Device(0), m_Kind(0), m_Menus(0), m_Slot(0), m_State(eState_Choosing), m_Asked(0),
	  m_pDevices(0), m_pPages(0)
{
	memset(m_Texts, 0, sizeof(m_Texts));
	memset(m_Binds, 0, sizeof(m_Binds));
}

// FUNCTION: LEGORACERS2 0x4157f0
void cControllerConfig::Initialise(cFont* p_font)
{
	pFont = p_font;
	m_pDevices = new cHudChoiceList;
	m_pDevices->Initialise(p_font);
	m_pPages = new cHudChoiceList;
	m_pPages->Initialise(p_font);
}

// FUNCTION: LEGORACERS2 0x4158b0
void cControllerConfig::ShutDown()
{
	if (m_pPages != 0) {
		m_pPages->ShutDown();
		delete m_pPages;
		m_pPages = 0;
	}
	if (m_pDevices != 0) {
		m_pDevices->ShutDown();
		delete m_pDevices;
		m_pDevices = 0;
	}
}

// FUNCTION: LEGORACERS2 0x415930
void cControllerConfig::Begin(int p_id, const sPoint& p_pos, int p_index, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_Pos = p_pos;
	m_Index = p_index;
	m_Device = Input::LastDevice(0); // the one in the user's hands
	m_Menus = 0;
	m_Slot = 0;
	m_State = eState_Choosing;
	m_Selected = 0;

	sTextStringProps desc;
	desc.m_font = pFont;
	desc.Layer = 9;
	desc.Scale = g_ccTextScale;
	int i;
	for (i = 0; i < tControllerConfigRowCount; i++) {
		if (m_Texts[i] == 0) {
			m_Texts[i] = gOverlayManager.GetTextString(desc, -1);
		}
	}
	for (i = 0; i < c_configBindings * 2; i++) {
		if (m_Binds[i / 2][i % 2] == 0) {
			m_Binds[i / 2][i % 2] = gOverlayManager.GetTextString(desc, -1);
		}
	}

	FindMenuItemBounds();
	SetUpOptions();
}

// FUNCTION: LEGORACERS2 0x415a60
void cControllerConfig::End()
{
	if (m_pPages != 0) {
		m_pPages->End();
	}
	if (m_pDevices != 0) {
		m_pDevices->End();
	}
	int i;
	for (i = c_configBindings * 2 - 1; i >= 0; i--) {
		cTextString*& bind = m_Binds[i / 2][i % 2];
		if (bind != 0) {
			bind->Free();
			bind = 0;
		}
	}
	for (i = tControllerConfigRowCount - 1; i >= 0; i--) {
		if (m_Texts[i] != 0) {
			m_Texts[i]->Free();
			m_Texts[i] = 0;
		}
	}
	cMenuItem::End();
}

int cControllerConfig::Action(int p_row) const
{
	int i = p_row - tControllerConfigRowFirstBinding;
	if (i < 0 || i >= c_configBindings) {
		return -1;
	}
	if (!m_Menus) {
		return Input::eAction_SteerLeft + i;
	}
	return i == 0 ? Input::eAction_Pause : Input::eAction_FirstMenu + i - 1;
}

void cControllerConfig::Capture(int& p_out)
{
	// A button of the other device, or none for a while: it stays as it was.
	Input::sBinding other = Input::Pressed(1 - m_Device);
	int row = m_Selected;
	if (other.kind != Input::eKind_None || gpTimer()->GetTimeInMilliSeconds() - m_Asked > c_captureTime) {
		m_State = eState_Done;
		ShowBinding(row, m_Slot);
		p_out = 1;
		return;
	}
	Input::sBinding pressed = Input::Pressed(m_Device);
	if (pressed.kind == Input::eKind_None) {
		return;
	}
	wchar_t name[64];
	m_State = eState_Done;
	p_out = 2;
	if (Input::BindingName(pressed, m_Device, name, 64) &&
		Input::Bind(m_Index, Action(row), m_Device, m_Slot, pressed) == Input::eBind_Done) {
		Input::SaveBindings();
		p_out = 0;
	}
	SetUpOptions(); // another row's may have changed too
}

// FUNCTION: LEGORACERS2 0x415ae0
int cControllerConfig::Update(int& p_out, const sEdgeControlData& p_input)
{
	p_out = -1;
	switch (m_State) {
	case eState_Letting:
	case eState_Done:
		// What is held now must not count: neither as the new binding, nor afterwards as a command to this menu.
		if (Input::Pressed(0).kind == Input::eKind_None && Input::Pressed(1).kind == Input::eKind_None) {
			m_State = m_State == eState_Letting ? eState_Capturing : eState_Choosing;
			m_Asked = gpTimer()->GetTimeInMilliSeconds();
		}
		return 0;
	case eState_Capturing:
		Capture(p_out);
		return 0;
	}

	if (m_Kind != Input::PadSymbols(m_Index)) { // another pad was picked up
		SetUpOptions();
	}
	int binding = Action(m_Selected) >= 0;
	if (m_Selected == tControllerConfigRowDevice || m_Selected == tControllerConfigRowPage) {
		cHudChoiceList* list = m_Selected == tControllerConfigRowDevice ? m_pDevices : m_pPages;
		list->Update(p_out, p_input);
		if (p_out != -1) {
			m_Device = m_pDevices->m_Selected;
			m_Menus = m_pPages->m_Selected;
			SetUpOptions();
			return 0;
		}
	}
	else if (binding && (p_input.EdgeAxesBits & 3)) {
		m_Slot = 1 - m_Slot;
		HighlightOption(m_Selected, 1);
		p_out = 3;
	}

	int step = 0;
	if (p_input.EdgeAxesBits & 4) {
		step = -1;
	}
	else if (p_input.EdgeAxesBits & 8) {
		step = 1;
	}
	if (step) {
		int next = m_Selected;
		do {
			next = (next + step + tControllerConfigRowCount) % tControllerConfigRowCount;
		} while (m_Texts[next]->Text[0] == 0);
		HighlightOption(m_Selected, 0);
		HighlightOption(next, 1);
		m_Selected = next;
		p_out = 3;
	}

	if (p_input.EdgeButtons & 1) {
		if (m_Selected == tControllerConfigRowDefaults) {
			Input::ResetBindings(m_Index, m_Device, m_Menus);
			Input::SaveBindings();
			m_State = eState_Done;
			SetUpOptions();
			p_out = 0;
		}
		else if (m_Selected == tControllerConfigRowDone) {
			p_out = 0;
			return eMenuItemResultSelect;
		}
		else if (Action(m_Selected) >= 0) {
			m_Binds[m_Selected - tControllerConfigRowFirstBinding][m_Slot]->SetText((unsigned char*) "...", 0xd, 0);
			m_State = eState_Letting;
			p_out = 0;
		}
	}

	if ((p_input.EdgeButtons & 0x202) && m_State == eState_Choosing) {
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
	int i;
	for (i = 0; i < tControllerConfigRowCount; i++) {
		if (m_Texts[i] != 0) {
			m_Texts[i]->SetClipWindow(p_min, p_max);
		}
	}
	for (i = 0; i < c_configBindings * 2; i++) {
		if (m_Binds[i / 2][i % 2] != 0) {
			m_Binds[i / 2][i % 2]->SetClipWindow(p_min, p_max);
		}
	}
	if (m_pDevices != 0 && m_pDevices->Active != 0) {
		m_pDevices->SetClipWindow(p_min, p_max);
	}
	if (m_pPages != 0 && m_pPages->Active != 0) {
		m_pPages->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x416130
void cControllerConfig::FindMenuItemBounds()
{
	MenuItemTabBoundMin = sPoint(1.0f, 1.0f);
	MenuItemTabBoundMax = sPoint(0.0f, 0.0f);
	BoundsMin = m_Pos;
	BoundsMax = m_Pos;
	BoundsMin.m_X -= c_halfWidth;
	BoundsMax.m_X += c_halfWidth;
	BoundsMax.m_Y += c_lineGap * (tControllerConfigRowCount + 1) + g_ccTitleGap;
}

void cControllerConfig::ShowBinding(int p_row, int p_slot)
{
	int action = Action(p_row);
	cTextString* text = m_Binds[p_row - tControllerConfigRowFirstBinding][p_slot];
	wchar_t name[64];
	if (action >= 0 && m_Device == Input::eDevice_Pad) {
		int glyph = Input::BindingGlyph(Input::Binding(m_Index, action, m_Device, p_slot), m_Kind);
		if (glyph >= 0) {
			Glyphs::Code(glyph, name);
			text->SetText(name, 0xd, 0);
			return;
		}
	}
	if (action >= 0 && Input::BindingName(Input::Binding(m_Index, action, m_Device, p_slot), m_Device, name, 64)) {
		text->SetText(name, 0xd, 0);
	}
	else {
		text->SetText(-1, 0, 0);
	}
}

// FUNCTION: LEGORACERS2 0x416210
void cControllerConfig::SetUpOptions()
{
	static const int s_race[c_configBindings] = {0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0x338, 0x33e, 0x337, 0x1e4, 0x1e5};
	static const int s_menus[c_configBindings] = {PlusText::ePause, PlusText::eUp, PlusText::eDown, 0xe8, 0xe9, PlusText::eConfirm,
		PlusText::eBack, PlusText::ePrevBrick, PlusText::eNextBrick, PlusText::eTurnLeft, PlusText::eTurnRight};
	int devices[2] = {0xe5, PlusText::eGamepad};
	m_Kind = Input::PadSymbols(m_Index);
	int pages[2] = {PlusText::eRace, PlusText::eMenus};

	sPoint pos(m_Pos.m_X + c_columns[0], m_Pos.m_Y + g_ccTitleGap);
	for (int row = 0; row < tControllerConfigRowCount; row++) {
		pos.m_Y += c_lineGap;
		cTextString* text = m_Texts[row];
		int binding = row - tControllerConfigRowFirstBinding;
		if (row == tControllerConfigRowDevice || row == tControllerConfigRowPage) {
			cHudChoiceList* list = row == tControllerConfigRowDevice ? m_pDevices : m_pPages;
			if (row == tControllerConfigRowDevice) {
				wchar_t number[2] = {(wchar_t) (m_Index + '1'), 0};
				text->SetText(0xa9, 0xd, 0);
				text->CatText(number, 1);
			}
			else {
				text->SetText(PlusText::eActions, 0xd, 0);
			}
			if (list->Active != 0) {
				list->End();
			}
			sPoint middle(m_Pos.m_X + (c_columns[1] + c_columns[2]) * 0.5f, pos.m_Y);
			list->Begin(-1, middle, row == tControllerConfigRowDevice ? devices : pages, 2,
				row == tControllerConfigRowDevice ? m_Device : m_Menus, 0, 1, g_ccTextScale, c_listWidth, 1);
		}
		else if (binding < c_configBindings) {
			text->SetText(m_Menus ? s_menus[binding] : s_race[binding], 0xd, 0);
			for (int slot = 0; slot < 2; slot++) {
				ShowBinding(row, slot);
				m_Binds[binding][slot]->SetPosition(sPoint(m_Pos.m_X + c_columns[1 + slot], pos.m_Y), -1);
			}
		}
		else {
			text->SetText(row == tControllerConfigRowDefaults ? 0x39c : 6, 0xd, 0);
		}
		text->SetPosition(pos, -1);
		HighlightOption(row, row == m_Selected);
	}
}

void cControllerConfig::Colour(cTextString* p_text, int p_on)
{
	if (p_on != 0) {
		p_text->SetColour((~gTheGameManager.pMenuManager->ActivePlayers & 1) == 0 ? NiceRedColour : NiceBlueColour);
		p_text->Desc.TextFlags |= 0x40;
		return;
	}
	p_text->SetColour(cBGRA(0xffffffffu));
	p_text->Desc.TextFlags &= 0xffffffbf;
}

// FUNCTION: LEGORACERS2 0x416700
void cControllerConfig::HighlightOption(int p_index, int p_on)
{
	Colour(m_Texts[p_index], p_on);
	int binding = p_index - tControllerConfigRowFirstBinding;
	if (binding >= 0 && binding < c_configBindings) {
		Colour(m_Binds[binding][0], p_on && m_Slot == 0);
		Colour(m_Binds[binding][1], p_on && m_Slot == 1);
	}
}
