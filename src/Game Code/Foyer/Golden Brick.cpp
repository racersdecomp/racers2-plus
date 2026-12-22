#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Objects/GenMobile.h"

#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Foyer/Golden Brick.h"
#include "Engine/Render/Particles.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Random.h"

#include <math.h>
#include <string.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Collision/scPartitionerStatic.h"
// maths.h), 0x43b390/0x43b3a0, 0x43b3c0/0x43b3d0, 0x43b3f0/0x43b400, 0x43b420/0x43b430 and
// 0x43b450/0x43b460 (the float globals below), 0x43b480/0x43b490 (the factory).

// GLOBAL: LEGORACERS2 0x530ebc
const float c_brickFadeDuration = 0.2f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530ec0
const int cGoldenBrick::m_NumShards = 6;
// GLOBAL: LEGORACERS2 0x530ec4
const float cGoldenBrick::m_ShardRotSpeed = 40.0f;
// GLOBAL: LEGORACERS2 0x530ec8
const float cGoldenBrick::m_ShardRadius = 1.3f;
// GLOBAL: LEGORACERS2 0x530ecc
const float cGoldenBrick::m_ShardOffsetY = 1.5f;
// GLOBAL: LEGORACERS2 0x530ed0
const float cGoldenBrick::m_ShardBounceSize = 0.2f;
// GLOBAL: LEGORACERS2 0x530ed4
const float cGoldenBrick::m_ShardBounceDeltaAng = 4.0f;

// Fade speed of the brick (per second).
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x56cbf8
const float g_brickFadeScale = 1.0f / c_brickFadeDuration;
// Angle between the tilt of consecutive shards.
// GLOBAL: LEGORACERS2 0x56cc00
const float cGoldenBrick::m_ShardTiltAngle = (g_pi * 2.0f) * (1.0f / 12.0f);
// Speed of the bobbing of the shards (radians per second).
// GLOBAL: LEGORACERS2 0x56cbf0
const float cGoldenBrick::m_ShardBounceFreq = g_pi * 2.0f * 2.0;

// GLOBAL: LEGORACERS2 0x56cbd0
cRegisterGoldenBrick RegisterGoldenBrick = cRegisterGoldenBrick("cGoldenBrick");

// GLOBAL: LEGORACERS2 0x541e68
cObjectFactory* pRegisterGoldenBrick = &RegisterGoldenBrick;

// 0x43b860 (cTextureBlend::cTextureBlend) and 0x43b880 (the tail of cRenderObject's constructor) are out-of-line
// copies of inline constructors, shared with 18 other units; 0x43b8a0 is cRenderObject's scalar deleting
// destructor. They come out of the cRenderObject constructor expanded in InitialiseObject below.

// FUNCTION: LEGORACERS2 0x43b4e0
cGoldenBrick::cGoldenBrick(sInitGoldenBrick* p_desc)
	: cGeneralStatic(9, p_desc), m_State(tBrickStateIdle), m_Fade(0.0f), m_pInst(0), m_Angle(0.0f), m_Counter(0)
{
	for (int i = 0; i < 2; i++) {
		m_Shards[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x43b550
void cGoldenBrick::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		if (((cStoryManager*) gTheGameManager.pStoryManager)->RegisterGoldenBrick(this)) {
			StartFade(1);

			m_pInst = new cRenderObject(this, "");

			char name[] = "game data\\common\\models\\Pickups\\gbshard_01.MD2";
			for (int i = 0; i < 2; i++) {
				name[40] = (char) ((i + 1) / 10) + '0';
				name[41] = (char) ((i + 1) % 10) + '0';
				m_Shards[i] = cModel::Read(name, 0, 0, 0);
			}

			m_Rot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
			m_Counter = 0;
			CalculateRotationQuat(m_Spin, Vector(0.0f, 1.0f, 0.0f), (g_pi + g_pi) / m_NumShards);
			CalculateRotationQuat(m_Step, Vector(0.0f, -1.0f, 0.0f), (((cGoldenBrick::m_ShardRotSpeed * g_pi) + (cGoldenBrick::m_ShardRotSpeed * g_pi)) * (1.0f / 60.0f)) * cAtomPhysics::PhysicsDeltaTime); // PORT: times the reciprocal, as VC6 compiled the division
			CalculateRotationQuat(m_Tilt, Vector(1.0f, 0.0f, 0.0f), cGoldenBrick::m_ShardTiltAngle);
		}
		else {
			SwitchVisOnOff(0);
		}

		m_SpawnTimer = 0.0f;
		m_SpawnInterval = 20.0f;
		m_Head = 0;
		m_Count = 0x55;
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		m_ppNodes = (cParticle**) mm->GetMemory(m_Count * sizeof(cParticle*), /* PORT */ "Golden brick dust particles");
		int j;
		for (j = 0; j < m_Count; j++) {
			m_ppNodes[j] = 0;
		}

		m_Texture = cRenderer::Instance()->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", tMapTypeBase, -1, 1, 1);
	}

	cGeneralStatic::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x43b8c0
void cGoldenBrick::ShutDownObject()
{
	cGeneralStatic::ShutDownObject(); // folded with cGeneralMobile::ShutDownObject at 0x4bcef0
	cRenderer::Instance()->UnloadTexture(m_Texture, 1);

	int i;
	for (i = 0; i < m_Count; i++) {
		gParticleManager.FreeParticle(m_ppNodes[i]);
		m_ppNodes[i] = 0;
	}
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppNodes);

	for (i = 1; i >= 0; i--) {
		if (m_Shards[i]) {
			ModelTracker.DeleteModel(m_Shards[i]);
			m_Shards[i] = 0;
		}
	}

	if (m_pInst) {
		delete m_pInst;
		m_pInst = 0;
	}

	if (gTheGameManager.pStoryManager) {
		((cStoryManager*) gTheGameManager.pStoryManager)->UnregisterGoldenBrick(this);
	}
}

// FUNCTION: LEGORACERS2 0x43b980
int cGoldenBrick::UpdateObject(float p_time)
{
	SubFrame::TrackRotation(&m_Rot.V.x); // PLUS
	SubFrame::Track(&m_Angle, 1, 1.0f); // PLUS
	SubFrame::Track(&m_Fade, 1); // PLUS
	if (m_State) {
		m_Rot *= m_Step;
		m_Counter++;
		if (m_Counter >= 0x2000) {
			m_Rot.Normalise();
			m_Counter = 0;
		}

		m_Angle = cGoldenBrick::m_ShardBounceFreq * p_time + m_Angle;
		if (m_Angle > g_pi * 2.0f) {
			m_Angle -= g_pi * 2.0f;
		}

		m_SpawnTimer = cAtomPhysics::PhysicsDeltaMS + m_SpawnTimer;
		while (m_SpawnTimer > m_SpawnInterval) {
			m_SpawnTimer -= m_SpawnInterval;
			cParticle** slot = &m_ppNodes[m_Head];
			m_Head++;
			if (m_Head == m_Count) {
				m_Head = 0;
			}

			if (!*slot) {
				*slot = gParticleManager.GetParticle();
			}

			cParticle* node = *slot;
			if (node) {
				float phi = RAND_SCALED(TWO_PI);
				float theta = NonCriticalScaled(TWO_PI);
				float sinTheta = F32(sinf(theta)); // PORT: rounded, as in the original

				Vector offset;
				offset.x = (sinf(phi) * sinTheta) * 1.5f;
				offset.y = (cosf(theta) * -1.5f);
				offset.z = (cosf(phi) * sinTheta) * 1.5f;

				offset += *GetPosition();

				node->XSize = 0.25f;
				node->YSize = 0.25f;
				node->GetPosition() = offset;
				node->MaxSize = 0.5f;
				node->ColourStore = cBGRA(0xffffff00);
				node->Transparency = tSaturativeColour;
				node->Texture = cTextureRect(m_Texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
				node->m_userInts[0] = 0x800000;
				int life = FloatToInt(cAtomPhysics::Physics30FPSRatio * 50.0f);
				node->m_userInts[1] = node->m_userInts[0] / life;
			}
		}

		cParticle** p = m_ppNodes;
		for (int i = 0; i < m_Count; i++, p++) {
			cParticle* node = *p;
			if (node) {
				node->m_userInts[0] -= node->m_userInts[1];
			}
		}

		switch (m_State) { // LS9: sub/dec chain, case 3 body laid out first
		case tBrickStateFadingIn:
			m_Fade = g_brickFadeScale * p_time + m_Fade;
			if (m_Fade > 1.0f) {
				m_State = tBrickStateIdle;
				m_Fade = 1.0f;
				SwitchVisOnOff(0);
				return 0;
			}
			break;
		case tBrickStateFadingOut:
			m_Fade -= g_brickFadeScale * p_time;
			if (m_Fade < 0.0f) {
				m_State = tBrickStateCollected;
				m_Fade = 0.0f;
			}
			break;
		}
	}

	return 0;
}

// Random number in [0, 1) from a cRandqfloat. In the original this is an out-of-line member
// (ecx = the generator) that is only called from cGoldenBrick::UpdateObject's first use.
// FUNCTION: LEGORACERS2 0x43bcb0
float cRandqfloat::rand()
{
	return Next01();
}

// FUNCTION: LEGORACERS2 0x43bce0
void cGoldenBrick::Render()
{
	if (m_State && pRenderObject) {
		if (IsVisible()) {
			if (m_Fade > 0.0f) {
				SetModelFade(pRenderObject, m_Fade);
			}

			pRenderObject->Render();

			Vector base = *GetPosition();
			base.y = cGoldenBrick::m_ShardOffsetY + base.y;
			Vector offset(0.0f, 0.0f, cGoldenBrick::m_ShardRadius);

			Matrix matrix;
			matrix = m_Rot;
			offset *= matrix;

			Quaternion q = m_Rot;
			float angle = m_Angle;

			int i = 0;
			do {
				Vector shardPos = base;
				shardPos += offset;
				shardPos.y = sinf(angle) * cGoldenBrick::m_ShardBounceSize + shardPos.y;

				Quaternion shardRot = q;
				shardRot *= m_Tilt;
				RenderShard(shardPos, shardRot, m_Shards[i & 1]);

				if (i == 5) {
					break;
				}

				matrix = m_Spin;
				offset *= matrix;
				q *= m_Spin;
				angle = cGoldenBrick::m_ShardBounceDeltaAng + angle;
				i++;
			} while (i < m_NumShards);

			int group = gpRenderer->GetZOrder(GetPosition());
			cRenderer::Instance()->Caches[0]->Add(tGenericObject, 0, this, group);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43bee0
void cGoldenBrick::RenderDirectly(void* p_a)
{
	cRenderer::Instance()->SetRenderPipeline(tParticleRendering);

	cParticle** p = m_ppNodes;
	int i = 0;
	for (; i < m_Count; i++, p++) {
		if (*p) {
			gpRenderer->SetupParticleRendering((*p)->Texture.Page, (*p)->Transparency, (*p)->GetXSize(), (*p)->GetMaxSize());
			break;
		}
	}

	for (; i < m_Count; i++, p++) {
		if (*p) {
			int age = (*p)->m_userInts[0];
			if (age > 0) {
				cBGRA color = (*p)->GetColourStore();
				int index = (age >> 16) & 0xff;
				color *= SineLookup(index);
				(*p)->Colour = color;
				cRenderer::Instance()->RenderParticle(**p);
			}
		}
	}

	cRenderer::Instance()->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x43c060
void cGoldenBrick::RenderShard(const Vector& p_pos, const Quaternion& p_rot, cModel* p_model)
{
	cRenderObject* saved = pRenderObject;
	pRenderObject = m_pInst;
	pRenderObject->SetPosition(p_pos);
	pRenderObject->SetOrientation(p_rot);
	pRenderObject->pModel = p_model;

	if (IsVisible() == 1) {
		float dist = pRenderObject->Dist;
		pRenderObject->ProjectedRadius = gpRenderer->ProjectedSize(dist, p_model->Radius);
		pRenderObject->Lights.LightMask = -1;
		p_model->RenderDirectly(*pRenderObject);
	}

	pRenderObject->pModel = 0;
	pRenderObject = saved;
}

// FUNCTION: LEGORACERS2 0x43c100
int cGoldenBrick::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	if (m_State == tBrickStateCollected) {
		cObject* other = p_contact->m_Objects[0]->pOwner;
		if (this == other) {
			other = p_contact->m_Objects[1]->pOwner;
		}

		other->ProcessMessage(LRMSG_HitGoldenBrick, this);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x439b50 FOLDED
void cGoldenBrick::SwitchVisOnOff(int p_param)
{
	unsigned int set = (p_param == 0);
	GetControl().SetPhysicsSleep(set);
	GetControl().SetRenderSleep(set);
	GetControl().SetUpdateSleep(set);
}

// FUNCTION: LEGORACERS2 0x43c140
void cGoldenBrick::StartFade(int p_collected)
{
	if (p_collected != 0) {
		SwitchVisOnOff(1);
		m_State = tBrickStateFadingOut;
		m_Fade = 1.0f;
	}
	else {
		m_State = tBrickStateFadingIn;
		m_Fade = 0.0f;
	}
}

// FUNCTION: LEGORACERS2 0x43c190
void cGoldenBrick::GoldenBrickCollected()
{
	StartFade(0);
}

// FUNCTION: LEGORACERS2 0x43c1a0
void cGoldenBrick::CalculateRotationQuat(Quaternion& p_out, const Vector& p_axis, float p_angle)
{
	Vector v = p_axis;
	p_angle = p_angle * 0.5f;
	v.Normalise();
	ExtFloat s = sinf(p_angle); // PORT: not rounded, as in the original
	v.x = v.x * s;
	v.y = v.y * s;
	v.z = v.z * s;
	Quaternion q(v, F32(cosf(p_angle)));
	p_out = q;
}
