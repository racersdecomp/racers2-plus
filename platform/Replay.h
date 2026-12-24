#ifndef PLATFORM_REPLAY_H
#define PLATFORM_REPLAY_H

// A deterministic run without the test harness, for builds the harness cannot drive (x86_64): scripted keys, a
// fixed-step clock, a hidden window and a state dump per presented frame. Off unless LR2_REPLAY is set, and in a harness
// run these paths are never reached (it replaces the layer's functions at their entry points). tools/port_replay.py.
//
//   LR2_REPLAY=<file>      turns it on; the state of every frame goes there, then " S " and a hash of the sound
//                          buffers' controls (platform/Sound.h SoundStateHash)
//   LR2_REPLAY_KEYS=...    "6:ENTER/D,42:UP/D:20000": seconds : key [: hold ms]; /D keyboard state, /A key hits only
//   LR2_REPLAY_PAD=...     PLUS: a scripted gamepad: "6:A,7.5:LX-:2000,12:1/START": seconds : [pad /] button or axis with its
//                          direction [: hold ms]. A B X Y LB RB BACK START LS RS UP DOWN LEFT RIGHT LT RT P1-P4, LX- LX+ LY-
//                          LY+ RX- RX+ RY- RY+; "WAKE": as if the machine had slept. LR2_REPLAY_PADS=xbox,deck,...: how many
//                          pads and their kinds (xbox, playstation, switch, deck, joystick); one Xbox pad if only the script is set
//                          "6:MOUSE/0.5/0.4": the pointer goes there (parts of the window) and clicks 0.1 s later; ":0": no click
//   LR2_REPLAY_FORCES=<file>  PLUS: what the scripted pads would feel: frame, pad, slot, type, magnitude, microseconds; or "stop"
//   LR2_REPLAY_FRAMES=N    the game exits after frame N
//   LR2_REPLAY_PER_TICK=K[,N] PLUS: from step N on K frames are presented in every step of 1/30 s: 3 is 90 a second. The
//                          state is written for the frame at the step's own time, keys go by the step, and FRAMES counts steps, so
//                          the file can be compared with one made at another K. LR2_FRAMEDUMP counts presented frames.
//   LR2_REPLAY_AUDIO=<file>  what the mixer makes of it, by the fake clock: stereo floats at 44100 Hz (tools/audio_test.py)
//   LR2_REPLAY_VOICES=<file> PLUS: how many sounds play, a line for each time the mixer runs
//   LR2_SOUND_LOG=<file>    PLUS, without a replay too: how full the table of loaded sounds is, a line for each new most and each refused
//   LR2_SOUND_SLOTS=<n>     PLUS, without a replay too: makes that table smaller, to try out a full one
//   LR2_REPLAY_SHOWN=1     the window is shown after all (port_replay.py under Wine)
//   LR2_REPLAY_MOVIES=1    movies play (by the fake clock) instead of being skipped
//   LR2_REPLAY_STEER=<file>   autosteer, as LR2HOOK_AUTOSTEER (tools/steer/sandybay.txt)
//   LR2_REPLAY_ACTIONS=<file> teleports and weapons, as LR2HOOK_ACTIONS (tools/steer/*_act.txt)
//   LR2_REPLAY_TOUCH=1     PLUS: the page's touch controls are asked all the same (web)
//   LR2_REPLAY_PLANE=<file>  PLUS: the hidden plane, a line a frame (port/replay_state.cpp WritePlane; tools/planes_test.py)

#include "platform/Platform.h"

#include <stdio.h>

namespace Replay
{
void Start(); // reads the environment; on the main thread
int Active();

unsigned long long Microseconds(); // the fake clock
void Delay(unsigned int p_ms);
int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user);
void RemoveTimer(int p_id);

void ReadKeyboard(unsigned char* p_keys); // 256, by DIK number
int KeyHit(int p_key);                    // DIK number
int GamepadCount();                       // PLUS
void GetGamepadInfo(int p_pad, Platform::sGamepadInfo* p_info);
void Force(int p_pad, int p_slot, const Platform::sForce* p_force); // 0: stopped
void ReadGamepad(int p_pad, Platform::sGamepad* p_state);
int Interrupted();
int HasMouse(); // the script has MOUSE in it
int Pointer(float* p_x, float* p_y);
void ReadMouse(Platform::sMouse* p_mouse); // its buttons only

void Frame(); // once per presented frame

// For the driver in port/replay_state.cpp: the key clock, and keys it holds on top of the script (1 UP, 2 LEFT,
// 4 RIGHT, 8 DOWN; keyboard state only).
unsigned int KeyTime();
void HoldKeys(unsigned int p_bits);

// The game's state for frame p_frame as one line, without the newline (port/replay_state.cpp).
void SetStateWriter(void (*p_writer)(FILE* p_file));

void Fail(const char* p_message); // log it and end the process
} // namespace Replay

#endif // PLATFORM_REPLAY_H
