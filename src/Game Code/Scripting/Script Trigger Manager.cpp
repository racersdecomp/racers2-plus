#include "Engine/Core/Speed Conversion.h"
#include "gfx/Vr.h" // PLUS
#include "Game Code/Scripting/Script Trigger Manager.h"
#include "Engine/Sound/PC Sound Engine.h"

#include <math.h>
#include "Engine/Render/Overlay.h"
#include "Engine/Render/Particles.h"
#include "Engine/Render/Renderer.h"

// Static initialisers: 0x47e140 (2 pi, maths.h), 0x47e160 (FF_SOUND_INIT), 0x47e290 (init).


// GLOBAL: LEGORACERS2 0x548620
const char* FF_SOUND_FILE = "game data\\sounds\\common\\looped\\fastfwrd.vag";

// GLOBAL: LEGORACERS2 0x548624
const char* TALK_TEXTURE = "game data\\common\\textures\\speech bubble.ifl";

// GLOBAL: LEGORACERS2 0x572bf0
sInitSoundEffect FF_SOUND_INIT = sInitSoundEffect("FFSND", FF_SOUND_FILE, "noname");

// GLOBAL: LEGORACERS2 0x572bb8
static sInitCObject init = sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));

// GLOBAL: LEGORACERS2 0x572d08
cTriggerManager* cTriggerManager::m_pInstance;

// FUNCTION: LEGORACERS2 0x47e2f0
cTriggerManager::cTriggerManager() : cObject(tGeneral, &init, 0), m_Active(0), m_Time(0), m_Phase(0)
{
}

// SYNTHETIC: LEGORACERS2 0x47e330
// cTriggerManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x47e350
cTriggerManager::~cTriggerManager()
{
}

// FUNCTION: LEGORACERS2 0x47e360
cTriggerManager* cTriggerManager::Instance()
{
	if (cTriggerManager::m_pInstance == 0) {
		cTriggerManager::m_pInstance = new cTriggerManager();
		cTriggerManager::m_pInstance->InitialiseObject();
	}

	return cTriggerManager::m_pInstance;
}

// FUNCTION: LEGORACERS2 0x47e3b0
void cTriggerManager::Delete()
{
	if (cTriggerManager::m_pInstance != 0) {
		cTriggerManager::m_pInstance->ShutDownObject();
		if (cTriggerManager::m_pInstance != 0) {
			delete cTriggerManager::m_pInstance;
		}

		cTriggerManager::m_pInstance = 0;
	}
}

// FUNCTION: LEGORACERS2 0x47e3e0
void cTriggerManager::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		int i;
		sOverlayProps desc;
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0x20);
		desc.OverlayFlags = 0;
		desc.Transparency = tAdditiveAlpha;
		desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] = sPoint(1.0f, 0.1f);
		desc.Texture.Uv[0] = cTextureUV(0.0f, 1.0f);
		desc.Texture.Uv[1] = cTextureUV(1.0f, 0.0f);
		desc.Texture.Page = -1;

		for (i = 0; i < 3; i++) {
			cOverlay* s = gOverlayManager.GetOverlay(desc);
			s->SetVisibility(0);
			s->SetLayer(0);
			m_Sprites[i] = s;
		}

		cSoundInterface* sound = (cSoundInterface*) cSoundInterface::GetSoundSystem(1);
		FF_SOUND_INIT.m_Positional = 0;
		FF_SOUND_INIT.m_Looped = 1;
		sound->SfxAddSound(&FF_SOUND_INIT, this, 0);
		m_pVoice = sound->SfxGetSound(this, &String24("FFSND"));
		m_pVoice->SetVol(0.25f, 0.25f);

		m_pNode = gParticleManager.GetParticle();
		m_pNode->Colour = cBGRA(0xffffffff);
		m_pNode->Colour.Alpha = 0xff;
		cTextureRect tex;
		m_pNode->Angle = 0;
		m_pNode->SetSize(1.0f, 1.0f);
		tex.Uv[0].Set(0.0f, 1.0f);
		tex.Uv[1].Set(1.0f, 0.0f);
		m_pNode->Transparency = tNotTransparent;
		tex.Page = gpRenderer->LoadTexture(TALK_TEXTURE, tMapTypeBase, -1, 1, 1);
		m_Texture = tex.Page;
		m_pNode->Texture = tex;
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x47e620
void cTriggerManager::ShutDownObject()
{
	cObject::ShutDownObject();
	cOverlay** sprite = m_Sprites;
	for (int i = 3; i != 0; i--) {
		(*sprite)->Free();
		sprite++;
	}

	cSoundInterface* sound = (cSoundInterface*) cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveAllFromObj(this);
	gpRenderer->UnloadTexture(m_Texture, 1);
	gParticleManager.FreeParticle(m_pNode);
}

// FUNCTION: LEGORACERS2 0x47e680
int cTriggerManager::UpdateObject(float p_dt)
{
	if (m_Active != 0) {
		m_Time = p_dt + m_Time;
		float phase = AbsBits(sinf(m_Time * g_pi * 0.25f) * 0.05f) + m_Phase;
		m_Phase = phase;
		if (phase < 0.0f) {
			m_Phase = phase + 1.0f;
		} else if (phase > 1.0f) {
			m_Phase = phase - 1.0f;
		}

		float t = m_Phase;
		cOverlay** sprite = m_Sprites;
		for (int i = 3; i != 0; i--) {
			sPoint pos;
			pos.m_X = 0.0f;
			*(int*) &pos.m_Y = *(int*) &t;
			(*sprite)->SetPosition(pos);
			if (Vr::Wanted()) {
				Vr::Place(&(*sprite)->Desc, Vr::c_overView); // PLUS: VR: down all that is seen
			}
			t += 0.33333334f;
			if (t > 1.0f) {
				t -= 1.0f;
			}

			sprite++;
		}

		return 1;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x47e770
void cTriggerManager::SetFFEffectEnabled(int p_active)
{
	m_Active = p_active;
	cOverlay** sprite = m_Sprites;
	for (int i = 3; i != 0; i--) {
		(*sprite)->SetVisibility(p_active);
		sprite++;
	}

	if (p_active != 0) {
		m_pVoice->StartSound();
	} else {
		m_pVoice->StopSound();
	}
}

// FUNCTION: LEGORACERS2 0x47e7c0
void cTriggerManager::SetFFSoundPitch(float p_pitch)
{
	m_pVoice->SetPitch(p_pitch);
}
