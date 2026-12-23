// Which backend is the graphics device: the environment's LR2_GFX, Direct3D 8 without it.

#include "gfx/Device.h"
#include "gfx/Frame.h"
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

gfx::Device* gfx::GetDevice()
{
	// No initialiser with code: the device can be asked for before the static constructors have run.
	static Device* s_device;
	if (!s_device) {
		const char* name = getenv("LR2_GFX");
#if defined(_WIN64) || !defined(_WIN32)
		(void) name;
		s_device = GetSDLDevice(); // there is no Direct3D 8
#else
		s_device = name && strcmp(name, "sdl") == 0 ? GetSDLDevice() : GetD3D8Device();
#endif
	}
	return s_device;
}

// In a unit of its own and not inlined: the test harness writes a jump over its first instructions.
__attribute__((noinline)) gfx::ULong gfx::FrameBoundary(gfx::ULong p_frame)
{
	__asm__ __volatile__("");
	Replay::Frame();
#ifdef __EMSCRIPTEN__
	WebPumpEvents();
#endif
	return p_frame;
}

#ifdef __EMSCRIPTEN__
void gfx::WaitForScreen()
{
	FrameShown();
	WaitForAnimationFrame();
}
#endif
