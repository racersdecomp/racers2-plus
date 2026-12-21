#ifndef PLATFORM_LAYER_H
#define PLATFORM_LAYER_H

// The platform layer: everything the game asks of the operating system goes through this interface (PLAN.md, "Platform
// layer"). No SDL and no Windows types here; PlatformSDL.cpp implements it with SDL3. What only exists on Windows, and
// only until the renderer, input and sound have moved, is in PlatformWin32.h.
//
// The test harness (hook/hookmain.cpp) replaces the clock, the timers and WindowVisible() at their entry points: call them,
// never SDL's clock, and keep them out of line.

// The game's entry point; the layer has the system's. p_cmdLine: the arguments without the program name, writable.
int GameMain(char* p_cmdLine);

namespace Platform
{

// 0 if another copy of the game runs (its window is brought to the front).
int ClaimSingleInstance(const char* p_title);
int Init(); // 0 on failure
void Quit();

// --- The window: there is one.
// Position 0 means anywhere, size 0 three quarters of the screen. The size is that of the picture, without the frame.
// Full screen: a borderless window over the whole screen, above the others; the renderer sets the display mode.
int OpenWindow(const char* p_title, int p_x, int p_y, int p_width, int p_height, int p_fullscreen);
void CloseWindow();
void GetWindowSize(int* p_width, int* p_height); // of the picture, in pixels
int WindowVisible();                             // open and not minimised, whether it has the focus or not
void RaiseWindow();
void ShowCursor(int p_show);

// --- Events
enum eEvent {
	eEvent_Close, // the user wants to close the window
	eEvent_Text   // a character was typed (only while SetTextInput is on); '\b' and '\r' for backspace and return
};

struct sEvent {
	eEvent m_Type;
	unsigned int m_Char; // eEvent_Text: a Unicode code point
};

int PollEvent(sEvent* p_event); // 0 when there are no more
void SetTextInput(int p_on);

// --- Time
unsigned int Milliseconds();                // since some moment before the first call
unsigned long long Counter();               // the most precise clock
unsigned long long CounterFrequency();      // its ticks per second
void Delay(unsigned int p_ms);

// Calls p_callback every p_ms milliseconds on a thread of its own. Returns an id, 0 on failure.
int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user);
void RemoveTimer(int p_id);

} // namespace Platform

#endif // PLATFORM_LAYER_H
