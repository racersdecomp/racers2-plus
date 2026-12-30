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
#include "port/setup.h"
#include "gfx/Vr.h" // PLUS
#include "platform/PlatformWin32.h"

#include <objbase.h>

// 0x4c2fc0 / 0x4c2fd0: maths.h initialiser thunk (not annotated).

// Initialised by 0x4c2fe0 / 0x4c2ff0 (compiler-generated).
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67a4a0
sAppState g_appState;

// The unhandled-exception filter is file-local (static): the original keeps it apart from the identical
// extern `return 1` (ret 4) 0x406cd0.
static LONG WINAPI UnhandledExceptionHandler(EXCEPTION_POINTERS* p_info);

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

// PORT: what the program ends with if it cannot start. Linux: port/linux/lr2.sh tells the player; 64-bit Windows: not 1, which is also what
// a program that somebody stopped ends with.
#ifdef _WIN64
enum { c_startFailed = 3 };
#elif defined(_WIN32)
enum { c_startFailed = 0 };
#else
enum { c_startFailed = 1 };
#endif

// FUNCTION: LEGORACERS2 0x4c3040
void FollowWindowSize(); // PLUS: Secondaries.cpp

// PORT: called by the platform layer's entry point.
int GameMain(char* p_cmdLine)
{
	// PLUS: where the game's files are; asks the player if there are none
	SetWinMainArgs(p_cmdLine); // the launcher asks for switches
	int found = Setup::Run(p_cmdLine);
	if (found != Setup::eRun_Here) {
		return found == Setup::eRun_Failed ? c_startFailed : found;
	}

	// PLUS: Vr::Finish restarts with the arguments as they were given
	const char* given = p_cmdLine;
	p_cmdLine = Vr::Start(p_cmdLine);
	SetWinMainArgs(p_cmdLine);

	// PLUS: netplay may run two on one computer
	if (!getenv("LR2_RESTARTED") && !strstr(p_cmdLine, "/host") && !strstr(p_cmdLine, "/join")
		&& !Platform::ClaimSingleInstance(cApplication::GetApp()->GetAppName())) {
		return 0;
	}

	SetUnhandledExceptionFilter(UnhandledExceptionHandler);
	CoInitializeEx(NULL, 0);

	if (!cMemorySystem::GetMemorySys()->MemorySystemOK) {
		return 0;
	}

	cApplication::GetApp()->PerformPreEngineInit();

	if (!SetWinMainArgs(p_cmdLine)) {
		return 0;
	}

	if (!Platform::Init()) {
		return c_startFailed;
	}

	if (HasCommandLineSwitch("/backlevel")) {
		Platform::ChangeDirectory("..\\");
	}

	if (!InitialiseEngine()) {
		return c_startFailed;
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
			FollowWindowSize();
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
	return Vr::Switching() ? Vr::Finish(given) : 0; // PLUS
}

// UNSURE-NAME
// FUNCTION: LEGORACERS2 0x4c32b0
static LONG WINAPI UnhandledExceptionHandler(EXCEPTION_POINTERS* p_info)
{
	return EXCEPTION_EXECUTE_HANDLER;
}
