// PLUS: port/orbit.h

#include "port/orbit.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "gfx/Vr.h"
#include "platform/Platform.h"
#include "platform/Replay.h"
#include "port/input.h"

#include <SDL3/SDL_timer.h>
#include <math.h>

namespace Orbit
{
namespace
{
const float c_dead = 0.25f;     // of the stick's way
const float c_quickness = 8.0f; // of the way there left after a second: e to the minus this

float s_angle[2];
const cCamera* s_turned[2];

// The stick of the player's pad, -1 to 1. A wheel's fourth axis may be anything, and one bound to something is that.
float Stick(int p_player)
{
	const int pad = Input::LastPad(p_player);
	if (pad < 0) {
		return 0.0f;
	}
	Platform::sGamepadInfo info;
	Platform::GetGamepadInfo(pad, &info);
	if (info.m_Kind == Platform::ePadKind_Joystick) {
		return 0.0f;
	}
	for (int action = 0; action < Input::eAction_Count; action++) {
		for (int slot = 0; slot < Input::c_slots; slot++) {
			const Input::sBinding& bind = Input::Binding(p_player, action, Input::eDevice_Pad, slot);
			if ((bind.kind == Input::eKind_AxisMinus || bind.kind == Input::eKind_AxisPlus) && bind.value == 3) {
				return 0.0f;
			}
		}
	}
	Platform::sGamepad state;
	Platform::ReadGamepad(pad, &state);
	const float at = (float) state.m_Axes[3] / 255.0f;
	const float past = (fabsf(at) - c_dead) / (1.0f - c_dead);
	return past <= 0.0f ? 0.0f : at < 0.0f ? -past : past;
}

// about the world's upright, to the right
Vector Round(const Vector& p_v, float p_sin, float p_cos)
{
	return Vector(p_v.x * p_cos + p_v.z * p_sin, p_v.y, p_v.z * p_cos - p_v.x * p_sin);
}
} // namespace

int Turned(const cCamera* p_camera)
{
	return p_camera && (p_camera == s_turned[0] || p_camera == s_turned[1]);
}

void Apply()
{
	s_turned[0] = s_turned[1] = 0;
	static unsigned long long s_then;
	const unsigned long long now = SDL_GetTicksNS();
	float passed = (float) (now - s_then) * 1e-9f;
	s_then = now;
	passed = passed > 0.1f ? 0.1f : passed;
	if (Vr::Wanted() || Replay::Active() || PlusSettings::Original() || !gpRaceData) {
		return;
	}
	int done = 0; // players already seen to
	for (int i = 0; i < gpRaceData->NumberOfRacers && i < 8; i++) {
		cLegoRacer* racer = gpRaceData->m_pRacer[i];
		cCamera* camera = racer ? racer->m_pCamera : 0;
		cGeneralMobile* car = camera ? racer->GetCurrentMobile() : 0;
		if (!car || !car->pRenderObject || racer->m_Mode >= 4) {
			continue;
		}
		const int player = i == 1 && Input::TwoPlayers() ? 1 : 0;
		if (done & (1 << player)) {
			continue;
		}
		done |= 1 << player;
		const float to = Stick(player) * 3.1415927f;
		s_angle[player] += (to - s_angle[player]) * (1.0f - expf(-c_quickness * passed));
		if (fabsf(s_angle[player]) < 0.002f && to == 0.0f) {
			s_angle[player] = 0.0f;
			continue;
		}
		const float angle = Tour::Mirrored() ? -s_angle[player] : s_angle[player];
		const float sn = sinf(angle), cs = cosf(angle);
		const Vector middle = car->pRenderObject->Pos;
		Vector from = camera->RenderPos;
		from -= middle;
		Vector at = Round(from, sn, cs);
		at += middle;
		Matrix turn;
		turn = camera->RenderOri;
		const Vector ahead = Round(Vector(turn.m[0][2], turn.m[1][2], turn.m[2][2]), sn, cs);
		const Vector up = Round(Vector(turn.m[0][1], turn.m[1][1], turn.m[2][1]), sn, cs);
		Vector look = at;
		look += ahead;
		Quaternion facing = camera->RenderOri;
		facing.CreateLineOfSightOri(look, at, up, 0);
		camera->RenderPos = at;
		camera->RenderOri = facing;
		camera->ZDirection.Set(ahead.x, ahead.y, ahead.z);
		s_turned[player] = camera;
	}
}
} // namespace Orbit
