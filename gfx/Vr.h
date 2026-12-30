// PLUS: a headset (/vr, Windows, OpenXR). DeviceSDL draws the frame's list once more for each eye; this says from where,
// and takes the two pictures to the headset. LR2_VR_FAKE=<degrees of head turn>: no headset, the eyes side by side in
// the window.

#ifndef GFX_VR_H
#define GFX_VR_H

struct SDL_GPUDevice;
struct SDL_GPUCommandBuffer;
struct SDL_GPUTexture;

namespace Vr
{
// An eye, for points in the camera's space in the game's units (x right, y up, z ahead): the clip coordinate's x, y and
// w are the dot products of (x, y, z, 1) with these.
struct sEye {
	float m_x[4], m_y[4], m_w[4];
};

struct sFrame {
	sEye m_eyes[2];
	unsigned int m_width, m_height; // of an eye's picture
	float m_unit;                   // game units in a metre
};

int Wanted(); // this process draws for a headset: the 64-bit game with the setting or /vr and a headset to be had, or LR2_VR_FAKE
// The setting (Graphics, Display). Only the 64-bit game, which is what Windows players get, can drive a headset.
int Available();           // VR can be had from here
void Switch(int p_on);     // the player's choice, kept: the game is then to be asked to quit
int Switching();
char* Start(char* p_args); // at the start: the 64-bit game's memory limit, and the arguments to go on with
int Finish(const char* p_args); // at the end, after Switch: restarts the game -> what to exit with
int Fake();
// The GPU device for the headset's graphics card, and the session. -> 0: no headset, carry on without
SDL_GPUDevice* CreateDevice(unsigned int p_formats, bool p_debug);
void Close(SDL_GPUDevice* p_gpu);

// Waits for the headset's next frame. -> 0: nothing to draw for it
int Begin(SDL_GPUDevice* p_gpu, sFrame* p_frame);
// The two pictures (B8G8R8A8, of the frame's size) go to the headset's images, in p_commands.
void Copy(SDL_GPUCommandBuffer* p_commands, SDL_GPUTexture* const p_eyes[2]);
void End(); // after p_commands has been submitted
int Running(); // the headset sets the pace
// The view is from a car's seat: the car is of a size to sit in, and no longer a toy.
void Seated(int p_seated);

// A sprite of the screen that belongs in the world, keyed by its sOverlayProps until Forget.
struct sPlacing {
	float m_depth; // along the camera's ray through it; 0: at infinity, as the sun is; -1: over the whole view
	int m_own;     // scaled about its own middle. Else m_from, a point of the HUD's layout, goes to m_to
	float m_from[2], m_to[2];
	float m_scale; // against the panel's size
};
void Place(const void* p_key, const sPlacing& p_placing);
void Place(const void* p_key, float p_depth); // about its own middle, at c_placedSize
int Placed(const void* p_key, sPlacing* p_placing);
// Everything drawn until Under(0) that has no placing of its own goes by this one: text and pictures made on the fly.
void Under(const sPlacing* p_placing);
void Forget();
// An m_depth: left on the panel where it is, only resized (about m_from, which goes to m_to).
const float c_onPanel = -2.0f;
// Others: -1: the screen's sheet, stretched past every edge of what is seen. This: its width past every edge, its height
// that of the eye's picture (bands that move down it).
const float c_overView = -3.0f;
// A placed sprite's size against the panel's, so that it looks about as large.
const float c_placedSize = 0.3f;
} // namespace Vr

#endif // GFX_VR_H
