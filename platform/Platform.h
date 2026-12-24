#ifndef PLATFORM_LAYER_H
#define PLATFORM_LAYER_H

// The platform layer: everything the game asks of the operating system goes through this interface (PORTING.md, "The platform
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
// Full screen: a borderless window over the whole screen, not topmost (Alt-Tab); the renderer sets the display mode.
int OpenWindow(const char* p_title, int p_x, int p_y, int p_width, int p_height, int p_fullscreen);
void CloseWindow();
void GetWindowSize(int* p_width, int* p_height); // of the picture, in pixels
void SetWindowSize(int p_width, int p_height);   // of the picture; returns once the window has it
void* SdlWindow();                               // the SDL_Window, for the SDL GPU backend (gfx/DeviceSDL.cpp)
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
// The user has asked to close and PollEvent has not told yet: for loops that cannot take events (the movies). Takes the
// system's events itself; the request stays for PollEvent.
int CloseRequested();

// --- Errors
// A message with OK and Cancel, above everything. 1 if answered with OK.
int ErrorBox(const char* p_message);

// --- Time
unsigned int Milliseconds();                // since some moment before the first call
unsigned long long Counter();               // the most precise clock
unsigned long long CounterFrequency();      // its ticks per second
void Delay(unsigned int p_ms);

// Calls p_callback every p_ms milliseconds on a thread of its own. Returns an id, 0 on failure.
int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user);
void RemoveTimer(int p_id);

// --- Locks (in this process; a thread may take its own again). Never destroyed: there are few.
struct sLock;
sLock* NewLock();
int TryLock(sLock* p_lock); // 0 if another thread has it, or p_lock is null
void Unlock(sLock* p_lock);

// --- Input
// The state is what the last PollEvent() that returned 0 had seen; any thread may read it. Nothing is down while the window
// does not have the focus. The harness replaces ReadKeyboard, ReadMouse, KeyHit and GamepadCount.

// Keys by PC scan code (set 1, extended keys + 0x80): DirectInput's DIK numbers, which saved key bindings hold.
enum { eKey_Escape = 0x01, eKey_F10 = 0x44, eKey_Count = 0x100 };
void ReadKeyboard(unsigned char* p_keys); // eKey_Count bytes, 0x80 if down
// 1 if it went down since the last call. Takes the system's events itself, for loops that do not call PollEvent.
int KeyHit(int p_key);
// The same for A, B or Start of any recognised pad: skips a movie, as Escape does (a Steam Deck has no keyboard).
// So does a finger on the screen.
int PadHit();

struct sMouse {
	int m_X, m_Y, m_Wheel;      // movement since the last read; the wheel counts 120 per notch
	unsigned char m_Buttons[4]; // left, right, middle, fourth
};
void ReadMouse(sMouse* p_mouse);

// On-screen controls, drawn by the page around the browser build (WEB.md "Touch"). p_set: the ones that are needed now. 0: nothing is
// held, or there are none here.
enum eTouchSet { eTouch_Nothing, eTouch_Menu, eTouch_Drive, eTouch_Explore /* and talk */, eTouch_Builder /* a menu, and turn a brick */, eTouch_Code /* letters */ };
struct sTouch {
	float m_Steer;         // -1 left to 1 right
	unsigned int m_Race;   // the race's buttons 0 to 9
	int m_Across, m_Down;  // the menus' arrows, -1 to 1
	unsigned int m_Menu;   // the menus' buttons 0 to 6 (Secondary Controls.cpp)
};
int ReadTouch(eTouchSet p_set, sTouch* p_touch);
// Where the first finger is or was last, parts of the window. -1: this screen has not been touched; else 1 while it is down.
int HasTouchScreen();
int TouchPoint(float* p_x, float* p_y);

// Pads and joysticks, numbered from 0. The count grows when another is plugged in (seen by PollEvent); one unplugged
// reads as at rest until one of its name is plugged in, which takes its number.
int GamepadCount();

struct sGamepadInfo {
	char m_Name[128];
	int m_Buttons;
	int m_Axes;
	int m_ForceAxes; // 0: no rumble and no force feedback
	int m_RangesKnown; // a recognised pad: its axes rest at 0 and end at -255 and 255
};
void GetGamepadInfo(int p_pad, sGamepadInfo* p_info);

// As DirectInput shows an Xbox controller, whatever the pad: axes left X, left Y, left trigger minus right trigger,
// right X, right Y, unused; buttons A, B, X, Y, left and right shoulder, back, start, left and right stick.
// Joysticks and wheels without that layout: their own axes and buttons in their own order.
struct sGamepad {
	int m_Axes[6]; // -255 to 255
	unsigned char m_Buttons[32];
};
void ReadGamepad(int p_pad, sGamepad* p_state);

// --- Files. The only way the game opens them. A path may use either slash and any case; a relative one starts at the
// working directory, which is the game's (read only there; saves and settings go under UserPath()).
struct sFile;
enum eOpenMode {
	eOpen_Read,
	eOpen_Create, // a new or emptied file, to read and write
	eOpen_Update  // keep what there is, make it if there is none; read and write
};
enum eSeek { eSeek_Set, eSeek_Current, eSeek_End };
sFile* FileOpen(const char* p_path, eOpenMode p_mode); // 0 on failure
void FileClose(sFile* p_file);                         // null does nothing
int FileRead(sFile* p_file, void* p_buf, unsigned int p_size);        // bytes read, -1 on failure
int FileWrite(sFile* p_file, const void* p_buf, unsigned int p_size); // bytes written, -1 on failure
long long FileSeek(sFile* p_file, long long p_offset, eSeek p_from);  // the new position, -1 on failure
long long FileSize(sFile* p_file);                                    // -1 on failure
// Replaces the whole file: written beside it as "<path>.new", flushed to the disk, renamed over it. 0 on failure, and
// what was there stays. For saves and settings, which a crash or a full disk must not take.
int SaveFile(const char* p_path, const void* p_buf, unsigned int p_size);
int PathExists(const char* p_path);                                   // a file or a directory
int MakeDirectory(const char* p_path); // the last part of it; 1 also if it is there
int ChangeDirectory(const char* p_path);
// p_path as the system knows it: its slashes, and the case the parts that exist have on disk.
void ResolvePath(const char* p_path, char* p_out, int p_size);
// The directory the game makes its own folder in for saves and settings, without a slash at the end. Windows: My
// Documents, as the original; elsewhere SDL's preferences directory; the environment's LR2_USER_DIR, if set, instead. The
// harness replaces it.
void UserPath(char* p_out, int p_size);
// What drive p_root ("X:\"; null: the current one) is: 0 removable, 1 fixed, 2 network, 3 RAM, 4 CD, 5 other.
int DriveType(const char* p_root);

// --- The original's two registry keys (elsewhere: settings.txt under UserPath(), and nothing the installer recorded). A user setting's key is made if it is not there.
// 1: written, or read from a key that was there before.
int UserSetting(const char* p_key, const char* p_name, int* p_value, int p_write);
// A directory the installer recorded. 1 if read.
int InstallSetting(const char* p_key, const char* p_name, char* p_out, int p_size);

// --- Force feedback, in DirectInput's units. A pad has a few slots, each holding one effect. Devices with force feedback
// (wheels) get the effects; rumble pads get a mix on their two motors (springs and friction cannot be felt there).
enum eForceType { eForce_Constant, eForce_Spring, eForce_Friction, eForce_Sine };
enum { eForce_Slots = 8 };
struct sForce {
	eForceType m_Type;
	int m_Axes;              // 1 or 2
	int m_Magnitude;         // constant and sine: up to 10000, constant may be negative
	int m_Direction[2];      // cartesian
	int m_Coefficient;       // spring and friction: up to 10000, may be negative
	unsigned int m_PeriodUs; // sine
	unsigned int m_DurationUs; // eForce_Forever until stopped
};
const unsigned int eForce_Forever = 0xffffffffu;
void StartForce(int p_pad, int p_slot, const sForce* p_force); // starts or restarts
void StopForce(int p_pad, int p_slot);
void StopAllForces(int p_pad);
void SetAutoCentre(int p_pad, int p_on);

} // namespace Platform

#endif // PLATFORM_LAYER_H
