#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Explosion Effects.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Core/maths.h"

#include "Engine/Core/Timer bars.h"
#include "Engine/Core/Random.h"

#include <math.h>
#include "Engine/Objects/Object Flags.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Collision/scInterface.h"


// Own-unit constants.

// Compiler-generated: the maths.h 2 pi initialiser pair (0x471160 thunk, 0x471170).

// FUNCTION: LEGORACERS2 0x471180
void cExplosionFireball::Initialise()
{
	m_pNode = 0;
}

// FUNCTION: LEGORACERS2 0x471190
void cExplosionFireball::Reinitialise()
{
	gParticleManager.FreeParticle(m_pNode);
	m_pNode = 0;
}

// FUNCTION: LEGORACERS2 0x4711b0
int cExplosionFireball::Update()
{
	cTextureRect tex;
	tex.Page = 0;
	cParticle* node = m_pNode;
	if (node == 0) {
		return 0;
	}

	m_Age++;
	if (m_Age == m_Life) {
		gParticleManager.FreeParticle(node);
		m_pNode = 0;
		return 0;
	}

	m_Phase += m_Step;
	if (m_Phase >= m_Limit) {
		m_Phase -= m_Limit;
	}

	tex.Page = m_Tex;
	tex.Uv[0].U = (float) ((m_Phase >> 16) & 3) * 0.25f;
	tex.Uv[0].V = 1.0f - (float) (m_Phase >> 18) * 0.25f;
	tex.Uv[1].U = tex.Uv[0].U + 0.25f;
	tex.Uv[1].V = tex.Uv[0].V - 0.25f;
	node->Texture = tex;
	return 1;
}

// FUNCTION: LEGORACERS2 0x471280
void cExplosionFireball::Render()
{
	if (m_pNode != 0) {
		int key = gpRenderer->GetZOrder(&m_Pos);
		gpRenderer->Caches[0]->Add(tParticle, 0, m_pNode, key);
	}
}

// Out of line in the original: the slot points at the extern body shared with cExplosionHotFragments (D39).
// FUNCTION: LEGORACERS2 0x4718c0 FOLDED
void cExplosionFireball::Shutdown()
{
	Reinitialise();
}

// FUNCTION: LEGORACERS2 0x4712c0
void cExplosionFireball::Initiate(const Vector& p_pos, float p_speed, int p_frames, int p_tex)
{
	m_Age = 0;
	m_Pos = p_pos;
	int life = FloatToInt(((p_speed * (float) p_frames) * (1.0f / 1000.0f)) * (int) cAtomPhysics::PhysicsFPS); // PORT: times the reciprocal, as VC6 compiled the division
	m_Phase = 0;
	m_Life = life;
	int step;
	if (p_speed > 0.0f) {
		step = FloatToInt((cAtomPhysics::PhysicsDeltaMS / p_speed) * 65536.0f);
	} else {
		step = 0;
	}

	m_Step = step;
	m_Limit = p_frames << 16;
	m_Tex = p_tex;
	m_pNode = gParticleManager.GetParticle();
	if (m_pNode != 0) {
		m_pNode->FUN_inline_SetSize(5.0f, 5.0f);
		m_pNode->MaxSize = 2.0f;
		// PS2: the chained assignment stores alpha first (then blue, green, red), and the colour reaches the
		// particle through the by-value setter (PS2 copies col into the argument temporary first).
		cBGRA col;
		col.Red = col.Green = col.Blue = col.Alpha = FloatToInt(255.0f);
		m_pNode->SetColour(col);
		// UNSURE-FORM: node is read before tex is declared. The empty loop of tex's uv array constructor splits the
		// block there, so the pointer is a value of its own in the position copy.
		cParticle* node = m_pNode;
		cTextureRect tex;
		node->GetPosition() = m_Pos;
		tex = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
		m_pNode->Texture = tex;
		m_pNode->Transparency = tSaturativeColour;
		m_pNode->GetVelocity() = Vector(0.0f, 0.0f, 0.0f);
		m_pNode->ZBias = -0.005f;
		Update();
	}
}

// FUNCTION: LEGORACERS2 0x471450
void cExplosionHotFragments::Initialise()
{
	cParticle** node = m_Nodes;
	for (int i = 0; i < m_Count; i++, node++) {
		*node = 0;
	}

	m_Count = 0;
}

// FUNCTION: LEGORACERS2 0x471480
void cExplosionHotFragments::Reinitialise()
{
	cParticle** node = m_Nodes;
	for (int i = 0; i < m_Count; i++, node++) {
		gParticleManager.FreeParticle(*node);
		*node = 0;
	}

	m_Count = 0;
}


// FUNCTION: LEGORACERS2 0x4714d0
int cExplosionHotFragments::Update()
{
	m_Time = m_Time + 1.0f;
	if (m_Time >= m_Duration) {
		cParticle** freeNode = m_Nodes;
		for (int j = 0; j < m_Count; j++, freeNode++) {
			gParticleManager.FreeParticle(*freeNode);
			*freeNode = 0;
		}

		m_Count = 0;
		return 0;
	}

	cParticle** node = m_Nodes;
	for (int i = 0; i < m_Count; i++, node++) {
		(*node)->Position += (*node)->GetVelocity();
		(*node)->Velocity *= 0.99f;
		(*node)->Velocity -= Vector(0.0f, 0.0005f, 0.0f);
	}

	m_Phase = m_PhaseStep + m_Phase;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4715d0
void cExplosionHotFragments::Render()
{
	if (m_Count > 0) {
		const Vector& pos = m_Pos; // UNSURE-REF: reference local reproduces original order; author intent unverified
		Vector delta = pos;
		cParticle* node = m_Nodes[0];
		delta -= node->GetPosition();
		float size = __max(node->FUN_inline_GetXSize(), node->YSize);
		if (!gpCurrentCamera->TransCullingPlanes.IsSphereInside(&pos, delta.GetLength() + size)) {
			return;
		}

		int key = gpRenderer->GetZOrder(&m_Pos);
		gpRenderer->Caches[0]->Add(tEffectRenderer, 0, this, key);
	}
}

// FUNCTION: LEGORACERS2 0x4716e0
void cExplosionHotFragments::RenderDirectly(void* p_a)
{
	cBGRA colours[16];
	float half = m_Duration * 0.25f;
	float phase = m_Phase;
	float pulse;
	float glow;
	float scale;
	float fade;
	if (half > m_Time) {
		pulse = m_Time / half;
		scale = 1.0f;
		fade = 1.0f - pulse;
	}
	else {
		float holdEnd = m_Duration * 0.65f;
		if (holdEnd > m_Time) {
			scale = 0.0f; // PORT: unset in the original; it only multiplies fade, which is 0 here
			fade = 0.0f;
			pulse = 1.0f;
		}
		else {
			scale = 0.0f;
			fade = (m_Time - holdEnd) / (m_Duration * 0.35f);
			pulse = 1.0f - fade;
		}
	}

	glow = fade * scale;
	for (int i = 0; i < 16; i++) {
		ExtFloat wave = sinf(phase); // PORT: not rounded, as in the original
		colours[i] = m_Color;
		float level = ((((0.5f * wave) + 0.5f) * pulse) + glow) * 255.0f;
		unsigned int scale8 = FloatToInt(level);
		if (scale8 & 0x80000000) {
			scale8 = 0;
		}
		else if (scale8 > 0xff) {
			scale8 = 0xff;
		}

		colours[i].Red = (unsigned char) (colours[i].Red * scale8 >> 8);
		colours[i].Green = (unsigned char) (colours[i].Green * scale8 >> 8);
		colours[i].Blue = (unsigned char) (colours[i].Blue * scale8 >> 8);
		colours[i].Alpha = (unsigned char) (colours[i].Alpha * scale8 >> 8);
		phase = (g_pi + g_pi) * 0.0625f + phase;
	}

	gpRenderer->SetRenderPipeline(tParticleRendering);
	cParticle** node = m_Nodes;
	gpRenderer->SetupParticleRendering((*node)->Texture.Page, (*node)->Transparency, (*node)->FUN_inline_GetXSize(), (*node)->FUN_inline_GetMaxSize());
	for (int idx = 0; idx < m_Count; idx++) {
		cBGRA colour = colours[idx & 0xf];
		m_Nodes[idx]->Colour = colour;
		gpRenderer->RenderParticle(*m_Nodes[idx]);
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x4718c0 FOLDED
void cExplosionHotFragments::Shutdown()
{
	Reinitialise();
}

// FUNCTION: LEGORACERS2 0x4718d0
void cExplosionHotFragments::Initiate(const Vector& p_pos, float p_a, float p_b, int p_tex, int p_d, cBGRA p_colour, float p_f)
{
	float speed = p_a * 0.2f;
	p_f = p_f * 0.25f;
	m_Pos = p_pos;
	m_Duration = p_b;
	m_Color = p_colour;
	m_Color.Alpha = 0xff;
	m_Time = 0.0f;
	m_Phase = 0.0f;
	m_PhaseStep = (g_pi * 4.0f) * cAtomPhysics::PhysicsDeltaTime;
	int detail = gpRenderer->GetDetailLevel();
	if (detail < 8) {
		p_d = FloatToInt((1.0f - (float) (8 - detail) * 0.09f) * (float) p_d);
	}

	if (p_d > 1000) {
		p_d = 1000;
	}

	cParticle** node;
	int i;
	for (i = 0, node = m_Nodes; i < p_d; i++, node++) {
		*node = gParticleManager.GetParticle();
		if (*node == 0) {
			break;
		}

		// PORT: drawn y, x, z, as in the original (0x4719be: the generator for z is fetched before the other two draws)
		float velY = gRandom()->FUN_inline_Scaled(speed);
		float velX = gRandom()->FUN_inline_Scaled(speed);
		float velZ = gRandom()->FUN_inline_Scaled(speed);
		Vector vel(velX, velY, velZ);
		(*node)->FUN_inline_SetSize(p_f, p_f);
		(*node)->MaxSize = 0.05f;
		(*node)->GetPosition() = m_Pos;
		(*node)->Texture = cTextureRect(p_tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
		(*node)->Transparency = tSaturativeColour;
		// DOUBLE-PAREN: the layers on both draws place the scheduler window cut (5 entries).
		float t1 = (gRandom()->m_Float1.GetScaledRand((TWO_PI)));
		float t2 = (gRandom()->m_Float1.GetScaledRand((TWO_PI)));
		Vector dir;
		float s2 = F32(sinf(t2)); // PORT: stored once, rounded, as in the original
		dir.x = sinf(t1) * s2 * p_a;
		dir.y = -cosf(t2) * p_a;
		dir.z = cosf(t1) * s2 * p_a;
		dir += vel;
		(*node)->GetVelocity() = dir;
	}

	m_Count = i;
	Update();
}


// FUNCTION: LEGORACERS2 0x471b80
void cExplosionBlastRing::Initialise()
{
	for (int i = 0; i < 24; i++) {
		sFxTrailQuad* quad = &m_Quads[i];
		quad->m_Tex = -1;
		quad->m_V[0].m_U = 0.0f;
		quad->m_V[1].m_U = 1.0f;
		quad->m_V[2].m_U = 0.0f;
		quad->m_V[3].m_U = 1.0f;
		quad->m_V[0].m_V = 0.0f;
		quad->m_V[1].m_V = 0.0f;
		quad->m_V[2].m_V = 1.0f;
		quad->m_V[3].m_V = 1.0f;
		quad->m_Blend = 4;
	}
}

// FUNCTION: LEGORACERS2 0x471bc0
int cExplosionBlastRing::Update()
{
	m_Radius = m_RadiusStep + m_Radius;
	m_Phase += m_Step;
	m_unk0xaa4 = m_unk0xaa8 + m_unk0xaa4;
	if (m_Phase >= m_Limit) {
		m_Phase -= m_Limit;
	}

	if (m_Radius >= m_maxRadius) {
		return 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x471c30
void cExplosionBlastRing::Render()
{
	Vector points[50];
	float angleStep = (g_pi + g_pi) * 0.041666668f;
	float total = m_Width + m_Radius;
	Vector* vertex = points;
	int tex = m_pTextures[m_Phase >> 16];
	float half = m_maxRadius * 0.5f;
	if (m_pFollow != 0) {
		m_Pos = *m_pFollow;
	}

	// 25 inner / outer point pairs round the ring. The offsets are added as whole vectors.
	float angle = 0.0f;
	for (int n = 25; n != 0; n--) {
		ExtFloat sinA = sinf(angle); // PORT: not rounded, as in the original
		*vertex = m_Pos;
		float cosA = F32(cosf(angle)); // PORT: rounded, as in the original
		*vertex += Vector(sinA * m_Radius, 0.0f, cosA * m_Radius);
		vertex++;
		*vertex = m_Pos;
		*vertex += Vector(sinA * total, 0.0f, cosA * total);
		vertex++;
		angle += (double) angleStep; // UNSURE-FORM: the step is added in double
	}

	float fade;
	if (m_Radius < half) {
		fade = 1.0f;
	}
	else {
		fade = 1.0f - (m_Radius - half) / half;
	}

	cBGRA col1(m_InnerColour);
	cBGRA col2(m_OuterColour);
	unsigned int scale8 = FloatToInt(fade * 255.0f);
	if ((scale8 & 0x80000000) != 0) {
		scale8 = 0;
	}
	else if (scale8 > 0xff) {
		scale8 = 0xff;
	}

	col1.Red = (unsigned char) (col1.Red * scale8 >> 8);
	col1.Green = (unsigned char) (col1.Green * scale8 >> 8);
	col1.Blue = (unsigned char) (col1.Blue * scale8 >> 8);
	col1.Alpha = (unsigned char) (col1.Alpha * scale8 >> 8);
	scale8 = FloatToInt(fade * 255.0f);
	if ((scale8 & 0x80000000) != 0) {
		scale8 = 0;
	}
	else if (scale8 > 0xff) {
		scale8 = 0xff;
	}

	col2.Red = (unsigned char) (col2.Red * scale8 >> 8);
	col2.Green = (unsigned char) (col2.Green * scale8 >> 8);
	col2.Blue = (unsigned char) (col2.Blue * scale8 >> 8);
	col2.Alpha = (unsigned char) (col2.Alpha * scale8 >> 8);
	sFxTrailQuad* quad = m_Quads;
	Vector* pair = points;
	for (int i = 24; i != 0; i--, pair += 2, quad++) {
		quad->m_V[0].m_Pos = pair[1];
		quad->m_V[1].m_Pos = pair[3];
		quad->m_V[2].m_Pos = pair[0];
		quad->m_V[3].m_Pos = pair[2];
		quad->m_Tex = tex;
		for (unsigned int j = 0; (int) j < 4; j++) {
			quad->m_V[j].m_Colour = (j & 2) ? col1 : col2;
		}

		int key = gpRenderer->GetZOrder(&quad->m_V[0].m_Pos);
		gpRenderer->Caches[0]->Add(tPolygon, 0, quad, key);
	}
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionBlastRing::Shutdown()
{
}

// The zero colour as a packed value: one by-value temporary per use (the orig builds it twice, in p_a's slot).
static inline unsigned int FxZeroColor()
{
	cRGBA c(0, 0, 0, 0);
	return *(unsigned int*) &c;
}

// FUNCTION: LEGORACERS2 0x471f40
void cExplosionBlastRing::Initiate(const Vector& p_pos, float p_a, float p_b, float p_c, float p_d, float p_e, int p_f, int* p_g,
							cBGRA p_col1, cBGRA p_col2, const Vector* p_follow)
{
	m_pFollow = (Vector*) p_follow;
	if (p_follow == 0) {
		p_follow = &p_pos;
	}

	m_Pos = *p_follow;
	m_unk0xaa4 = 0;
	m_maxRadius = p_a;
	m_Width = p_b;
	m_Phase = 0;
	m_RadiusStep = p_a / p_c;
	m_unk0xaa8 = p_d;
	m_Radius = p_b * 0.1f;
	int step;
	if (p_e > 0.0f) {
		step = FloatToInt((cAtomPhysics::PhysicsDeltaMS / p_e) * 65536.0f);
	} else {
		step = 0;
	}

	m_Step = step;
	m_Limit = p_f << 16;
	m_pTextures = p_g;
	cBGRA inner = p_col1;
	cBGRA outer = p_col2;
	if (inner.Packed() == FxZeroColor() && outer.Packed() == FxZeroColor()) {
		cRandqfloat* rf = &cRandom::GetRandomWrapper()->m_Float1;
		int n = FloatToInt((rf->FUN_inline_Next() - 1.0f) * 4.0f);
		switch (n) {
		case 0:
			m_InnerColour = 0xffff0000;
			m_OuterColour = 0xffffff00;
			break;
		case 1:
			m_InnerColour = 0xff00ff00;
			m_OuterColour = 0xffffff00;
			break;
		case 2:
			m_InnerColour = 0xff0000ff;
			m_OuterColour = 0xffff00ff;
			break;
		default:
			m_InnerColour = 0xff0000ff;
			m_OuterColour = 0xffffff00;
			break;
		}
	}
	else {
		m_InnerColour = inner.Packed();
		m_OuterColour = outer.Packed();
	}
	Update();
}
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionCampFire::Initialise() {}
// FUNCTION: LEGORACERS2 0x473140 FOLDED
int cExplosionCampFire::Update() { return 0; }
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionCampFire::Render() {}
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionCampFire::Shutdown() {}

// FUNCTION: LEGORACERS2 0x472110
void cExplosionSmokingDebris::Initialise()
{
	for (int i = 0; i < 110; i++) {
		m_Nodes[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x472120
void cExplosionSmokingDebris::Reinitialise()
{
	for (int i = 0; i < 110; i++) {
		gParticleManager.FreeParticle(m_Nodes[i]);
		m_Nodes[i] = 0;
	}

	cObjectControl* flags = &m_pHost->GetControl();
	flags->SetNeedsIniting(1);

	m_pHost->InitialiseObject();
	cBoulderObject* host = m_pHost;
	host->m_HasCollided = 0;
	host->m_Fade = 0;
	flags = &m_pHost->GetControl();
	flags->SetNoAutoDelete(1);
	ToggleDebrisObject(0);
}

// FUNCTION: LEGORACERS2 0x4721b0
int cExplosionSmokingDebris::Update()
{
	float a;
	float b;
	if (m_pHost->m_HasCollided == 0) {
		if (m_NewParticle != 0) {
			Vector pos = *m_pHost->GetPosition();
			a = pos.x - m_LastSpawnPos.x;
			b = pos.y - m_LastSpawnPos.y;
			float dz = pos.z - m_LastSpawnPos.z;
			if ((b * b + dz * dz) + a * a > 0.25f) { // PORT: grouped as the original
				GetNewParticle();
				m_LastSpawnPos = *m_pHost->FUN_inline_GetPos();
			}
		}
		else {
			m_Time = cAtomPhysics::PhysicsDeltaMS + m_Time;
			if (m_NextSpawnTime < m_Time) {
				do {
					GetNewParticle();
					m_NextSpawnTime = m_SpawnInterval + m_NextSpawnTime;
				} while (m_NextSpawnTime < m_Time);
			}
		}
	}

	a = m_Age + 1.0f;
	m_Age = a;
	if (a >= m_Life) {
		cParticle** freeNode = m_Nodes;
		for (int remaining = 110; remaining != 0; remaining--, freeNode++) {
			if (*freeNode != 0) {
				gParticleManager.FreeParticle(*freeNode);
				*freeNode = 0;
			}
		}

		ToggleDebrisObject(0);
		return 0;
	}

	b = m_Life - 60.0f;
	if (a > b) {
		m_pHost->m_Fade = (a - b) * (1.0f / 60.0f); // PORT: times the reciprocal, as VC6 compiled the division
	}

	cParticle** np = m_Nodes;
	for (int n = 110; n != 0; n--, np++) {
		cParticle* node = *np;
		if (node != 0) {
			node->m_userInts[0]++;
			int count = node->m_userInts[0];
			if (count >= 0x1e) {
				gParticleManager.FreeParticle(*np);
				*np = 0;
			}
			else {
				if (m_NewParticle == 0) {
					node->GetPosition() += node->GetVelocity();
					node->GetVelocity().y = node->GetVelocity().y - 0.001f;
				}
				else {
					node->m_userInts[2] = (node->m_userInts[3] + node->m_userInts[2]) & m_FrameMask;
				}

				int ramp;
				int life = node->m_userInts[0];
				if (life < 3) {
					ramp = (life * 0x5500) >> 8;
				}
				else if (life < 0xf) {
					ramp = 0x100;
				}
				else {
					ramp = 0x100 - (((life - 0xf) * 0x1100) >> 8);
				}

				cBGRA colour = m_Color;
				unsigned int level = (node->m_userInts[1] * ramp) >> 8;
				colour.Red = (unsigned char) (colour.Red * level >> 8);
				colour.Green = (unsigned char) (colour.Green * level >> 8);
				colour.Blue = (unsigned char) (colour.Blue * level >> 8);
				colour.Alpha = (unsigned char) (colour.Alpha * level >> 8);
				node->Colour = colour;
			}
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x472490
void cExplosionSmokingDebris::Render()
{
	int key = gpRenderer->GetZOrder(m_pHost->FUN_inline_GetPos());
	gpRenderer->Caches[0]->Add(tEffectRenderer, 0, this, key);
}

// FUNCTION: LEGORACERS2 0x4724d0
void cExplosionSmokingDebris::RenderDirectly(void* p_a)
{
	gpRenderer->SetRenderPipeline(tParticleRendering);
	int i = 0;
	cParticle** node = m_Nodes;
	while (i < 110) {
		if (*node != 0) {
			cParticle* first = *node;
			gpRenderer->SetupParticleRendering(m_Tex, first->Transparency, first->FUN_inline_GetXSize(), first->FUN_inline_GetMaxSize());
			break;
		}

		i++;
		node++;
	}

	if (m_NewParticle == 0) {
		if (i < 110) {
			int left = 110 - i;
			do {
				if (*node != 0) {
					gpRenderer->RenderParticle(**node);
				}

				node++;
				left--;
			} while (left != 0);
		}
	} else if (i < 110) {
		int left = 110 - i;
		do {
			if (*node != 0) {
				SetupParticleTexture(*node);
				gpRenderer->RenderParticle(**node);
			}

			node++;
			left--;
		} while (left != 0);
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x4725a0
void cExplosionSmokingDebris::Shutdown()
{
	for (int i = 0; i < 110; i++) {
		gParticleManager.FreeParticle(m_Nodes[i]);
		m_Nodes[i] = 0;
	}
}

// Launches a hosted object: the given velocity and a random spin of up to p_spin about each axis.
inline void LaunchDebris(cExplosionSmokingDebris* p_fx, const Vector& p_vel, float p_spin)
{
	p_fx->m_pHost->SetVelocity(p_vel);
	// PORT: z drawn first, as VC6 evaluates arguments (right to left)
	float z = FUN_inline_ScaledRandFloatCall(p_spin);
	float y = FUN_inline_ScaledRandFloatCall(p_spin);
	float x = FUN_inline_ScaledRandFloatCall(p_spin);
	p_fx->m_pHost->SetSpin(Vector(x, y, z));
}

// FUNCTION: LEGORACERS2 0x4725d0
void cExplosionSmokingDebris::Initiate(const Vector& p_pos, cModel* p_model, float p_b, int p_c, int p_tex, float p_d, float p_e)
{
	float scale = p_d * 0.2f;
	m_unk0x1d8 = 0;
	int rate;
	if (p_b > 0.0f) {
		rate = FloatToInt((cAtomPhysics::PhysicsDeltaMS / p_b) * 65536.0f);
	}
	else {
		rate = 0;
	}

	m_NewParticle = rate;
	m_FrameMask = (p_c << 16) - 1;
	m_Tex = p_tex;
	m_Age = 0.0f;
	m_NextSpawnTime = 0.0f;
	m_Time = 0.0f;
	if (rate != 0) {
		m_SpawnInterval = 50.0f;
		m_Color = cBGRA(0xffffffff);
		m_Life = (float) (int) cAtomPhysics::PhysicsFPS * 20.0f;
		m_pSound->StartSound();
	}
	else {
		m_SpawnInterval = 10.0f;
		m_Color = cBGRA(0xffff8000);
		m_Life = (float) (int) cAtomPhysics::PhysicsFPS * 10.0f;
	}

	float a = FUN_inline_ScaledRandFloatCall(g_pi + g_pi);
	float pitch = FUN_inline_ScaledRandFloatCall(p_e) + g_pi;
	// PORT: z drawn first, as VC6 evaluates arguments (right to left)
	float rndZ = FUN_inline_ScaledRandFloatCall(scale);
	float rndY = FUN_inline_ScaledRandFloatCall(scale);
	float rndX = FUN_inline_ScaledRandFloatCall(scale);
	Vector rnd(rndX, rndY, rndZ);
	// sinf(pitch) stays at extended precision; each component is rounded to a float before the
	// random offset is added (a float local for it changes the simulation by 1 ulp).
	Vector dir;
	dir.x = (float) (sinf(a) * sinf(pitch)) * p_d;
	dir.y = -(cosf(pitch) * p_d);
	dir.z = (float) (cosf(a) * sinf(pitch)) * p_d;
	dir.x = rnd.x + dir.x;
	dir.y = rnd.y + dir.y;
	dir.z = rnd.z + dir.z;
	LaunchDebris(this, dir, 10.0f);
	m_pHost->SetPosition(p_pos);
	m_pHost->pRenderObject->pModel = p_model;
	m_pHost->cObject::Radius = m_pHost->pRenderObject->pModel->GetRadius();
	ToggleDebrisObject(1);
	for (int i = 0; i < 110; i++) {
		m_Nodes[i] = 0;
	}

	m_LastSpawnPos = p_pos;
	Update();
}

// A random offset: x and y drawn by the caller, z drawn last from a generator fetched before both.
// UNSURE-NAME
static inline Vector RandomOffset(float p_x, float p_y, cRandom* p_rnd, float p_mul, float p_sub) // HELPER-FIT
{
	return Vector(p_x, p_y, p_rnd->m_Float1.FUN_inline_ScaledSub(p_mul, p_sub));
}

// FUNCTION: LEGORACERS2 0x472900
cParticle* cExplosionSmokingDebris::GetNewParticle()
{
	int i;
	for (i = 0; i < 110; i++) {
		if (m_Nodes[i] == 0) {
			break;
		}
	}

	if (i == 110) {
		return 0;
	}

	cParticle* node = gParticleManager.GetParticle();
	if (node == 0) {
		return 0;
	}

	m_Nodes[i] = node;
	Vector off;
	cRandom* rnd;
	if (m_NewParticle != 0) {
		// PORT: y drawn before x, as VC6 evaluates arguments (right to left)
		float offY = (rnd = cRandom::GetRandomWrapper())->m_Float1.rand() * 0.8f - 0.4f;
		float offX = (rnd = cRandom::GetRandomWrapper())->m_Float1.rand() * 0.8f - 0.4f;
		off = RandomOffset(offX, offY, cRandom::GetRandomWrapper(), 0.8f, 0.4f);
		node->XSize = 1.0f;
		node->YSize = 1.0f;
	}
	else {
		// PORT: y drawn before x, as VC6 evaluates arguments (right to left)
		float offY = (rnd = cRandom::GetRandomWrapper())->m_Float1.rand() * 0.6f - 0.3f;
		float offX = (rnd = cRandom::GetRandomWrapper())->m_Float1.rand() * 0.6f - 0.3f;
		off = RandomOffset(offX, offY, cRandom::GetRandomWrapper(), 0.6f, 0.3f);
		node->XSize = 0.25f;
		node->YSize = 0.25f;
	}

	off += *m_pHost->FUN_inline_GetPos();
	node->Colour = cBGRA(0, 0, 0, 0);
	node->GetPosition() = off;
	node->MaxSize = 0.5f;
	node->Transparency = tSaturativeColour;
	float random = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01();
	node->GetVelocity() = Vector(0.0f, -(random * 0.03f), 0.0f);
	node->m_userInts[0] = 0;
	float shade = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next();
	node->m_userInts[1] = FloatToInt((shade - 1.0f) * 127.0f + 128.0f);
	node->m_userInts[2] = 0;
	node->m_userInts[3] = m_NewParticle;
	SetupParticleTexture(node);
	return node;
}

// FUNCTION: LEGORACERS2 0x472b70
void cExplosionSmokingDebris::SetupParticleTexture(cParticle* p_node)
{
	cTextureRect tex;
	if (m_NewParticle != 0) {
		tex.Page = m_Tex;
		int packed = p_node->m_userInts[2];
		tex.Uv[0].U = (float) ((packed >> 16) & 3) * 0.25f;
		tex.Uv[0].V = 1.0f - (float) (packed >> 18) * 0.5f;
		tex.Uv[1].U = tex.Uv[0].U + 0.25f;
		tex.Uv[1].V = tex.Uv[0].V - 0.5f;
		p_node->Texture = tex;
		float age = (float) p_node->m_userInts[0] * (1.0f / 60.0f);
		float size = 1.5f - age;
		p_node->XSize = size;
		p_node->YSize = size;
	} else {
		cTextureUV uv0 = cTextureUV(0.0f, 1.0f);
		cTextureUV uv1 = cTextureUV(1.0f, 0.0f);
		tex.Page = m_Tex;
		tex.Uv[0] = uv0;
		tex.Uv[1] = uv1;
		p_node->Texture = tex;
	}
}

// FUNCTION: LEGORACERS2 0x472c80
void cExplosionSmokingDebris::ToggleDebrisObject(int p_on)
{
	cBoulderObject* host = m_pHost;
	cCollisionObject* id = host->GetCollisionObject();
	if (p_on == 1) {
		host->GetControl().SetRenderSleep(0);
		m_pHost->GetControl().SetUpdateSleep(0);
		m_pHost->GetControl().SetPhysicsSleep(0);

		cCollisionSystem::EnableCollisions(id);
		host = m_pHost;
		host->m_HasCollided = 0;
		host->m_Fade = 0;
		return;
	}

	host->GetControl().SetRenderSleep(1);
	m_pHost->GetControl().SetUpdateSleep(1);
	m_pHost->GetControl().SetPhysicsSleep(1);

	cCollisionSystem::DisableCollisions(id);
}

// FUNCTION: LEGORACERS2 0x472d60
void cBoulderObject::Render()
{
	if (IsVisible() == 1) {
		cRenderObject* inst = pRenderObject;
		float opacity = m_Fade;
		inst->Fade = opacity;
		cRenderObject* view = pRenderObject;
		float distance = view->Dist;
		float radius = view->pModel->Radius;
		view->ProjectedRadius = gpRenderer->GetProjectedSize(radius, distance);
		pRenderObject->Lights.LightMask = -1;
		if (m_Fade == 0.0f) {
			RenderDirectly(0);
		} else {
			int key = gpRenderer->GetZOrder(FUN_inline_GetPos());
			gpRenderer->Caches[0]->Add(tGenericObject, 0, this, key);
		}
	}
}

// FUNCTION: LEGORACERS2 0x472e20
void cBoulderObject::RenderDirectly(void* p_a)
{
	pRenderObject->pModel->RenderDirectly(*pRenderObject);
}

// FUNCTION: LEGORACERS2 0x472e30
void cExplosionScreenFlash::Initialise()
{
	sOverlayProps desc;
	desc.Colour = 0xffff8000;
	desc.OverlayFlags = 0;
	desc.OverlayCamera = tOverlayCameraWorldView;
	desc.Texture = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(1.0f, 1.0f);
	desc.Transparency = tSaturativeAlpha;
	m_pSprite = gOverlayManager.GetOverlay(desc);
	m_pSprite->SetVisibility(0);
}

// FUNCTION: LEGORACERS2 0x472f70
void cExplosionScreenFlash::Reinitialise()
{
	m_pSprite->SetVisibility(0);
}

// FUNCTION: LEGORACERS2 0x472f80
int cExplosionScreenFlash::Update()
{
	if (m_Alpha > 0.0f) {
		m_pSprite->SetAlpha((unsigned char) FloatToInt(m_Alpha * 255.0f));
		m_pSprite->SetVisibility(1);
		m_Alpha = m_Alpha - m_Fade;
		return 1;
	}

	m_pSprite->SetVisibility(0);
	return 0;
}

// FUNCTION: LEGORACERS2 0x472ff0
void cExplosionScreenFlash::Render()
{
	cCamera* camera = gpCurrentCamera;
	if (camera->bViewObjects != 0) {
		if (m_HasPos != 1) {
			return;
		}

		Vector* from = camera->GetPosition();
		Vector delta = *from;
		delta -= m_Pos;
		float length;
		if ((length = delta.GetLengthSquared()) > 0.01f) {
			length = sqrtf(length);
		} else {
			length = 0.0f;
		}

		float alpha = (1.0f - length / m_Range) * m_Alpha;
		if (alpha > 0.0f) {
			m_pSprite->SetAlpha((unsigned char) FloatToInt(alpha * 255.0f));
			m_pSprite->SetVisibility(1);
			return;
		}
	}

	m_pSprite->SetVisibility(0);
}

// FUNCTION: LEGORACERS2 0x4730d0
void cExplosionScreenFlash::Shutdown()
{
	m_pSprite->Free();
}

// FUNCTION: LEGORACERS2 0x4730e0
void cExplosionScreenFlash::Initiate(cBGRA p_color, float p_alpha, float p_fade, const Vector* p_pos, float p_range)
{
	m_pSprite->SetColour(p_color);
	m_Alpha = p_alpha;
	m_Fade = p_fade;
	m_Range = p_range;
	if (p_pos != 0) {
		m_Pos = *p_pos;
		m_HasPos = 1;
	} else {
		m_HasPos = 0;
	}
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionSparks::Initialise() {}
// FUNCTION: LEGORACERS2 0x473140 FOLDED
int cExplosionSparks::Update() { return 0; }
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionSparks::Render() {}
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cExplosionSparks::Shutdown() {}
