// PLUS: cockpit.h.

#include "port/cockpit.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Special.h"
#include "Game Code/Overlay/hud.h"
#include "gfx/Vr.h"
#include "platform/Platform.h"
#include "port/input.h"

#include <stdio.h>
#include <stdlib.h>

namespace Cockpit
{
namespace
{
const int c_key = 0x2f; // V
// From where the figure sits, in units: how far forward of it the eyes are.
const float c_ahead = 0.1f;
const float c_follow = 0.5f; // of the way to the car's heading left behind each tick: its twitches are not the head's

const cCamera* s_camera; // the one in the seat
const cCamera* s_left;   // ... or that was until now
const cObject* s_head;
Vector s_ahead;

int On()
{
	return PlusSettings::Get(PlusSettings::eCockpit) == 1;
}

// Of the view p_camera draws, while there is racing to be seen.
cHUD* Hud(const cCamera* p_camera)
{
	cHUDManager* huds = gTheGameManager.pHUDManager;
	for (int i = 0; huds && i < huds->NumHUDs; i++) {
		cHUD* hud = huds->pHUDs[i];
		if (hud && hud->pCamera == p_camera && hud->pRacer && (hud->HudState == HUDStateStartRace || hud->HudState == HUDStateNormal)) {
			return hud;
		}
	}
	return 0;
}

int Toggle()
{
	unsigned char keys[Platform::eKey_Count];
	Platform::ReadKeyboard(keys);
	int down = keys[c_key] != 0;
	const int pad = Input::LastPad(0);
	if (pad >= 0) {
		Platform::sGamepad state;
		Platform::ReadGamepad(pad, &state);
		down |= state.m_Buttons[Platform::ePad_LeftStick] != 0;
	}
	// A control the player has given to something else is that's.
	for (int action = 0; action < Input::eAction_FirstMenu; action++) {
		for (int slot = 0; slot < Input::c_slots; slot++) {
			const Input::sBinding& key = Input::Binding(0, action, Input::eDevice_Keyboard, slot);
			const Input::sBinding& button = Input::Binding(0, action, Input::eDevice_Pad, slot);
			if ((key.kind == Input::eKind_Button && key.value == c_key) ||
				(button.kind == Input::eKind_Button && button.value == Platform::ePad_LeftStick)) {
				return 0;
			}
		}
	}
	return down;
}
} // namespace

int Seated(const cCamera* p_camera)
{
	return p_camera && p_camera == s_camera && Hud(p_camera);
}

void Poll()
{
	if (!Vr::Wanted()) {
		return;
	}
	static int s_was;
	const int down = Toggle();
	if (down && !s_was) {
		cHUDManager* huds = gTheGameManager.pHUDManager;
		for (int i = 0; huds && i < huds->NumHUDs; i++) {
			if (huds->pHUDs[i] && Hud(huds->pHUDs[i]->pCamera)) {
				PlusSettings::Set(PlusSettings::eCockpit, !On());
				break;
			}
		}
	}
	s_was = down;
	Vr::Seated(Seated(s_camera));
}

void Leave(const cCamera* p_camera)
{
	if (s_camera == p_camera) {
		s_left = p_camera;
		s_camera = 0;
	}
	else if (s_left == p_camera) {
		s_left = 0;
	}
}

int Camera(cLegoRacer* p_racer, cCamera* p_camera)
{
	cHUD* hud = Vr::Wanted() && On() ? Hud(p_camera) : 0;
	cLegoMiniFig* figure = hud && hud->pRacer == p_racer && p_racer->m_Mode != tRacerModeOnFoot
		? ((cLegoNormalRacer*) p_racer)->m_pMiniFig : 0;
	// Plus's mechs, animals and boats are models of their own, with no seat that can be seen out of: the chase camera's.
	cGeneralMobile* car = figure && PlusSpecial::KindOf(gpRaceData->RacerData[p_racer->m_RacerID].Bricks) < 0
		? p_racer->GetCurrentMobile() : 0;
	if (!car) {
		return 0;
	}
	const Matrix* matrix = car->GetRotationMat();
	const Vector forward(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
	const Vector up(matrix->m[0][1], matrix->m[1][1], matrix->m[2][1]);
	// Level, but for a magnet track, which may run up a wall.
	const Vector lift = (p_racer->m_RacerFlags & 4) ? up : Vector(0.0f, 1.0f, 0.0f);
	if (s_left != p_camera) {
		s_ahead = forward;
	}
	else {
		s_ahead *= c_follow;
		s_ahead.AddScaled(forward, 1.0f - c_follow);
	}
	s_ahead.Normalise();
	s_camera = p_camera;
	s_head = (const cObject*) figure->m_pHead;

	Vector base = *car->GetPosition();
	base += p_racer->m_PositionOffset;
	Vector eye;
	Quaternion turn;
	figure->GetSeat(&base, eye, turn);
	const cCarShellManager* shells = ((cLegoCar*) car)->m_pShellManager;
	eye.AddScaled(up, c_eyes + (shells ? shells->m_plusSeatRise : 0.0f));
	eye.AddScaled(forward, c_ahead);
	Vector look = s_ahead;
	if (look.Dot(lift) > 0.9f || look.Dot(lift) < -0.9f) {
		look = up; // on its nose or tail: any way that is not straight up
		look *= -1.0f;
	}
	if (p_racer->m_RacerFlags & 0x100) { // looking back: about
		Vector along = lift;
		along *= 2.0f * look.Dot(lift);
		along -= look;
		look = along;
	}
	Vector target = eye;
	target.AddScaled(look, 10.0f);
	p_camera->PointAtThereFromHere(eye, target, lift);
	p_camera->Zoom = 90.0f;
	return 1;
}

int Hides(const cObject* p_object)
{
	return p_object == s_head && Seated(gpCurrentCamera);
}
} // namespace Cockpit
