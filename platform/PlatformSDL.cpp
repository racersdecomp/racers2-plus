// The platform layer on SDL3 (Platform.h).
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the system's entry point: calls main() below
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include "platform/PlatformWin32.h"

#include <windows.h>
#endif

static SDL_Window* s_window;
static int s_textInput;

int main(int p_argc, char** p_argv)
{
	size_t size = 1;
	int i;
	for (i = 1; i < p_argc; i++) {
		size += strlen(p_argv[i]) + 3;
	}

	// One string again: the game searches it for its switches. Quotes go back around what needs them.
	char* cmdLine = (char*) calloc(size, 1);
	if (!cmdLine) {
		return 1;
	}
	for (i = 1; i < p_argc; i++) {
		const char* quote = strchr(p_argv[i], ' ') ? "\"" : "";
		if (i > 1) {
			strcat(cmdLine, " ");
		}
		strcat(cmdLine, quote);
		strcat(cmdLine, p_argv[i]);
		strcat(cmdLine, quote);
	}

	int result = GameMain(cmdLine);
	free(cmdLine);
	return result;
}

namespace Platform
{

int Init()
{
#ifdef _WIN32
	// As the original: Windows scales the window on a high-density display. (Our own scaling comes with the renderer.)
	SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "unaware");
	SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "101");
	SDL_RegisterApp("Saracen II", CS_HREDRAW | CS_VREDRAW, NULL); // the original's window class
#endif
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"); // eEvent_Close comes from the window only
	return SDL_Init(SDL_INIT_VIDEO);
}

void Quit()
{
	SDL_Quit();
}

// --- The window

int OpenWindow(const char* p_title, int p_x, int p_y, int p_width, int p_height, int p_fullscreen)
{
	SDL_Rect screen = {0, 0, 640, 480};
	SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen);
	SDL_WindowFlags flags = 0;
	if (p_fullscreen) {
		flags = SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALWAYS_ON_TOP;
		p_x = screen.x;
		p_y = screen.y;
		p_width = screen.w;
		p_height = screen.h;
	}
	else {
		p_x = p_x ? p_x : (int) SDL_WINDOWPOS_UNDEFINED;
		p_y = p_y ? p_y : (int) SDL_WINDOWPOS_UNDEFINED;
		p_width = p_width ? p_width : screen.w / 4 * 3;
		p_height = p_height ? p_height : screen.h / 4 * 3;
	}

	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, p_title);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, p_x);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, p_y);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, p_width);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, p_height);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, flags);
#ifdef _WIN32
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_EXTERNAL_GRAPHICS_CONTEXT_BOOLEAN, true); // Direct3D 8 draws
#endif
	s_window = SDL_CreateWindowWithProperties(props);
	SDL_DestroyProperties(props);
	if (!s_window) {
		return 0;
	}

	SDL_RaiseWindow(s_window);
	return 1;
}

void CloseWindow()
{
	SDL_DestroyWindow(s_window);
	s_window = NULL;
	s_textInput = 0;
}

void GetWindowSize(int* p_width, int* p_height)
{
	*p_width = 0;
	*p_height = 0;
	SDL_GetWindowSizeInPixels(s_window, p_width, p_height);
}

int WindowVisible()
{
	return s_window && !(SDL_GetWindowFlags(s_window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED));
}

void RaiseWindow()
{
	if (s_window) {
		SDL_RaiseWindow(s_window);
	}
}

void ShowCursor(int p_show)
{
	if (p_show) {
		SDL_ShowCursor();
	}
	else {
		SDL_HideCursor();
	}
}

// --- Events

int PollEvent(sEvent* p_event)
{
	static const char* s_text; // what is left of the last text event (SDL keeps the string until the next poll)
	SDL_Event event;

	for (;;) {
		if (s_text) {
			p_event->m_Type = eEvent_Text;
			p_event->m_Char = SDL_StepUTF8(&s_text, NULL);
			if (p_event->m_Char) {
				return 1;
			}
			s_text = NULL;
		}

		if (!SDL_PollEvent(&event)) {
			return 0;
		}

		switch (event.type) {
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		case SDL_EVENT_QUIT:
			p_event->m_Type = eEvent_Close;
			p_event->m_Char = 0;
			return 1;
		case SDL_EVENT_TEXT_INPUT:
			s_text = event.text.text;
			break;
		case SDL_EVENT_KEY_DOWN:
			if (s_textInput) {
				if (event.key.key == SDLK_BACKSPACE) {
					s_text = "\b";
				}
				else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) {
					s_text = "\r";
				}
			}
			break;
		}
	}
}

void SetTextInput(int p_on)
{
	if (s_window && s_textInput != p_on) {
		s_textInput = p_on;
		if (p_on) {
			SDL_StartTextInput(s_window);
		}
		else {
			SDL_StopTextInput(s_window);
		}
	}
}

// --- Time

unsigned int Milliseconds()
{
	return (unsigned int) SDL_GetTicks();
}

unsigned long long Counter()
{
	return SDL_GetPerformanceCounter();
}

unsigned long long CounterFrequency()
{
	return SDL_GetPerformanceFrequency();
}

void Delay(unsigned int p_ms)
{
	SDL_Delay(p_ms);
}

struct sTimer {
	void (*m_Callback)(void*);
	void* m_pUser;
	SDL_TimerID m_Id;
};

static sTimer s_timers[8];

static Uint32 SDLCALL TimerCallback(void* p_timer, SDL_TimerID, Uint32 p_interval)
{
	sTimer* timer = (sTimer*) p_timer;
	timer->m_Callback(timer->m_pUser);
	return p_interval;
}

int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user)
{
	for (int i = 0; i < 8; i++) {
		sTimer* timer = &s_timers[i];
		if (!timer->m_Id) {
			timer->m_Callback = p_callback;
			timer->m_pUser = p_user;
			timer->m_Id = SDL_AddTimer(p_ms ? p_ms : 1, TimerCallback, timer);
			return timer->m_Id ? i + 1 : 0;
		}
	}

	return 0;
}

void RemoveTimer(int p_id)
{
	if (p_id > 0 && p_id <= 8 && s_timers[p_id - 1].m_Id) {
		SDL_RemoveTimer(s_timers[p_id - 1].m_Id);
		s_timers[p_id - 1].m_Id = 0;
	}
}

// --- Windows only

#ifdef _WIN32

int ClaimSingleInstance(const char* p_title)
{
	if (CreateMutexA(NULL, FALSE, "Saracen II") && GetLastError() != ERROR_ALREADY_EXISTS) {
		return 1;
	}

	HWND other = FindWindowA("Saracen II", p_title);
	if (other) {
		if (IsIconic(other)) {
			ShowWindow(other, SW_RESTORE);
		}
		SetForegroundWindow(other);
	}
	return 0;
}

void* NativeWindow()
{
	return SDL_GetPointerProperty(SDL_GetWindowProperties(s_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

void* NativeInstance()
{
	return GetModuleHandleA(NULL);
}

static int (*s_hook)(unsigned int, unsigned int, long);

static bool SDLCALL MessageHook(void*, MSG* p_msg)
{
	return s_hook(p_msg->message, p_msg->wParam, p_msg->lParam) != 0;
}

void SetNativeMessageHook(int (*p_hook)(unsigned int p_msg, unsigned int p_wParam, long p_lParam))
{
	s_hook = p_hook;
	SDL_SetWindowsMessageHook(p_hook ? MessageHook : NULL, NULL);
}

#else

int ClaimSingleInstance(const char*)
{
	return 1;
}

#endif

} // namespace Platform
