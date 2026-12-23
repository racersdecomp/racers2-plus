// The mixer's way out in the browser: web_sound.js asks for the sound when its queue runs low. In place of SDL's audio driver.
#include "platform/Sound.h"

#include <emscripten.h>

EM_JS(int, WebSoundStart, (), { return Module["lr2Sound"]["start"](); });
EM_JS(void, WebSoundStop, (), { Module["lr2Sound"]["stop"](); });

// -> p_frames (2048 at most) stereo frames, good until the next call
extern "C" EMSCRIPTEN_KEEPALIVE float* WebSoundMix(int p_frames, int p_rate)
{
	enum { c_step = 480 };
	static float s_out[2048 * 2];
	for (int done = 0; done < p_frames; done += c_step) {
		int frames = p_frames - done < c_step ? p_frames - done : c_step;
		Platform::SoundRender(s_out + done * 2, frames, p_rate);
		WebPumpEvents(); // the music's refill, now: an event that is set twice before anybody looks counts once
	}
	return s_out;
}
