// Which backend is the graphics device: the environment's LR2_GFX, Direct3D 8 without it.

#include "gfx/Device.h"
#include "gfx/Frame.h"

#include <stdlib.h>
#include <string.h>

gfx::Device* gfx::GetDevice()
{
	// No initialiser with code: the device can be asked for before the static constructors have run.
	static Device* s_device;
	if (!s_device) {
		const char* name = getenv("LR2_GFX");
		s_device = name && strcmp(name, "sdl") == 0 ? GetSDLDevice() : GetD3D8Device();
	}
	return s_device;
}

// In a unit of its own and not inlined: the test harness writes a jump over its first instructions.
__attribute__((noinline)) unsigned long gfx::FrameBoundary(unsigned long p_frame)
{
	__asm__ __volatile__("");
	return p_frame;
}
