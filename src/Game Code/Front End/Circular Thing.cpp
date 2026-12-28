#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Front End/Circular Thing.h"

#include "Game Code/Front End/Menu.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Effects/Sprite Description.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Game Control/Plus Settings.h"

#include <math.h>


// Compilation unit 0x4120c0 - 0x4131b0. 0x4120c0 / 0x4120d0 is the maths.h initialiser of this
// unit's TWOPI (0x55e638); the other dynamic initialisers below each build one of the layout
// constants of the ring (a pair of floats as an sPoint, or one float).


// 0x52fa20 is this unit's pi (maths.h), 0x52fa24 and 0x52fa28 are Speed Conversion.h's 2.2374146 and 3.6.
// GLOBAL: LEGORACERS2 0x52fa2c
const float c_iconFadeDuration = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa30
const float c_circularThingScale = 1.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa34
const float c_circularThingNudgeY = 0.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa38
const float c_ringRadius = 0.35f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa3c
const float c_ringDepthScale = 0.6896551f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa40
const float c_frontIconGrow = 1.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa44
const float c_backIconShrink = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa48
const float c_pulseHalfPeriod = 0.3f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa4c
const float c_pulseScale = 1.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52fa50
const float c_circularThingBaseY = 0.554f; // UNSURE-NAME
// 0x52fa54 - 0x52fa6c: pooled literals of the initialisers below (each function's in reverse first use,
// rule D14; not variables: a named const operand is loaded first, the original loads c_circularThingScale first).

// Layout of the ring on the screen (screen fractions). The names are guesses.
// 0x4120e0 / 0x4120f0: the centre of the ring.
// GLOBAL: LEGORACERS2 0x55e610
const sPoint CircularThingPos(0.425f, c_circularThingBaseY + c_circularThingNudgeY);

// 0x412110 / 0x412120: size of the centre icon.
// GLOBAL: LEGORACERS2 0x55e618
const sPoint CircularThingSize(c_circularThingScale * 0.684f, c_circularThingScale * 0.703f);

// 0x412150 / 0x412160: size of an icon.
// GLOBAL: LEGORACERS2 0x55e648
const sPoint CircularThingIconSize(c_circularThingScale * 0.125f, c_circularThingScale * 0.167f);

// 0x412190 / 0x4121a0: offset of the ring.
// GLOBAL: LEGORACERS2 0x55e630
const sPoint CircularThingCentreOffset(0.0205f, -0.0169f);

// 0x4121c0 / 0x4121d0: x axis of the ring.
// GLOBAL: LEGORACERS2 0x55e628
const sPoint CircularThingXAxis(c_circularThingScale * 0.6428f, c_circularThingScale * 0.766f);

// 0x4121c0 / 0x412210: y axis of the ring.
// GLOBAL: LEGORACERS2 0x55e640
const sPoint CircularThingYAxis(c_circularThingScale * 0.766f, c_circularThingScale * -0.6428f);

// 0x412240 / 0x412250: angle of the first icon.
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x55e63c
float CircularThingAngleOffset = g_pi * 0.5f;

// 0x412270 / 0x412280: how fast the ring turns.
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x55e650
float CircularThingTurnVelocity = g_pi * 1.5f;

// 0x4122a0 / 0x4122b0: offset of the shadows.
// GLOBAL: LEGORACERS2 0x55e620
const sPoint CircularThingShadowOffsetMult(0.015f, 0.04f);

// FUNCTION: LEGORACERS2 0x4122d0
cCircularThing::cCircularThing()
{
	int i;
	for (i = 0; i < 7; i++) {
		m_pOverlays[i] = 0;
		m_pShadowOverlays[i] = 0;
	}
	for (i = 0; i < 6; i++) {
		m_pFadeOverlays[i] = 0;
		m_pFadeShadowOverlays[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x412300
void cCircularThing::Initialise()
{
	m_TexturesLoaded = 0;
	m_Active = 0;
	m_NumIconsActive = 0;
	m_PrevNumIconsActive = 0;
	m_CurrAngle = 0;
	m_TargetAngle = 0;
	m_CurrMenuType = tMenuTypeInvalid;
	m_PulsingIcon = -1;
	m_PulseTimer = 0;
	m_FadeActive = 0;
	for (int i = 0; i < 6; i++) {
		m_IconAngles[i] = -1.0f;
	}
}

// FUNCTION: LEGORACERS2 0x412360
void cCircularThing::ShutDown()
{
	ReturnOverlays(1, 1, 1);
	if (m_TexturesLoaded) {
		gTheGameManager.pOverlayTextureManager->RemoveSecondaryCircularThingTextures();
		m_TexturesLoaded = 0;
	}
}

// FUNCTION: LEGORACERS2 0x412390
void cCircularThing::Begin()
{
	if (!m_TexturesLoaded) {
		m_TexturesLoaded = 1;
		gTheGameManager.pOverlayTextureManager->LoadSecondaryCircularThingTextures();
	}
}

// FUNCTION: LEGORACERS2 0x4123b0
void cCircularThing::End()
{
	ReturnOverlays(1, 1, 1);
	if (m_TexturesLoaded) {
		m_TexturesLoaded = 0;
		gTheGameManager.pOverlayTextureManager->RemoveSecondaryCircularThingTextures();
	}
}

/// Creates the sprites of the icons that have an angle. p_fade 0: the main set (and the centre icon
// and its shadow); 1: the fading copy.
// FUNCTION: LEGORACERS2 0x4123e0
void cCircularThing::GrabOverlays(int p_fade)
{
	cOverlayTextureManager* entries = gTheGameManager.pOverlayTextureManager;
	sOverlayProps desc;
	desc.Transparency = tAdditiveAlphaOptimised;
	desc.OverlayFlags = tOverlayFlagCentred;

	int created = 0;
	for (int i = 0; i < 6; i++) {
		if (m_IconAngles[i] >= 0.0f) {
			if (p_fade) {
				m_pFadeOverlays[i] = gOverlayManager.GetOverlay(desc);
				m_pFadeOverlays[i]->SetLayer(4);
				m_pFadeOverlays[i]->SetSize(CircularThingIconSize);
				m_pFadeShadowOverlays[i] = gOverlayManager.GetOverlay(desc);
				m_pFadeShadowOverlays[i]->SetLayer(3);
				m_pFadeShadowOverlays[i]->SetSize(CircularThingIconSize);
				m_pFadeShadowOverlays[i]->SetColour(cBGRA(0, 0, 0, 0x80));
			}
			else {
				m_pOverlays[i] = gOverlayManager.GetOverlay(desc);
				m_pOverlays[i]->SetLayer(4);
				m_pOverlays[i]->SetSize(CircularThingIconSize);
				m_pShadowOverlays[i] = gOverlayManager.GetOverlay(desc);
				m_pShadowOverlays[i]->SetLayer(3);
				m_pShadowOverlays[i]->SetSize(CircularThingIconSize);
				m_pShadowOverlays[i]->SetColour(cBGRA(0, 0, 0, 0x80));
			}
			created++;
		}
	}

	if (p_fade == 0 && created > 0) {
		desc.Transparency = tAdditiveAlpha;
		if (m_pOverlays[6] == 0) {
			m_pOverlays[6] = gOverlayManager.GetOverlay(desc);
			m_pOverlays[6]->SetLayer(2);
			m_pOverlays[6]->SetPosition(CircularThingPos);
			m_pOverlays[6]->SetSize(CircularThingSize);
			m_pOverlays[6]->SetTextureRect(*entries->GetTextureRect(249));
		}
		if (m_pShadowOverlays[6] == 0) {
			m_pShadowOverlays[6] = gOverlayManager.GetOverlay(desc);
			m_pShadowOverlays[6]->SetLayer(1);
			sPoint pos = CircularThingPos;
			sPoint offset = CircularThingSize;
			offset.m_X *= CircularThingShadowOffsetMult.m_X;
			offset.m_Y *= CircularThingShadowOffsetMult.m_Y;
			pos += offset;
			m_pShadowOverlays[6]->SetPosition(pos);
			m_pShadowOverlays[6]->SetSize(CircularThingSize);
			m_pShadowOverlays[6]->SetColour(cBGRA(0, 0, 0, 0x80));
			m_pShadowOverlays[6]->SetTextureRect(*entries->GetTextureRect(249));
		}
	}
}

// Frees the sprites: p_centre the centre icon and its shadow, p_main the main set, p_fade the
// fading set.
// FUNCTION: LEGORACERS2 0x4126e0
void cCircularThing::ReturnOverlays(int p_centre, int p_main, int p_fade)
{
	if (p_centre) {
		if (m_pShadowOverlays[6]) {
			m_pShadowOverlays[6]->Free();
			m_pShadowOverlays[6] = 0;
		}
		if (m_pOverlays[6]) {
			m_pOverlays[6]->Free();
			m_pOverlays[6] = 0;
		}
	}
	for (int i = 5; i >= 0; i--) {
		if (p_fade) {
			if (m_pFadeShadowOverlays[i]) {
				m_pFadeShadowOverlays[i]->Free();
				m_pFadeShadowOverlays[i] = 0;
			}
			if (m_pFadeOverlays[i]) {
				m_pFadeOverlays[i]->Free();
				m_pFadeOverlays[i] = 0;
			}
		}
		if (p_main) {
			if (m_pShadowOverlays[i]) {
				m_pShadowOverlays[i]->Free();
				m_pShadowOverlays[i] = 0;
			}
			if (m_pOverlays[i]) {
				m_pOverlays[i]->Free();
				m_pOverlays[i] = 0;
			}
		}
	}
}


/// FUNCTION: LEGORACERS2 0x412770
void cCircularThing::Update(float p_time)
{
	if (m_Active && m_TexturesLoaded) {
		cMenuManager* frontEnd = gTheGameManager.pMenuManager;
		eMenuType selection = frontEnd->NextMenuType;
		int entry = frontEnd->MenuDepth;
		int idx;
		if (entry == 0) {
			idx = -1;
		}
		else {
			idx = frontEnd->Selected(entry);
		}

		if (selection != m_CurrMenuType) {
			m_FadeActive = 1;
			m_FadeTimer = c_iconFadeDuration;
			SetUpFadeIcons(m_CurrMenuType);
			m_PrevNumIconsActive = m_NumIconsActive;
			m_NumIconsActive = SetUpIconsForMenu(selection);
			// PORT: the original reads [-1], the bits of the pointer before the array: about 0 at a low address, but the loop
			// below that catches up with it by 2 pi at a time would never end at a high one
			m_CurrAngle = idx >= 0 ? m_IconAngles[idx] : 0.0f;
			m_PulseTimer = 0;
			m_CurrMenuType = selection;
		}

		unsigned char alpha = 0;
		if (m_FadeActive) {
			m_FadeTimer = m_FadeTimer - p_time;
			if (m_FadeTimer <= 0.0f) {
				m_FadeActive = 0;
				int show = 0;
				if (m_NumIconsActive == 0) {
					show = 1;
				}
				ReturnOverlays(show, 0, 1);
			}
			int fade = FloatToInt(1.0f / c_iconFadeDuration * m_FadeTimer * 255.0f);
			alpha = (unsigned char) fade;
			for (int i = 0; i < 6; i++) {
				if (m_pFadeOverlays[i]) {
					m_pFadeOverlays[i]->SetAlpha((unsigned char) fade);
				}
				if (m_pFadeShadowOverlays[i]) {
					m_pFadeShadowOverlays[i]->SetAlpha((unsigned char) (alpha >> 1));
				}
			}
			if (m_PrevNumIconsActive > 0 && m_NumIconsActive == 0) {
				if (m_pOverlays[6]) {
					m_pOverlays[6]->SetAlpha((unsigned char) fade);
				}
				if (m_pShadowOverlays[6]) {
					m_pShadowOverlays[6]->SetAlpha((unsigned char) (alpha >> 1));
				}
			}
		}

		if (m_NumIconsActive) {
			if (idx >= 0 && idx <= 5) {
				int k = idx;
				float v = m_IconAngles[idx];
				while (v < 0.0f) {
					k++;
					if (k > 5) {
						k = 0;
					}
					if (k == idx) {
						break;
					}
					v = m_IconAngles[k];
				}
				idx = k;
				if (m_IconAngles[k] >= 0.0f) {
					m_TargetAngle = m_IconAngles[k];
				}
			}

			float diff = m_TargetAngle - m_CurrAngle;
			float away = AbsBits(diff);
			if (away > g_pi) {
				away = (g_pi + g_pi) - away;
			}

			int moving = away > 0.01f;
			if (moving) {
				float step = CircularThingTurnVelocity * p_time;
				if (away < AbsBits(step)) {
					m_CurrAngle = m_TargetAngle;
				}
				else {
					float target = m_TargetAngle;
					if (target < m_CurrAngle) {
						do {
							target = (g_pi + g_pi) + target;
						} while (target < m_CurrAngle);
					}
					float dir;
					if (target - m_CurrAngle < g_pi) {
						dir = 1.0f;
					}
					else {
						dir = -1.0f;
					}
					float angle = dir * step + m_CurrAngle;
					m_CurrAngle = angle;
					if (angle < 0.0f) {
						m_CurrAngle = (g_pi + g_pi) + angle;
					}
					if ((g_pi + g_pi) < m_CurrAngle) {
						m_CurrAngle = m_CurrAngle - (g_pi + g_pi);
					}
				}
			}

			m_PulseTimer = m_PulseTimer - p_time;
			if (m_PulseTimer <= 0.0f) {
				if (moving) {
					m_PulsingIcon = -1;
					m_PulseTimer = 0;
				}
				else {
					m_PulsingIcon = idx;
					m_PulseTimer = c_pulseHalfPeriod + c_pulseHalfPeriod;
				}
			}

			for (int i = 0; i < 6; i++) {
				if (m_IconAngles[i] >= 0.0f) {
					sPoint pos;
					float scale;
					CalcIconPos(m_CurrAngle - m_IconAngles[i], pos, scale);
					m_pOverlays[i]->SetPosition(pos);
					if (i == m_PulsingIcon) {
						float t;
						if (m_PulseTimer > c_pulseHalfPeriod) {
							t = (c_pulseHalfPeriod + c_pulseHalfPeriod) - m_PulseTimer;
						}
						else {
							t = m_PulseTimer;
						}
						scale = (((c_pulseScale - 1.0f) / c_pulseHalfPeriod) * t + 1.0f) * scale;
					}
					sPoint size = CircularThingIconSize;
					size *= scale;
					m_pOverlays[i]->SetSize(size);
					unsigned char a;
					if (m_FadeActive) {
						a = (unsigned char) (255 - alpha);
					}
					else {
						a = 255;
					}
					m_pOverlays[i]->SetAlpha(a);
					sPoint off = size;
					float my = CircularThingShadowOffsetMult.m_Y;
					off.m_X *= CircularThingShadowOffsetMult.m_X;
					off.m_Y *= my;
					pos += off;
					m_pShadowOverlays[i]->SetPosition(pos);
					m_pShadowOverlays[i]->SetSize(size);
					m_pShadowOverlays[i]->SetAlpha((unsigned char) (a >> 1));
				}
			}

			if (m_FadeActive && m_PrevNumIconsActive == 0) {
				unsigned char a = (unsigned char) (255 - alpha);
				m_pOverlays[6]->SetAlpha(a);
				m_pShadowOverlays[6]->SetAlpha((unsigned char) (a >> 1));
				return;
			}
			m_pOverlays[6]->SetAlpha(0xff);
			m_pShadowOverlays[6]->SetAlpha(0x80);
		}
	}
}

// Position and scale of the icon at p_angle on the ring.
// FUNCTION: LEGORACERS2 0x412ca0
void cCircularThing::CalcIconPos(float p_angle, sPoint& p_pos, float& p_scale)
{
	float twoPi = g_pi + g_pi;
	if (p_angle < 0.0f) {
		do {
			p_angle = p_angle + twoPi;
		} while (p_angle < 0.0f);
	}
	if (p_angle > twoPi) {
		do {
			p_angle = p_angle - twoPi;
		} while (p_angle > twoPi);
	}
	float angle = p_angle;
	angle += CircularThingAngleOffset;
	float s1 = F32(sinf(angle - g_pi * 0.5f)); // PORT: rounded, as in the original
	float ns = -(sinf(angle) * c_ringDepthScale);
	p_pos.m_X = (CircularThingXAxis.m_X * s1 + CircularThingYAxis.m_X * ns) * c_ringRadius;
	p_pos.m_Y = (CircularThingXAxis.m_Y * s1 + CircularThingYAxis.m_Y * ns) * c_ringRadius;
	p_pos.m_X = CircularThingPos.m_X + p_pos.m_X;
	p_pos.m_Y = CircularThingPos.m_Y + p_pos.m_Y;
	p_pos.m_X = CircularThingCentreOffset.m_X + p_pos.m_X;
	p_pos.m_Y = CircularThingCentreOffset.m_Y + p_pos.m_Y;
	ExtFloat s3 = sinf(g_pi * 0.5f + p_angle); // PORT: not rounded, as in the original
	float k;
	if (s3 > 0.0f) {
		k = c_frontIconGrow;
	}
	else {
		k = c_backIconShrink;
	}
	p_scale = k * s3 + 1.0f;
}

// Copies the sprites of the main set into the fading set (position, size and picture), so that
// the old icons can be faded out while the new ones appear.
// FUNCTION: LEGORACERS2 0x412dd0
void cCircularThing::SetUpFadeIcons(eMenuType p_old)
{
	if (p_old != tMenuTypeInvalid) {
		GrabOverlays(1);
		for (int i = 0; i < 6; i++) {
			if (m_IconAngles[i] >= 0.0f) {
				sPoint size;
				m_pOverlays[i]->GetSize(size);
				m_pFadeOverlays[i]->SetSize(size);
				sPoint pos = m_pOverlays[i]->GetPosition();
				sPoint half = size;
				half *= 0.5f;
				pos += half;
				m_pFadeOverlays[i]->SetPosition(pos);
				m_pFadeOverlays[i]->SetTextureRect(m_pOverlays[i]->Desc.Texture);
				m_pFadeShadowOverlays[i]->SetSize(size);
				sPoint offset = size;
				offset.m_X *= CircularThingShadowOffsetMult.m_X;
				offset.m_Y *= CircularThingShadowOffsetMult.m_Y;
				pos += offset;
				m_pFadeShadowOverlays[i]->SetPosition(pos);
				m_pFadeShadowOverlays[i]->SetTextureRect(m_pOverlays[i]->Desc.Texture);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x412f20
void cCircularThing::SwitchOnOff(int p_enable)
{
	m_Active = p_enable;
	if (p_enable == 0) {
		ReturnOverlays(1, 1, 1);
		m_FadeActive = 0;
		m_CurrMenuType = tMenuTypeInvalid;
		m_NumIconsActive = 0;
		m_PrevNumIconsActive = 0;
	}
}

// Builds the main set for a mode (the frontend's selection) and returns the number of icons it
// shows. The icons are spread evenly over the ring, an icon id of -1 leaves a gap that is skipped.
// FUNCTION: LEGORACERS2 0x412f70
int cCircularThing::SetUpIconsForMenu(eMenuType p_mode)
{
	int count = 0;
	int ids[6];
	int i;
	for (i = 0; i < 6; i++) {
		ids[i] = -1;
	}

	switch (p_mode) {
	case tMenuMainMenu:
		ids[0] = 0xfa;
		ids[1] = 0xfb;
		ids[2] = 0xfc;
		ids[3] = 0xfd;
		ids[4] = 0xfe;
		ids[5] = 0x10b;
		count = 6;
		break;
	case tMenuOnePlayer:
		count = 6;
		ids[0] = 0xff;
		ids[1] = 0x100;
		ids[2] = PlusSettings::Original() ? 0x101 : 0x105; // PLUS: TOUR
		ids[3] = 0x102;
		ids[4] = 0x103;
		ids[5] = 0x10b;
		break;
	default:
		break;
	case tMenuPlusTour: // PLUS: a split screen's tour and its length; for one player, time attack and best times
		if (gpRaceData->GameType == tGameTypeSplitScreen) {
			count = 4;
			ids[0] = 0x100;
			ids[1] = 0x105;
			ids[2] = 0x100;
		}
		else {
			count = 3;
			ids[0] = 0x102;
			ids[1] = 0x101;
		}
		ids[5] = 0x10b;
		break;
	case tMenuSplitScreen:
	case tMenuHost:
		count = 4;
		ids[0] = 0x100;
		ids[1] = 0x105;
		ids[2] = 0x104;
		ids[5] = 0x10b;
		break;
	case tMenuChooseWorld:
		count = 6;
		ids[0] = 0x106;
		ids[3] = 0x107;
		ids[1] = 0x108;
		ids[2] = 0x109;
		ids[4] = 0x10a;
		ids[5] = 0x10b;
		if (gTheGameManager.pMenuManager->GetParentMenuType() == tMenuPlusLobby && PlusSpecial::Kinds()) {
			ids[5] = 0xff; // PLUS: the row is the special vehicles: the adventure's racer
		}
		break;
	}

	int gaps = 0;
	for (i = 0; i < 6; i++) {
		if (ids[i] == -1) {
			gaps++;
			m_IconAngles[i] = -1.0f;
		}
		else {
			m_IconAngles[i] = ((g_pi + g_pi) / (float) count) * (float) (i - gaps);
		}
	}

	ReturnOverlays(0, 1, 0);
	GrabOverlays(0);
	cOverlayTextureManager* entries = gTheGameManager.pOverlayTextureManager;
	for (i = 0; i < 6; i++) {
		if (m_IconAngles[i] != -1.0f) {
			if (m_pOverlays[i]) {
				m_pOverlays[i]->SetTextureRect(*entries->GetTextureRect(ids[i]));
			}
			if (m_pShadowOverlays[i]) {
				m_pShadowOverlays[i]->SetTextureRect(*entries->GetTextureRect(ids[i]));
			}
			if (m_pOverlays[i]) {
				sPoint centre(0.5f, 0.5f);
				m_pOverlays[i]->SetPosition(centre);
				sPoint size(0.2f, 0.2f);
				m_pOverlays[i]->SetSize(size);
			}
		}
	}
	return count;
}
