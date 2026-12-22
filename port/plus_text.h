// PLUS: words the original has no text for, as string numbers beyond its own, so that they go wherever a string number does
// (Localisation Strings.cpp). In English only.
#ifndef PLUS_TEXT_H
#define PLUS_TEXT_H

namespace PlusText
{
enum eText {
	eFirst = 0x7000,
	eGamepad = eFirst, eActions, eRace, eMenus, ePause, eUp, eDown, eConfirm, eBack, ePrevBrick, eNextBrick, eTurnLeft, eTurnRight,
	eSymbols, eSymbolsAuto /* in the order of Input::eSymbols */, eSymbolsXbox, eSymbolsPlayStation, eSymbolsSwitch, eSymbolsDeck,
	eSymbolsKeyboard,
	eEnd
};
extern const wchar_t* const c_texts[eEnd - eFirst];
inline const wchar_t* Get(int p_id) { return p_id >= eFirst && p_id < eEnd ? c_texts[p_id - eFirst] : 0; }
} // namespace PlusText

#endif // PLUS_TEXT_H
