#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/FireWorks.h"

#include "Game Code/Effects/Dust Puffs.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Random.h"
#include "Engine/Sound/PC Sound Engine.h" // sInitSoundEffect
#include "Engine/Physics/Rigid Physics.h"

#include <math.h>

// match-only GUARD-PAD (rules D35, D37): 5 unused class-static declarations move 2 of 2 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04;
};

// Compiler-generated: the maths.h 2 pi initialiser (0x4742b0/0x4742c0, TWOPI at 0x5723d0), the
// initialiser of the factory below (0x4742d0/0x4742e0) and the atexit destructors of the
// function-local statics of cFireWork::Initialise (0x474c80 - 0x474d10, empty). The statics carry the
// original names (SFXFile1-5, SFXLaunch..): their .bss order is a hash walk over the names (rule D17).

// UNSURE-NAME: the phase of a spark in cParticle::m_userInts[1] (this effect's meaning of the user slot): trail and
// ring sparks brighten to white, fade to black, then die or (crackling rockets, ring sparks only) flash once.
enum eFireWorkSpark { tSparkOff = 0, tSparkBrighten = 1, tSparkFade = 2, tSparkFlash = 3 };

// The unit's own constants (right after pi and the two vtables).

// 0x532efc (0.025f) is a pooled float literal shared with Waterfalls.cpp (rule X2); left unannotated.

// NECESSARY name (original unknown): its bare name enters the .bss hash walk and puts it between
// SFXLaunch and SFXSqueal, as in the original (rules D10/D17; tools/staticorder.py names; b213).
// GLOBAL: LEGORACERS2 0x572180
cRegisterFireWork RegisterFireWork = cRegisterFireWork("cFireWork");

// GLOBAL: LEGORACERS2 0x5475d0
cObjectFactory* pRegisterFireWork = &RegisterFireWork;

// FUNCTION: LEGORACERS2 0x474330
cFireWork::cFireWork()
{
}

// FUNCTION: LEGORACERS2 0x474350
void cFireWork::Initialise()
{
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	String24 launchName("Launch");
	String24 squealName("Squeal");
	String24 explode1Name("Explode1");
	String24 explode2Name("Explode2");
	String24 crackleName("Crackle");
	static sFileName SFXFile1("Game Data\\sounds\\Firework\\launch01.vag");
	static sFileName SFXFile2("Game Data\\sounds\\Firework\\squeal01.vag");
	static sFileName SFXFile3("Game Data\\sounds\\Firework\\bang04.vag");
	static sFileName SFXFile4("Game Data\\sounds\\Firework\\bang03.vag");
	static sFileName SFXFile5("Game Data\\sounds\\Firework\\bang02.vag");
	static sInitSoundEffect SFXLaunch(launchName, SFXFile1, String24("NON C OBJECT"));
	static sInitSoundEffect SFXSqueal(squealName, SFXFile2, String24("NON C OBJECT"));
	static sInitSoundEffect SFXExplode1(explode1Name, SFXFile3, String24("NON C OBJECT"));
	static sInitSoundEffect SFXExplode2(explode2Name, SFXFile4, String24("NON C OBJECT"));
	static sInitSoundEffect SFXCrackle(crackleName, SFXFile5, String24("NON C OBJECT"));

	sm->SfxAddSound(&SFXLaunch, this, 0);
	sm->SfxAddSound(&SFXSqueal, this, 0);
	sm->SfxAddSound(&SFXExplode1, this, 0);
	sm->SfxAddSound(&SFXExplode2, this, 0);
	sm->SfxAddSound(&SFXCrackle, this, 0);

	m_pSFXLaunch = sm->SfxGetSound((cObject*) this, &launchName);
	m_pSFXLaunch->SetVol(1.0f, 1.0f);
	m_pSFXLaunch->SetPitch(1.0f);
	m_pSFXLaunch->SetFlags(0x80);
	m_pSFXLaunch->SetDirection(1.0f, 0.0f, 0.0f);

	m_pSFXSqueal = sm->SfxGetSound((cObject*) this, &squealName);
	m_pSFXSqueal->SetVol(1.0f, 1.0f);
	m_pSFXSqueal->SetPitch(1.0f);
	m_pSFXSqueal->SetFlags(0x80);
	m_pSFXSqueal->SetDirection(1.0f, 0.0f, 0.0f);

	m_pSFXExplode1 = sm->SfxGetSound((cObject*) this, &explode1Name);
	m_pSFXExplode1->SetVol(1.0f, 1.0f);
	m_pSFXExplode1->SetPitch(1.0f);
	m_pSFXExplode1->SetFlags(0x80);
	m_pSFXExplode1->SetDirection(1.0f, 0.0f, 0.0f);

	m_pSFXExplode2 = sm->SfxGetSound((cObject*) this, &explode2Name);
	m_pSFXExplode2->SetVol(1.0f, 1.0f);
	m_pSFXExplode2->SetPitch(1.0f);
	m_pSFXExplode2->SetFlags(0x80);
	m_pSFXExplode2->SetDirection(1.0f, 0.0f, 0.0f);

	m_pSFXCrackle = sm->SfxGetSound((cObject*) this, &crackleName);
	m_pSFXCrackle->SetVol(1.0f, 1.0f);
	m_pSFXCrackle->SetPitch(1.0f);
	m_pSFXCrackle->SetFlags(0x80);
	m_pSFXCrackle->SetDirection(1.0f, 0.0f, 0.0f);

	m_Texture = gpRenderer->LoadTexture("game data\\common\\textures\\Firework_ember.tga", tMapTypeBase, -1, 1, 1);
	cTextureRect tex(m_Texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
	Tex = tex;
	Vector zero;
	zero.x = 0.0f;
	zero.y = 0.0f;
	zero.z = 0.0f;
	Pos = zero;
	for (int i = 0; i < 256; i++) {
		Particles[i] = 0;
	}

	State = tFireworkIdle;
}

// FUNCTION: LEGORACERS2 0x474d20
void cFireWork::Shutdown()
{
	cParticle** slot = Particles;
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pSFXCrackle);
	sm->SfxRemoveSound(m_pSFXExplode2);
	sm->SfxRemoveSound(m_pSFXExplode1);
	sm->SfxRemoveSound(m_pSFXSqueal);
	sm->SfxRemoveSound(m_pSFXLaunch);
	for (int i = 0x100; i != 0; i--) {
		gParticleManager.FreeParticle(*slot);
		*slot = 0;
		slot++;
	}

	cRenderer::Instance()->UnloadTexture(m_Texture, 1);
}

// Spawns one spark of the rocket's trail from the ring of 256 particles.
// FUNCTION: LEGORACERS2 0x474db0
void cFireWork::SetNextTrailParticle(Vector p_pos)
{
	cParticle* node = Particles[Next];
	Next++;
	cRandomInt* rnd = &cRandom::GetRandomWrapper()->m_Int1;
	rnd->m_Seed = rnd->m_Seed * rnd->m_Mul + rnd->m_Add;
	unsigned int green = rnd->m_Seed & 0x7f;
	if (Next >= 0x100) {
		Next = 0;
	}

	cBGRA colour;
	colour.Blue = 0x34;
	colour.Green = (unsigned char) green;
	colour.Red = 0xfc;
	colour.Alpha = 0xff;
	if (node) {
		node->Colour = colour;
		node->UserFloats[0] = cMobilePhysics::DeltaTime;
		node->m_userInts[3] = 0;
		node->GetPosition() = p_pos;
		node->m_userInts[1] = tSparkBrighten;
		node->UserFloats[2] = 0.15f;
		node->GetVelocity() = Vector(0.0f, 0.0f, 0.0f);
	}
}

// FUNCTION: LEGORACERS2 0x474e70
int cFireWork::Update()
{
	int i;
	if (!Particles[0]) {
		return 0;
	}

	// w is the sparks' velocity in the last loop. The trail's step is a separate local that shares its slot.
	Vector w;
	Vector vel;
	float velX = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next() - 1.0f) * 0.3f - 0.15f;
	float velZ = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next() - 1.0f) * 0.3f - 0.15f;
	vel.x = velX;
	vel.y = 0.0f;
	vel.z = velZ;

	switch (State) {
	case tFireworkWaiting:
		if (Delay > 0.0f) {
			Delay -= cMobilePhysics::DeltaTime;
			return 0;
		}

		{
		cBGRA c; // the colour of this rocket, copied out per case (88.5 vs 86.3 with argument temporaries)
		cRandomInt* colourStream = &cRandom::GetRandomWrapper()->m_Int1;
		switch (colourStream->FUN_inline_Next() & 3) {
		case 0:
			c = cBGRA(0xc0, 0xc0, 0xc0, 0xff);
			Colour = c;
			break;
		case 1:
			c = cBGRA(0xc0, 0xc0, 0x40, 0xff);
			Colour = c;
			break;
		case 2:
			c = cBGRA(0x40, 0xc0, 0x40, 0xff);
			Colour = c;
			break;
		case 3:
			c = cBGRA(0xc0, 0x40, 0x40, 0xff);
			Colour = c;
			break;
		}
		}

		m_pSFXLaunch->StartSound();
		m_pSFXSqueal->StartSound();
		RocketPos = Pos;
		RocketVel = vel;
		State++;
		// fall through
	case tFireworkRising:
	case tFireworkRising2:
		if (State == tFireworkRising) {
			if (RocketVel.y < 1.545f) {
				RocketVel.y += 0.045f;
			}
			else {
				State = tFireworkRising2;
			}
		}

		if (RocketVel.y < 0.0f) {
			State++;
		}
		else {
			break;
		}
		// fall through
	case tFireworkExploding: {
		int burst = 0;
		switch (Stage) {
		case tFireWorkBurst:
			m_pSFXExplode1->StartSound();
			Crackle = 0;
			Stage = tFireWorkFragments;
			burst = 1;
			break;
		case tFireWorkFragments:
			m_pSFXExplode1->StartSound();
			m_pSFXExplode2->StartSound();
			Stage = tFireWorkBanger;
			gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateHotFragments(RocketPos, 4.0f, 12.0f, 0x200, Colour, 3.0f);
			State = tFireworkWaiting;
			break;
		case tFireWorkBanger:
			m_pSFXExplode2->StartSound();
			Crackle = 1;
			Stage = tFireWorkBurst;
			burst = 1;
			break;
		}

		if (burst) {
			float step2 = (g_pi + g_pi) * 0.0625f;
			float step1 = (g_pi * 0.0625f);
			cBGRA colour = Colour; // PS2: copied once, before the ring loop
			cParticle** slot = Particles;
			for (i = 0; i < 16; i++) {
				float angle1 = i * step1;
				float s1 = F32(sinf(angle1)); // PORT: rounded, as in the original
				cRandom* skip = cRandom::GetRandomWrapper();
				skip->m_Int1.FUN_inline_Next();
				for (int j = 0; j < 32; j++) {
					if (((j ^ i) & 1) == 0) {
						cRandqfloat* stream = &cRandom::GetRandomWrapper()->m_Float1;
						float r = stream->FUN_inline_Next();
						float angle2 = j * step2;
						Vector dir;
						dir.x = sinf(angle2) * s1;
						dir.y = -cosf(angle1);
						dir.z = -(cosf(angle2) * s1);
						dir.Normalise();
						(*slot)->SetColour(colour); // PS2 SetColour (by-value copy, then the store)
						(*slot)->Position = RocketPos;
						(*slot)->Velocity = dir;
						(*slot)->UserFloats[0] = (r - 1.0f) * 2.0f;
						(*slot)->m_userInts[1] = tSparkBrighten;
						(*slot)->UserFloats[2] = 0.5f;
						(*slot)->m_userInts[3] = 1;
						slot++;
					}
				}
			}

			State++;
		}
	}
		// fall through
	case tFireworkSettling: {
		cParticle** scan = Particles;
		i = 0;
		while (i < 0x100 && (*scan)->m_userInts[1] == tSparkOff) {
			i++;
			scan++;
		}

		if (i == 0x100) {
			State = tFireworkWaiting;
		}
	}
	}

	if (State != tFireworkIdle && State < tFireworkExploding) {
		RocketVel.y -= 0.025f;
		Vector* rp = &RocketPos;
		Vector trailStep = *rp;
		*rp += RocketVel;
		Vector v = *rp;
		cRandom* rnd = cRandom::GetRandomWrapper();
		float size = rnd->GetNonCriticalRandFloat();
		size = size * 0.3f;
		size = size + 0.2f;
		gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(v, cBGRA(0x80, 0x80, 0x80, 0x80), 0.1f, size);

		trailStep -= *rp;
		float length = sqrtf(trailStep.DotXYZ(trailStep)); // PORT: grouped as the original
		trailStep.Normalise();
		float travelled = 0.0f;
		if (0.0f < length) {
			float step = length / 4.0f;
			do {
				float jitterX = cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.3f);
				float jitterZ = cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.3f);
				SetNextTrailParticle(v);
				v.x += jitterX - 0.15f;
				v.z += jitterZ - 0.15f;
				v += trailStep;
				travelled += step;
			} while (travelled < length);
		}

		m_pSFXLaunch->SetPosition(RocketPos.x, RocketPos.y, RocketPos.z);
		m_pSFXSqueal->SetPosition(RocketPos.x, RocketPos.y, RocketPos.z);
		m_pSFXExplode1->SetPosition(Pos.x, Pos.y, Pos.z);
		m_pSFXExplode2->SetPosition(Pos.x, Pos.y, Pos.z);
		m_pSFXCrackle->SetPosition(Pos.x, Pos.y, Pos.z);
		m_pSFXLaunch->SetVelocity(RocketVel.x, RocketVel.y, RocketVel.z);
		m_pSFXSqueal->SetVelocity(RocketVel.x, RocketVel.y, RocketVel.z);
		m_pSFXExplode1->SetVelocity(0.0f, 0.0f, 0.0f);
		m_pSFXExplode2->SetVelocity(0.0f, 0.0f, 0.0f);
		m_pSFXCrackle->SetVelocity(0.0f, 0.0f, 0.0f);
	}

	cParticle** slot = Particles;
	for (i = 0; i < 0x100; i++, slot++) {
		cParticle* p = *slot;
		if (!p || p->m_userInts[1] == tSparkOff) {
			continue;
		}

		int red = p->Colour.Red;
		int green = p->Colour.Green;
		int blue = p->Colour.Blue;
		Vector v = p->GetPosition();
		w = p->GetVelocity();
		v += w;
		int count;
		switch (p->m_userInts[1]) {
		case tSparkBrighten:
			count = 0;
			if (p->m_userInts[3] == 0) {
				green += 0x10;
			}
			else {
				red += 4;
				green += 4;
				blue += 4;
			}

			if (p->UserFloats[2] < 0.3f) {
				p->UserFloats[2] += 0.04f;
			}

			if (red < 0xff) {
				count = 1;
			}
			else {
				red = 0xff;
			}

			if (green < 0xff) {
				count++;
			}
			else {
				green = 0xff;
			}

			if (blue < 0xff) {
				count++;
			}
			else {
				blue = 0xff;
			}

			if ((unsigned int) count < 3) {
				p->m_userInts[1] = tSparkFade;
			}
			break;
		case tSparkFade:
			count = 0;
			if (p->m_userInts[3] == 0) {
				red -= 0x10;
				green -= 0x10;
				blue -= 0x10;
			}
			else {
				red -= 2;
				green -= 2;
				blue -= 2;
			}

			if (p->UserFloats[2] > 0.0f) {
				p->UserFloats[2] -= 0.001f;
			}

			if (red > 0) {
				count = 1;
			}
			else {
				red = 0;
			}

			if (green > 0) {
				count++;
			}
			else {
				green = 0;
			}

			if (blue > 0) {
				count++;
			}
			else {
				blue = 0;
			}

			if (count == 0) {
				p->UserFloats[0] -= cMobilePhysics::DeltaTime;
				if (p->UserFloats[0] < 0.0f) {
					if (Crackle != 0 && p->m_userInts[3] == 1 && (cRandom::GetRandomWrapper()->m_Int1.FUN_inline_Next() & 3) == 0) {
						green = 0xfa;
						blue = 0xfa;
						red = 0xfa;
						p->UserFloats[2] = 2.0f;
						p->m_userInts[1]++; // tSparkFade -> tSparkFlash
						if (i & 1) {
							m_pSFXCrackle->StartSound();
						}

						gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(p->GetPosition(), cBGRA(0x40, 0x40, 0x40, 0x40), 1.0f, 1.0f);
					}
					else {
						p->m_userInts[1] = tSparkOff;
					}
					p->UserFloats[0] = 0.0f;
				}
			}
			break;
		case tSparkFlash:
			p->UserFloats[2] -= 0.2f;
			red -= 0x19;
			green -= 0x19;
			blue -= 0x19;
			if (p->UserFloats[2] <= 0.0f) {
				p->m_userInts[1] = tSparkOff;
			}
			break;
		}

		if (p->m_userInts[3] == 0) {
			w.y -= 0.0005f;
		}
		else {
			w *= 0.975f;
			w.y -= 0.005f;
		}

		p->FUN_inline_SetSize(p->UserFloats[2], p->UserFloats[2]);
		p->GetPosition() = v;
		p->GetVelocity() = w;
		cBGRA& col = p->Colour; // UNSURE-REF (PS2 0x3495b8)
		col.Red = (unsigned char) red;
		col.Green = (unsigned char) green;
		col.Blue = (unsigned char) blue;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4758d0
void cFireWork::Render()
{
	if (Particles[0]) {
		int h = cRenderer::Instance()->GetZOrder(&Pos);
		cRenderer::Instance()->Caches[0]->Add(tEffectRenderer, 0, this, h);
	}
}

// FUNCTION: LEGORACERS2 0x475900
void cFireWork::RenderDirectly(void* p_a)
{
	cParticle** slot = Particles;
	cRenderer::Instance()->SetRenderPipeline(tParticleRendering);
	int i;
	for (i = 0; i < 0x100; i++, slot++) {
		if (*slot && (*slot)->m_userInts[1] != tSparkOff) {
			cParticle* first = *slot;
			cRenderer::Instance()->SetupParticleRendering(first->Texture.Page, first->Transparency, first->FUN_inline_GetXSize(), first->FUN_inline_GetMaxSize());
			for (; i < 0x100; i++, slot++) {
				if (*slot && (*slot)->m_userInts[1] != tSparkOff) {
					cRenderer::Instance()->RenderParticle(**slot);
				}
			}
			break;
		}
	}

	cRenderer::Instance()->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x4759a0
void cFireWork::GetParticles(const Vector& p_pos)
{
	State = tFireworkIdle;
	Pos = p_pos;
	Stage = tFireWorkBurst;
	Next = 0;
	Crackle = 0;
	if (!Particles[0]) {
		cParticle** slot = Particles;
		for (int i = 0x100; i != 0; i--) {
			cParticle* node = gParticleManager.GetParticle();
			*slot = node;
			if (node) {
				node->UserFloats[0] = 0.0f;
				node->m_userInts[1] = tSparkOff;
				node->UserFloats[2] = 0.0f;
				node->m_userInts[3] = 0;
				node->m_userInts[4] = 0;
				node->Transparency = tSaturativeColour;
				node->MaxSize = 1.0f;
				node->Texture = Tex;
			}

			slot++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x475a50
cFireWorkManager::cFireWorkManager()
{
	for (int i = 0; i < 4; i++) {
		m_FireWorkSubManagers[i] = new cFireWork;
	}
}

// FUNCTION: LEGORACERS2 0x475a90
cFireWorkManager::~cFireWorkManager()
{
	for (int i = 3; i >= 0; i--) {
		delete m_FireWorkSubManagers[i];
	}
}

// FUNCTION: LEGORACERS2 0x475ab0
void cFireWorkManager::Initialise()
{
	cFireWork** p = m_FireWorkSubManagers;
	m_Enabled = 0;
	for (int i = 0; i < 4; i++, p++) {
		(*p)->Initialise();
	}
}

// FUNCTION: LEGORACERS2 0x475ad0
void cFireWorkManager::Shutdown()
{
	for (int i = 0; i < 4; i++) {
		m_FireWorkSubManagers[i]->Shutdown();
	}
}

// FUNCTION: LEGORACERS2 0x475af0
int cFireWorkManager::Update()
{
	if (m_Enabled == 0) {
		return 1;
	}

	for (int i = 0; i < 4; i++) {
		m_FireWorkSubManagers[i]->Update();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x475b20
void cFireWorkManager::Render()
{
	if (m_Enabled != 0) {
		for (int i = 0; i < 4; i++) {
			m_FireWorkSubManagers[i]->Render();
		}
	}
}

// FUNCTION: LEGORACERS2 0x475b40
void cFireWorkManager::MakeFireWork(Vector* p_pos, float p_delay)
{
	cFireWork** p = m_FireWorkSubManagers;
	for (int i = 0; i < 4; i++, p++) {
		if ((*p)->State == tFireworkIdle) {
			(*p)->Delay = p_delay;
			(*p)->GetParticles(*p_pos);
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x475b80
void cFireWorkManager::SwitchFireWorks(int p_enable)
{
	cFireWork** p = m_FireWorkSubManagers;
	m_Enabled = p_enable;
	for (int i = 0; i < 4; i++, p++) {
		(*p)->State = p_enable != 0;
	}
}
