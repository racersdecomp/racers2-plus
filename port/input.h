// PLUS: the players' controls (port/input.cpp, INPUT.md). Keyboard and gamepads are live at once: a game controller
// (cController) that belongs to a user here gets the bindings of both, and the user's pads show up as one device
// (Pads()), so nothing has to be chosen. What a user's devices do ends in the controller's cControlData as before: that is
// all the simulation, replays and netplay see.
// Under port/, not src/: netplay rolls the variables of the units under src/ back, and these must stay.
#ifndef PLUS_INPUT_H
#define PLUS_INPUT_H

#include "Engine/Input/Input Device.h"

class cControlData;
class cController;

namespace Input
{
// What can be bound. The race's buttons are in the order of the game's button bits 0 to 9.
enum eAction {
	eAction_SteerLeft, eAction_SteerRight,
	eAction_Accelerate, eAction_Brake, eAction_Reverse, eAction_Fire, eAction_Boost, eAction_Talk, eAction_LookBehind,
	eAction_NextTarget, eAction_PrevTarget, eAction_Pause,
	eAction_MenuUp, eAction_MenuDown, eAction_MenuLeft, eAction_MenuRight, eAction_Confirm, eAction_Back,
	eAction_PrevBrick, eAction_NextBrick, eAction_RotateLeft, eAction_RotateRight,
	eAction_Count,
	eAction_FirstButton = eAction_Accelerate, eAction_FirstMenu = eAction_MenuUp
};
enum eDevice { eDevice_Keyboard, eDevice_Pad, eDevice_Count };
enum eKind { eKind_None, eKind_Button /* a key or a pad's button */, eKind_AxisMinus, eKind_AxisPlus };
struct sBinding {
	int kind, value;
};
enum { c_slots = 2 }; // bindings of one action on one device

// Users: the two players of a race and the menus.
enum eUser { eUser_Player1, eUser_Player2, eUser_MenuKeys, eUser_MenuPads, eUser_Count };

// p_player: 0 or 1. The menus' are player one's.
const sBinding& Binding(int p_player, int p_action, int p_device, int p_slot);

// Changing them (the binding page, Controller Config.cpp). Controls.txt in the user's folder keeps them once one has been
// changed; until then the race's keys are the save's, as in the original.
enum eBindResult { eBind_Done, eBind_Taken /* the other player's key, or an action would be left without any */ };
eBindResult Bind(int p_player, int p_action, int p_device, int p_slot, const sBinding& p_bind);
void ResetBindings(int p_player, int p_device, int p_menus); // the race's or the menus'
void SaveBindings();                                         // if any has changed
int BindingName(const sBinding& p_bind, int p_device, wchar_t* p_out, int p_size); // 0: it has none

// Hints (port/glyphs.h). The symbols follow the device last used; a pad's are its own kind's unless one is chosen here.
enum eSymbols { eSymbols_Auto, eSymbols_Xbox, eSymbols_PlayStation, eSymbols_Switch, eSymbols_Deck, eSymbols_Keyboard, eSymbols_Count };
int Symbols();
void SetSymbols(int p_symbols);
int PadSymbols(int p_player);                 // a Platform::ePadKind: whose signs that player's pad carries
int HintsOwnKeys();                           // 1: the hints are for a keyboard
int Glyph(int p_action);                      // glyphs: what the action has on the device in use
int HintGlyph(int p_action, int p_key);       // the same, -1 if it is the key the game's own picture shows
int DirectionsGlyph(int p_which);             // up and down, left and right, all; -1: the game's own
int BindingGlyph(const sBinding& p_bind, int p_kind); // of a pad's binding
const wchar_t* ButtonText(int p_player, int p_action); // for a text: the key's name or the button's glyph

// Capture: what is pressed now on the device; kind eKind_None: nothing.
sBinding Pressed(int p_device);

// The controller belongs to a user from now on; its mappings follow the bindings.
void Attach(cController* p_controller, int p_user);
void Refresh(cController* p_controller); // before every poll

cInputDevice* Pads(int p_user); // the user's pads as one device; also what the race's rumble goes to
void Update();                  // the devices have been read: who used what last

int TwoPlayers();               // two people at this machine: each has a pad and keys of their own
eDevice LastDevice(int p_player);
int LastPad(int p_player);      // its number, -1: none there
void SetLocalPlayer(int p_player); // netplay: the only one of the two at this machine; -1: no netplay

// Flying (Plus Plane.cpp). Up and down have no action of their own: they are the arrows that accelerate and reverse, a pad's left
// stick and cross, and on a touch screen the steering thumb; faster and slower are boost and brake, and a pad's or the screen's pedals.
struct sFlight {
	float m_Across, m_Climb, m_Faster; // -1 to 1
};
void Flight(const cControlData& p_data, sFlight& p_flight); // of player one, whose p_data is

int Interrupted(); // the machine has slept, or a pad in use has gone: pause
} // namespace Input

#endif // PLUS_INPUT_H
