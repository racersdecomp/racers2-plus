// PLUS: netplay_screen.h.
#include "netplay_screen.h"
#include "lobby.h"
#include "netplay_transport.h"
#include "port/input.h"

#include "Engine/Render/Overlay.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Blend.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Overlay/Font.h"
#include "platform/Platform.h"

#include <math.h>
#include <new>
#include <stdio.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/em_js.h>
// clang-format off
EM_JS(int, ScreenShares, (), { return navigator.share && matchMedia('(pointer: coarse)').matches ? 1 : 0; });
EM_JS(void, ScreenCopy, (const char* p_text, int p_share), {
  Module.copied = 0;
  const text = UTF8ToString(p_text);
  const copy = async () => {
    try {
      if (p_share) {
        try {
          await navigator.share({ title: document.title, url: text });
          return 2;
        } catch (e) {
          if (e.name === 'AbortError') return 2; // the player closed it
        }
      }
      await navigator.clipboard.writeText(text);
      return 1;
    } catch {
      return -1;
    }
  };
  // Browsers allow it only just after the player did something, and a finger counts when it is lifted: the game has seen it go down.
  const ends = ['pointerup', 'touchend', 'keyup'];
  let timer = 0;
  const go = () => {
    clearTimeout(timer);
    ends.forEach(e => removeEventListener(e, go, true));
    copy().then(how => Module.copied = how);
  };
  if (navigator.userActivation?.isActive ?? true) return go();
  ends.forEach(e => addEventListener(e, go, true));
  timer = setTimeout(go, 1000);
});
EM_JS(int, ScreenCopied, (), { return Module.copied | 0; });
// clang-format on
#else
extern "C" bool SDL_SetClipboardText(const char* p_text);
#endif

namespace Screen
{
namespace
{
const char* const c_texts[c_emotes] = {"HELLO!", "NICE ONE!", "THANKS!", "HA HA!", "OOPS!", "WATCH OUT!", "GOOD LUCK!", "WELL DONE!"};
const unsigned int c_white = 0xffffffffu, c_yellow = 0xffffd820u, c_dark = 0xa0101828u;

char s_message[128];
unsigned int s_messageUntil;
int s_countdown = -1;
struct {
	int emote;
	unsigned int until;
	char name[32]; // he may leave meanwhile
} s_said[Lobby::c_players];

int s_wheel, s_wheelPad, s_picked = -1; // open, by a pad, the emote it points at
unsigned int s_saidAt;
unsigned char s_wasDown[c_emotes];

unsigned int Now() { return (unsigned int) NetSystem::Ms(); }

// The player has put this key or pad axis to another use.
int Bound(int p_device, int p_value, int p_axis)
{
	for (int action = 0; action < Input::eAction_Count; action++) {
		for (int slot = 0; slot < Input::c_slots; slot++) {
			const Input::sBinding& bind = Input::Binding(0, action, p_device, slot);
			if (bind.value == p_value && (p_axis ? bind.kind == Input::eKind_AxisMinus || bind.kind == Input::eKind_AxisPlus
												 : bind.kind == Input::eKind_Button)) {
				return 1;
			}
		}
	}
	return 0;
}
} // namespace

void Message(const char* p_text, unsigned int p_ms)
{
	snprintf(s_message, sizeof(s_message), "%s", p_text);
	s_messageUntil = p_ms ? Now() + p_ms : 0;
}

void Countdown(int p_seconds)
{
	s_countdown = p_seconds;
}

void ShowEmote(int p_slot, int p_emote)
{
	if (p_slot >= 0 && p_slot < Lobby::c_players && p_emote >= 0 && p_emote < c_emotes) {
		s_said[p_slot].emote = p_emote;
		s_said[p_slot].until = Now() + 4000;
		snprintf(s_said[p_slot].name, sizeof(s_said[p_slot].name), "%s", Lobby::NameOf(p_slot));
	}
}

int UpdateWheel(unsigned int p_now, int p_mayOpen)
{
	unsigned char keys[Platform::eKey_Count];
	Platform::ReadKeyboard(keys);
	int said = -1;
	for (int i = 0; i < c_emotes; i++) {
		int down = keys[0x3b + i] && !Bound(Input::eDevice_Keyboard, 0x3b + i, 0); // F1 to F8
		if (down && !s_wasDown[i]) {
			said = i;
		}
		s_wasDown[i] = (unsigned char) down;
	}
	int pad = 0, picked = -1;
	for (int p = 0; p < Platform::GamepadCount(); p++) {
		Platform::sGamepad state;
		Platform::ReadGamepad(p, &state);
		float x = (float) state.m_Axes[3], y = (float) state.m_Axes[4];
		if (x * x + y * y > (s_wheelPad ? 90.0f * 90.0f : 160.0f * 160.0f)) {
			pad = 1;
			picked = (int) floorf(atan2f(x, -y) * (4.0f / 3.14159265f) + 8.5f) % c_emotes; // from the top, clockwise
		}
	}
	if (pad && (Bound(Input::eDevice_Pad, 3, 1) || Bound(Input::eDevice_Pad, 4, 1))) {
		pad = 0;
	}
	if (s_wheelPad && !pad) {
		said = s_picked; // let go
	}
	s_wheelPad = pad && p_mayOpen;
	s_picked = picked;
	s_wheel = p_mayOpen && (pad || (keys[0x14] && !Bound(Input::eDevice_Keyboard, 0x14, 0)));
	if (said < 0 || !p_mayOpen || p_now - s_saidAt < 1000) {
		return -1;
	}
	s_saidAt = p_now;
	return said;
}

#ifdef __EMSCRIPTEN__
int Shares() { return ScreenShares(); }
void Copy(const char* p_text, int p_link) { ScreenCopy(p_text, p_link && Shares()); }
int Copied() { return ScreenCopied(); }
#else
static int s_copied;
int Shares() { return 0; }
void Copy(const char* p_text, int) { s_copied = SDL_SetClipboardText(p_text) ? 1 : -1; }
int Copied() { return s_copied; }
#endif

// --- drawing

namespace
{
cTextString* String(const char* p_text, float p_scale, unsigned int p_colour)
{
	cFont* font = gTheGameManager.pFontManager ? gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle] : 0;
	if (!font || !p_text[0]) {
		return 0;
	}
	static double s_memory[(sizeof(cTextString) + 7) / 8];
	static cTextString* s_string;
	if (!s_string) {
		s_string = new (s_memory) cTextString;
	}
	sTextStringProps props;
	props.m_font = font;
	props.Colour = cBGRA(p_colour);
	props.Scale = p_scale;
	props.TextFlags = 8;
	s_string->Desc = props;
	s_string->Flags = 3;
	s_string->SetText((unsigned char*) p_text, 8, 0.0f);
	return s_string;
}
} // namespace

float Width(const char* p_text, float p_scale)
{
	cTextString* string = String(p_text, p_scale, c_white);
	return string ? string->CalcStringWidth() : 0.0f;
}

void Text(const char* p_text, float p_x, float p_y, float p_scale, unsigned int p_colour, eAlign p_align, float p_most)
{
	cTextString* s_string = String(p_text, p_scale, p_colour);
	if (!s_string) {
		return;
	}
	if (p_most > 0.0f && s_string->CalcStringWidth() > p_most) {
		s_string->SetScale(p_scale * p_most / s_string->CalcStringWidth());
	}
	s_string->SetPosition(sPoint(p_x, p_y), p_align == eCentre ? 1 : p_align == eRight ? 2 : 0);
	cTextureBlends state;
	state.Reset(1);
	state.AddLayer(0, 0, 0, 0);
	s_string->Render(state);
}

void Box(float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour)
{
	cTextureBlends state;
	state.Reset(1);
	state.AddLayer(0, -1, 0, 0);
	sOverlayProps quad;
	quad.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
	quad.Transparency = tAdditiveAlpha;
	quad.Colour = p_colour;
	quad.Positions[0] = sPoint(p_left, p_top);
	quad.Positions[1] = sPoint(p_right, p_bottom);
	cRenderer::Instance()->RenderOverlay(&quad, state);
}

void Draw(int p_lobby)
{
	unsigned int now = Now();
	if (s_message[0]) {
		if (s_messageUntil && (int) (now - s_messageUntil) > 0) {
			s_message[0] = 0;
		}
		Text(s_message, 0.5f, 0.12f, 0.5f, c_white, eCentre);
	}
	if (s_countdown >= 0 && !p_lobby) {
		char text[32];
		snprintf(text, sizeof(text), "RACE ENDS IN %d", s_countdown);
		Text(text, 0.5f, 0.2f, 0.5f, s_countdown <= 5 && now / 250 % 2 ? 0xffff4030u : c_yellow, eCentre);
	}
	int line = 0;
	for (int i = 0; i < Lobby::c_players; i++) {
		if (s_said[i].until && (int) (now - s_said[i].until) < 0) {
			char text[64];
			snprintf(text, sizeof(text), "%s: %s", s_said[i].name, c_texts[s_said[i].emote]);
			float y = (p_lobby ? 0.54f : 0.48f) + 0.042f * (float) line++;
			Text(text, p_lobby ? 0.07f : 0.04f, y, 0.4f, c_yellow, eLeft);
		}
	}
	if (s_wheel) {
		Box(0.2f, 0.26f, 0.8f, 0.76f, c_dark);
		for (int i = 0; i < c_emotes; i++) {
			float angle = (float) i * (3.14159265f / 4.0f);
			float x = 0.5f + 0.19f * sinf(angle), y = 0.49f - 0.2f * cosf(angle);
			char text[32];
			snprintf(text, sizeof(text), s_wheelPad ? "%s" : "%s F%d", c_texts[i], i + 1);
			Text(text, x, y - 0.02f, i == s_picked ? 0.55f : 0.42f, i == s_picked ? c_yellow : c_white, eCentre);
		}
	}
}
} // namespace Screen
