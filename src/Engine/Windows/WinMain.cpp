#define _WIN32_DCOM
#include "Engine/Windows/WinMain.h"
#include "Engine/Core/Init Engine.h"

#include "Game Code/Load World.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Windows/Screen Shot.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Windows/Window Setup.h"

#include "platform/Platform.h"
#include "platform/PlatformWin32.h"

#include <objbase.h>

// 0x4c2fc0 / 0x4c2fd0: maths.h initialiser thunk (not annotated).

// Initialised by 0x4c2fe0 / 0x4c2ff0 (compiler-generated).
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67a4a0
sAppState g_appState;

// The unhandled-exception filter is file-local (static): the original keeps it apart from the identical
// extern `return 1` (ret 4) 0x406cd0.
static LONG WINAPI FUN_004c32b0(EXCEPTION_POINTERS* p_info);
static int OnNativeMessage(unsigned int p_msg, unsigned int p_wParam, long p_lParam);

// FUNCTION: LEGORACERS2 0x4c3020
int ShutDownApp()
{
	g_appState.m_Active = 0;
	ShutDownEngine();
	return 0;
}

static void CloseApp()
{
	ShutDownApp();
	Platform::CloseWindow();
}

// FUNCTION: LEGORACERS2 0x4c3040
// PORT: called by the platform layer's entry point.
int GameMain(char* p_cmdLine)
{
	if (!Platform::ClaimSingleInstance(cApplication::GetApp()->GetAppName())) {
		return 0;
	}

	SetUnhandledExceptionFilter(FUN_004c32b0);
	CoInitializeEx(NULL, 0);

	if (!cMemorySystem::GetMemorySys()->MemorySystemOK) {
		return 0;
	}

	cApplication::GetApp()->PerformPreEngineInit();

	if (!SetWinMainArgs(p_cmdLine)) {
		return 0;
	}

	if (!Platform::Init()) {
		return 0;
	}
	Platform::SetNativeMessageHook(OnNativeMessage);

	if (HasCommandLineSwitch("/backlevel")) {
		Platform::ChangeDirectory("..\\");
	}

	if (!InitialiseEngine()) {
		return 0;
	}

	cApplication::GetApp()->PerformPostEngineInit();
	cSoundInterface::GetSoundSystem(1);

	if (!HasCommandLineSwitch("/highqualitysound") || !HasCommandLineSwitch("/lowqualitysound")) {
		if (HasCommandLineSwitch("/highqualitysound")) {
			cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::eSoundQuality_3D);
		}
		else if (HasCommandLineSwitch("/lowqualitysound")) {
			cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::eSoundQuality_Mono);
		}
	}

	Platform::KeyHit(Platform::eKey_F10);
	g_appState.m_Active = 1;

	int running = 1;
	while (running) {
		cApplication* app = cApplication::GetApp();
		Platform::sEvent event;

		Platform::SetTextInput(app->WantsTextInput());
		while (running && Platform::PollEvent(&event)) {
			switch (event.m_Type) {
			case Platform::eEvent_Close:
				CloseApp();
				running = 0;
				break;
			case Platform::eEvent_Text:
				app->TextInput(event.m_Char);
				break;
			}
		}

		if (running && g_appState.m_Active) {
			if (Platform::KeyHit(Platform::eKey_F10)) {
				TakeScreenShot();
			}
			AppMainLoop();
		}

		if (g_appState.m_DestroyRequested == 1) {
			CloseApp();
			g_appState.m_DestroyRequested = 0;
			running = 0;
		}
	}

	Platform::Quit();
	CoUninitialize();
	return 0;
}

// FUNCTION: LEGORACERS2 0x4c32b0
static LONG WINAPI FUN_004c32b0(EXCEPTION_POINTERS* p_info)
{
	return EXCEPTION_EXECUTE_HANDLER;
}

// PORT: what is left of the window procedure (0x4c32c0): CD music reports the end of a track with a window message.
static int OnNativeMessage(unsigned int p_msg, unsigned int p_wParam, long p_lParam)
{
	if (p_msg == MM_MCINOTIFY) {
		OnMCINotify(p_wParam, p_lParam);
		return 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4c33f0
void OnMCINotify(WPARAM p_wParam, LPARAM p_lParam)
{
	int status;

	switch (p_wParam) {
	case MCI_NOTIFY_SUCCESSFUL:
		cSoundInterface::GetSoundSystem(1)->CdPlayTrack(-1);
		break;
	case MCI_NOTIFY_SUPERSEDED:
		status = 2;
		break;
	case MCI_NOTIFY_ABORTED:
		status = 4;
		break;
	case MCI_NOTIFY_FAILURE:
		status = 8;
		break;
	}
}
