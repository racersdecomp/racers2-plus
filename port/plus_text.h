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
	eFrameLimit, eDrawDistance, eRenderer, eDetails, eUiOffset, eScreenRate, eFps30, eFps60, eFps90, eFps120, eFps144, eFps165, eFps240, eNoLimit,
	eNear, eMedium, eFar, eFurthest, eSdl, eDirect3D8, eNextStart, eDisplay, eFullScreen, eWindow,
	eSlot, eCopy, eDelete, eCopyMove, eMove, eTo, eDeleteSure, eUnlockSure, eUnlockAdventureSure,
	eEnhanced, eClassic,
	eEnd,
	eOwn = 0x7100, eOwnCount = 52 // texts made while the game runs
};
extern const wchar_t* const c_texts[eEnd - eFirst];
extern wchar_t g_own[eOwnCount][40];
void SetOwn(int p_index, const char* p_text);
inline const wchar_t* Get(int p_id)
{
	return p_id >= eFirst && p_id < eEnd ? c_texts[p_id - eFirst] : p_id >= eOwn && p_id < eOwn + eOwnCount ? g_own[p_id - eOwn] : 0;
}
} // namespace PlusText

#endif // PLUS_TEXT_H
