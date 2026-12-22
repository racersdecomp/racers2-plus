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
EM_ASYNC_JS(void, WaitForAnimationFrame, (), { await new Promise(resolve => requestAnimationFrame(resolve)); });
#endif

gfx::Device* gfx::GetDevice()
{
	// No initialiser with code: the device can be asked for before the static constructors have run.
	static Device* s_device;
	if (!s_device) {
		const char* name = getenv("LR2_GFX");
		#if defined(_WIN64) || defined(__EMSCRIPTEN__)
		(void) name;
		s_device = GetSDLDevice(); // there is no Direct3D 8
#else
		s_device = name && strcmp(name, "sdl") == 0 ? GetSDLDevice() : GetD3D8Device();
#endif
	}
	return s_device;
}

// In a unit of its own and not inlined: the test harness writes a jump over its first instructions.
__attribute__((noinline)) unsigned long gfx::FrameBoundary(unsigned long p_frame)
{
	__asm__ __volatile__("");
	Replay::Frame();
#ifdef __EMSCRIPTEN__
	WebPumpEvents();
	WaitForAnimationFrame();
#endif
	return p_frame;
}
