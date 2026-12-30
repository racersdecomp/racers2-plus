#include "Engine/Core/Speed Conversion.h"
#include "gfx/Vr.h" // PLUS
#include "Game Code/Effects/Screen Fades.h"

#include "Engine/Core/maths.h"
#include "Engine/Render/Overlay.h"

// Unit 0x478bc0 - 0x478f10. 0x478bc0 / 0x478bd0 is the 2 pi initialiser pair; 0x478be0 is a
// 5-byte jmp to 0x478d00.

// GLOBAL: LEGORACERS2 0x533014
const float c_fadeDefaultTime = 0.75f;

// PS2 cEffectScreenFades::Initialise; the same body as cCarLockData::LockAll, so the link shares it.
// FUNCTION: LEGORACERS2 0x40b340 FOLDED
void cEffectScreenFades::Initialise()
{
	m_State = tScreenFadeOff;
}

// The out-of-line copy (a jmp) the SecondaryFX manager calls: release the fade sprite. Was a stub,
// so the standalone exe never released it.
// FUNCTION: LEGORACERS2 0x478be0
void cEffectScreenFades::Shutdown()
{
	ReturnOverlay();
}

// FUNCTION: LEGORACERS2 0x478bf0
void cEffectScreenFades::GetOverlay()
{
	if (!m_pOverlay) {
		sOverlayProps desc;
		desc.Colour = cBGRA(0, 0, 0, 0xff);
		desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] = sPoint(1.0f, 1.0f);
		desc.Texture.Page = -1;
		desc.Texture.Uv[0].U = 0.0f;
		desc.Texture.Uv[0].V = 1.0f;
		desc.Texture.Uv[1].U = 1.0f;
		desc.Texture.Uv[1].V = 0.0f;
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Layer = 10;
		m_pOverlay = gOverlayManager.GetOverlay(desc);
		m_pOverlay->SetVisibility(0);
	}
}

// FUNCTION: LEGORACERS2 0x478d00
void cEffectScreenFades::ReturnOverlay()
{
	if (m_pOverlay) {
		m_pOverlay->Free();
		m_pOverlay = 0;
	}
}

// FUNCTION: LEGORACERS2 0x478d20
void cEffectScreenFades::Update(float p_dt)
{
	float step = p_dt * m_Speed;
	if (Vr::Wanted() && m_pOverlay) {
		Vr::Place(&m_pOverlay->Desc, -1.0f); // PLUS: VR: over all that is seen, not the menu panel
	}

	switch (m_State) {
	case tScreenFadeIn:
		m_Timer = step + m_Timer;
		if (m_Timer > m_MaxTime) {
			m_State = tScreenFadeOff;
			m_pOverlay->SetVisibility(0);
			return;
		}
		m_pOverlay->SetAlpha(-1 - (unsigned char) (int) (m_Timer * m_invMaxTime * 255.0f));
		return;

	case tScreenFadeOut:
		m_Timer = step + m_Timer;
		if (m_Timer > m_MaxTime) {
			m_State = tScreenFadeOff;
			m_pOverlay->SetAlpha(0xff);
			return;
		}
		m_pOverlay->SetAlpha((int) (m_Timer * m_invMaxTime * 255.0f));
	}
}

// FUNCTION: LEGORACERS2 0x478dd0
void cEffectScreenFades::ScreenFade(int p_mode, float p_time)
{
	switch (p_mode) {
	case tScreenFadeOff:
		ReturnOverlay();
		m_State = tScreenFadeOff;
		return;
	case tScreenFadeBlack:
		GetOverlay();
		m_pOverlay->SetVisibility(1);
		m_pOverlay->SetAlpha(0xff);
		m_State = tScreenFadeOff;
		return;
	case tScreenFadeIn:
		GetOverlay();
		m_pOverlay->SetVisibility(1);
		m_pOverlay->SetAlpha(0xff);
		m_State = tScreenFadeIn;
		m_Timer = 0.0f;
		if (p_time == 0.0f) {
			m_MaxTime = c_fadeDefaultTime;
		} else {
			m_MaxTime = p_time;
		}
		m_invMaxTime = 1.0f / m_MaxTime;
		return;
	case tScreenFadeOut:
		GetOverlay();
		m_pOverlay->SetVisibility(1);
		m_pOverlay->SetAlpha(0);
		m_State = tScreenFadeOut;
		m_Timer = 0.0f;
		if (p_time == 0.0f) {
			m_MaxTime = c_fadeDefaultTime;
		} else {
			m_MaxTime = p_time;
		}
		m_invMaxTime = 1.0f / m_MaxTime;
		return;
	}
}
