// Which backend is the graphics device: the environment's LR2_GFX, else the player's choice (PLUS: SDL if there is none; the
// original's renderer under "/stretch", which the test harness compares with the original).

#include "gfx/Device.h"
#include "gfx/Frame.h"
#include "platform/Platform.h"
#include "platform/Replay.h"

#include <stdlib.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <windows.h> // WebPumpEvents (port/web)

// Give the browser the thread until it is ready for the next picture.
EM_ASYNC_JS(void, WaitForAnimationFrame, (), {
	Module["lr2Perf"].end();
	await new Promise(resolve => requestAnimationFrame(resolve));
	Module["lr2Perf"].start();
});
EM_JS(void, FrameShown, (), { Module["lr2Perf"].shown(); });
#endif

int PlusWantsD3D8(); // PLUS: Plus Settings.cpp
int PlusWantsEnhanced();

// No initialiser with code: the device can be asked for before the static constructors have run.
static gfx::Device* s_device;

int gfx::OtherDevice()
{
#if defined(_WIN64) || !defined(_WIN32)
	return 0;
#else
	if (getenv("LR2_GFX") || s_device != GetSDLDevice()) {
		return 0;
	}
	s_device = GetD3D8Device();
	return 1;
#endif
}

int& gfx::VerticalSync()
{
	static int s_sync = -1;
	return s_sync;
}

int& gfx::Enhanced()
{
	static int s_enhanced = -1;
	if (s_enhanced < 0) {
		const char* value = getenv("LR2_ENHANCED"); // test: 0 or 1, whatever the player has chosen
		s_enhanced = value && *value ? atoi(value) != 0 : PlusWantsEnhanced();
	}
	return s_enhanced;
}

int& gfx::ScaledSizes()
{
	static int s_scaled;
	return s_scaled;
}

gfx::Device* gfx::GetDevice()
{
	if (!s_device) {
		const char* name = getenv("LR2_GFX");
#if defined(_WIN64) || !defined(_WIN32)
		(void) name;
		s_device = GetSDLDevice(); // there is no Direct3D 8
#else
		int d3d8 = name && *name ? strcmp(name, "sdl") != 0 : PlusWantsD3D8();
		s_device = d3d8 ? GetD3D8Device() : GetSDLDevice();
#endif
	}
	return s_device;
}

// In a unit of its own and not inlined: the test harness writes a jump over its first instructions.
__attribute__((noinline)) gfx::ULong gfx::FrameBoundary(gfx::ULong p_frame)
{
	__asm__ __volatile__("");
	Replay::Frame();
#ifndef __EMSCRIPTEN__ // there: WaitForScreen
	Platform::PaceFrame(); // PLUS: the frame limit
#endif
#ifdef __EMSCRIPTEN__
	WebPumpEvents();
#endif
	return p_frame;
}

#ifdef __EMSCRIPTEN__
void gfx::WaitForScreen()
{
	FrameShown();
	do {
		WaitForAnimationFrame();
	} while (Platform::FrameTooEarly()); // PLUS: the frame limit, in whole refreshes
}
#endif
