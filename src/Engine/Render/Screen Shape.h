#ifndef SCREENSHAPE_H
#define SCREENSHAPE_H

// PLUS: widescreen. The game is made for a 4:3 picture. Here is what changes for another shape: the camera sees more to the
// sides (Hor+; below 4:3, more above and below), and everything 2D keeps to a centred 4:3 part of its viewport. All of it is
// drawing only, and every function here leaves a 4:3 picture, and "/stretch" (as the original: stretched), as it was.

#include "Engine/Render/Display Options.h"
#include "Engine/Render/Viewport.h"
int HasCommandLineSwitch(const char* p_switch); // Window Setup.h, which brings windows.h
class cCamera;

namespace ScreenShape
{

// 1: wider than 4:3, -1: narrower, 0: nothing to do.
inline int Get()
{
	static int s_stretch = -1;
	if (s_stretch < 0) {
		s_stretch = HasCommandLineSwitch("/stretch") != 0;
	}
	if (s_stretch || !gpDisplayChars) {
		return 0;
	}
	int difference = gpDisplayChars->m_Width * 3 - gpDisplayChars->m_Height * 4;
	return difference > 0 ? 1 : difference < 0 ? -1 : 0;
}

// The viewports that divide the screen: the whole of it, and the halves of split screen. The others are windows onto a
// model at a place given in 4:3 (Place below), whose own shape is right.
inline int Tiles(int p_width)
{
	return p_width == gpDisplayChars->m_Width || p_width == (int) ((unsigned int) gpDisplayChars->m_Width >> 1);
}

// PLUS: a viewport that divides the screen is this tall too: a strip across it (the builder's parts and cars) is not.
inline int Tall(int p_height)
{
	return p_height == gpDisplayChars->m_Height || p_height == (int) ((unsigned int) gpDisplayChars->m_Height >> 1);
}

// Cuts a rectangle down to its centred part of the shape it would have on a 4:3 screen.
inline void Fit(float& p_x, float& p_y, float& p_width, float& p_height)
{
	float screen = (float) gpDisplayChars->m_Width * 3.0f / ((float) gpDisplayChars->m_Height * 4.0f);
	if (screen > 1.0f) {
		float width = p_width / screen;
		p_x += (p_width - width) * 0.5f;
		p_width = width;
	}
	else {
		float height = p_height * screen;
		p_y += (p_height - height) * 0.5f;
		p_height = height;
	}
}

// A rectangle given as fractions of the whole screen -> the same fractions of its centred 4:3 part.
inline cRect Place(const cRect& p_rect)
{
	if (!Get()) {
		return p_rect;
	}
	float x = 0.0f;
	float y = 0.0f;
	float width = (float) gpDisplayChars->m_Width;
	float height = (float) gpDisplayChars->m_Height;
	Fit(x, y, width, height);
	float sx = width / (float) gpDisplayChars->m_Width;
	float sy = height / (float) gpDisplayChars->m_Height;
	return cRect((int) (x + p_rect.X * sx + 0.5f), (int) (y + p_rect.Y * sy + 0.5f), (int) (p_rect.Width * sx + 0.5f),
				 (int) (p_rect.Height * sy + 0.5f));
}

// Place's inverse.
inline cRect Unplace(const cRect& p_rect)
{
	if (!Get()) {
		return p_rect;
	}
	float x = 0.0f;
	float y = 0.0f;
	float width = (float) gpDisplayChars->m_Width;
	float height = (float) gpDisplayChars->m_Height;
	Fit(x, y, width, height);
	float sx = (float) gpDisplayChars->m_Width / width;
	float sy = (float) gpDisplayChars->m_Height / height;
	return cRect((int) ((p_rect.X - x) * sx + 0.5f), (int) ((p_rect.Y - y) * sy + 0.5f), (int) (p_rect.Width * sx + 0.5f),
				 (int) (p_rect.Height * sy + 0.5f));
}

// For a sprite placed anywhere on the whole viewport whose size is a fraction of its width (rain and snow on the lens):
// what keeps it the size it is at 4:3 by the height. 1 unless the screen is wider.
inline float FromWidth()
{
	return Get() > 0 ? (float) gpDisplayChars->m_Height * 4.0f / ((float) gpDisplayChars->m_Width * 3.0f) : 1.0f;
}

// The side of the screen that the 2D element being drawn moves out to: -1 left, 0 none, 1 right (the race HUD's corners).
inline int& Side()
{
	static int s_side;
	return s_side;
}

// The same upwards and downwards, for the UI offset: -1 top, 0 none, 1 bottom.
inline int& Rise()
{
	static int s_rise;
	return s_rise;
}

// A camera that is a window onto a model: p_rect, in pixels of a 4:3 layout over the whole screen, is placed, and placed
// again when the window gets another size, until the camera is given another rectangle or goes. (Camera.cpp.)
void Window(cCamera* p_camera, const cRect& p_rect);
void Refit();
void Forget(cCamera* p_camera);

// Set while a screen is drawn that stays 4:3 as a whole (loading): its background is not widened; the colours at its edges are
// carried on into the sides.
inline int& HoldEdges()
{
	static int s_holdEdges;
	return s_holdEdges;
}

// How often the back buffer has taken another size: what was measured from a viewport before is stale after that.
inline int& Resizes()
{
	static int s_resizes;
	return s_resizes;
}

} // namespace ScreenShape

#endif // SCREENSHAPE_H
