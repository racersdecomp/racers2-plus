#ifndef SUBFRAME_H
#define SUBFRAME_H

#include <stddef.h>

// PLUS: smooth pictures between two simulation ticks (PLUS.md, "High refresh rate"; the code is port/sub_frame.cpp). The
// simulation runs at a fixed 30 ticks a second whatever the frame rate is. The original draws physical objects (cars, bricks,
// the camera) between their last two ticks; everything else that a tick moves it draws where the last tick left it: particles,
// the pictures over the race, the sea, bones, the weapons' effects. Here those values are blended the same way: put in just
// before a frame is drawn, and the exact values put back after it. No tick ever sees a blended value, so nothing here can
// change a race, and none of it is part of netplay's snapshots.
//
// Particles, overlays and texts are found by themselves. A class with other drawn values names them with Track, before it
// changes them in a tick (the first call in a tick counts). Off in the original's mode ("/stretch").
class cOverlay;
class cTextString;
struct sPoint;
struct sOverlayProps;

namespace SubFrame
{
int On();

// The loop's calls: before each tick; after a frame's last tick; around drawing (p_dt: the weight of the tick before, 0 - 1).
void BeginTick();
void EndTicks();
void BeginDraw(float p_dt);
void EndDraw();
float Back(); // while drawing: how much of a tick before the last one the picture is, for a value counted in whole ticks

// p_count values, p_stride floats apart, blended unless one jumps by more than p_maxStep in a tick (0: any step).
void Track(float* p_values, int p_count, float p_maxStep = 0.0f, int p_stride = 1);
// The same for values that had no place before this tick: they come from p_from.
void TrackFrom(float* p_values, const float* p_from, int p_count, float p_maxStep = 0.0f);
void TrackRotation(float* p_quaternion); // x, y, z, w
// Set for every frame until the next tick, so that what is built from the values is built again: the whole of it, or bits.
void Touch(int* p_flag, int p_value);
void TouchBits(unsigned int* p_flags, unsigned int p_bits);

// A menu's objects are given to other things as it moves: where the thing now in p_values was at the last tick (0: it was not
// there, so it is not blended). After the values are set.
void CameFrom(float* p_values, const float* p_from, int p_count);
void CameFrom(const cOverlay* p_overlay, const sOverlayProps& p_from);
void CameFrom(const cTextString* p_text, const sPoint& p_from); // from its place at the last tick

void Fresh(const void* p_item); // a particle, overlay or text given out anew: it did not come from where the slot was
void Forget(const void* p_block, size_t p_size); // freed memory

// A number (p_index 0 to 7, one for each car) that a rollback leaves alone: what the device's buffers were filled with last.
float& Kept(int p_index);
} // namespace SubFrame

#endif // SUBFRAME_H
