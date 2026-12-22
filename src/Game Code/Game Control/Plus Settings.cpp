// PLUS: Plus Settings.h.

#include "Game Code/Game Control/Plus Settings.h"

#include "Game Code/Game Control/Game Control.h"
#include "platform/Platform.h"

#include <stdio.h>
#include <string.h>

namespace PlusSettings
{
namespace
{

int s_uiOffset = -1; // not yet read

void Path(char* p_path, int p_size)
{
	gTheGameManager.GetUserDataPath(p_path, 0, p_size);
	Platform::MakeDirectory(p_path);
	strcat(p_path, "\\plus.cfg");
}

int Clamp(int p_value)
{
	return p_value < 0 ? 0 : p_value > c_maxUiOffset ? c_maxUiOffset : p_value;
}

} // namespace

int UiOffset()
{
	if (s_uiOffset < 0) {
		int value = 0;
		char path[1024];
		Path(path, sizeof(path));
		char text[32] = "";
		Platform::sFile* file = Platform::FileOpen(path, Platform::eOpen_Read);
		if (Platform::FileRead(file, text, sizeof(text) - 1) <= 0 || sscanf(text, "uioffset %d", &value) != 1) {
			value = 0;
		}
		Platform::FileClose(file);
		s_uiOffset = Clamp(value);
	}
	return s_uiOffset;
}

void SetUiOffset(int p_offset)
{
	if (Clamp(p_offset) == UiOffset()) {
		return;
	}
	s_uiOffset = Clamp(p_offset);
	char path[1024];
	Path(path, sizeof(path));
	char text[32];
	int length = snprintf(text, sizeof(text), "uioffset %d\n", s_uiOffset);
	Platform::SaveFile(path, text, length);
}

} // namespace PlusSettings
