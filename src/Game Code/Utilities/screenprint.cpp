#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Utilities/screenprint.h"
#include "Game Code/Overlay/Font.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Debug Handling.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Static initialisers of this unit: 0x45f750/0x45f760 (2 pi, from maths.h).

// FUNCTION: LEGORACERS2 0x45f770
cScreenPrint::cScreenPrint(sInitScreenPrint& p_desc) : cObject(tGeneral, &p_desc, 0)
{
}

// FUNCTION: LEGORACERS2 0x45f7a0
void cScreenPrint::InitialiseObject()
{
	cObject::InitialiseObject();

	sTextStringProps desc;
	desc.m_font = 0; // no font yet: FixUpFonts sets it once the fonts are loaded
	desc.Layer = 14;
	float y = 0;
	for (int i = 0; i < 4; i++) {
		desc.SetPosition(0.1f, y + 0.7f);
		Texts[i] = gOverlayManager.GetTextString(desc, -1);
		y = y + 0.04f;
	}
}

// FUNCTION: LEGORACERS2 0x45f870
void cScreenPrint::ShutDownObject()
{
	for (int i = 3; i >= 0; i--) {
		if (Texts[i]) {
			Texts[i]->Free();
			Texts[i] = 0;
		}
	}
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x45f8a0
int cScreenPrint::UpdateObject(float p_time)
{
	if (gTheGameManager.pFontManager->m_pFonts[FontHandleTextBox] == 0) {
		for (int i = 0; i < 4; i++) {
			ClearString(i);
		}
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x45f8d0
void cScreenPrint::FixUpFonts()
{
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleTextBox];
	for (int i = 0; i < 4; i++) {
		if (Texts[i]) {
			Texts[i]->SetFont(*font);
		}
	}
}

// FUNCTION: LEGORACERS2 0x45f900
void cScreenPrint::SetStringText(char* p_text, int p_slot)
{
	if (gTheGameManager.pFontManager->m_pFonts[FontHandleTextBox]) {
		Texts[p_slot]->SetText((unsigned char*) p_text, 0, 0);
	}
}

// FUNCTION: LEGORACERS2 0x45f930
void cScreenPrint::ClearString(int p_slot)
{
	if (Texts[p_slot]) {
		Texts[p_slot]->SetText(-1, 0, 0);
	}
}

// FUNCTION: LEGORACERS2 0x45f950
void cScreenPrint::PrintSpec(int p_slot, char* p_format, ...)
{
	char buf[512];
	va_list args;
	va_start(args, p_format);
	vsprintf(buf, p_format, args);
	if (strlen(buf) > 512) {
		Fatal("TempString too small in ScreenPrinter()");
	}
	SetStringText(buf, p_slot);
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cScreenPrint::Print is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (64 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cScreenPrint::Print(char*, ...)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking();
	fill++; fill++; fill++;
}
