#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Thruster Mobile.h"

#include "Engine/Core/maths.h"
#include "Game Code/Effects/FlareFX.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Render/Models.h"
#include "Engine/Terrain/Waterfalls.h"
#include "Game Code/AI/Berg AI.h"
#include <string.h>

// Unit 0x451cb0 - 0x452360. The 2 pi initialiser is 0x451cb0/0x451cc0 and the factory's is
// 0x452320/0x452330. 0x452350 is the compiler's this-adjusting thunk for the destructor in the
// cMobilePhysics vtable.

// FUNCTION: LEGORACERS2 0x451cd0
cThrusterMobile::cThrusterMobile(sThrusterMobileDesc* p_desc)
	: cGeneralMobile(9, p_desc), m_FlaresAdded(0), m_FlareColour(p_desc->m_FlareColour),
	  m_SteamColour(p_desc->m_SteamColour), m_EngineFlareColour(p_desc->m_EngineFlareColour),
	  m_EngineFlareTexture(p_desc->m_EngineFlareTexture)
{
}

// SYNTHETIC: LEGORACERS2 0x451d40
// cThrusterMobile::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x451d60
cThrusterMobile::~cThrusterMobile()
{
}

// Creates the two thruster steam points (first time only), puts the object into the "always
// update" state, and on the first call adds the thruster flares at THRUSTERPOS01/02 and the
// engine flare at FLAREPOS01 (positions come from the model's meshes of those names).

// FUNCTION: LEGORACERS2 0x451d80
void cThrusterMobile::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		sInitSteamPoint desc;
		desc.m_Color = m_SteamColour;
		desc.m_ParticleDensity = 1.0f;
		desc.m_SizeGrowth = -0.45f;
		desc.m_Lifetime = 0.5f;
		desc.m_Speed = 0.15f;
		desc.m_Height = 0.25f;
		desc.m_EmitRadius = 0.5f;
		desc.m_BaseSize = 0.75f;
		desc.m_Opacity = 1.0f;
		desc.m_Spin = 0.5f;
		desc.m_Rot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
		// PORT: the original leaves this unset. Its stack holds nonzero junk, so the steam sleeps for the whole race;
		// zero (WebAssembly) woke it, and its cosmetic random draws moved the sounds picked from the same stream.
		desc.m_StartAsleep = 1;
		m_pSteamPoint01 = new cSteamPoint(&desc);
		m_pSteamPoint01->InitialiseObject();
		m_pSteamPoint02 = new cSteamPoint(&desc);
		m_pSteamPoint02->InitialiseObject();
	}

	cGeneralMobile::InitialiseObject();
	GetControl().SetAIData(tAIDataIgnored);
	if (m_FlaresAdded == 0) {
		m_FlaresAdded = 1;
		sInitFlare flare;
		// UNSURE-REF: reference local reproduces original order; author intent unverified
		cRGBA& thruster = m_FlareColour;
		flare.m_Color = cBGRA(0xffffffffu);
		flare.m_Texture = 0;
		flare.m_pAttach = this;
		flare.m_Color.Red = thruster.Red;
		flare.m_Color.Green = thruster.Green;
		flare.m_Color.Blue = thruster.Blue;
		flare.m_Color.Alpha = thruster.Alpha;
		flare.m_Size = 1.25f;
		Vector pos;
		GetEffectPosition(pos, "THRUSTERPOS01");
		flare.m_Pos = pos;
		gTheGameManager.pEffectsManager->m_pFXFlares->StartFlare(flare);
		m_pSteamPoint01->AttachToObject(this, pos);
		GetEffectPosition(pos, "THRUSTERPOS02");
		flare.m_Pos = pos;
		gTheGameManager.pEffectsManager->m_pFXFlares->StartFlare(flare);
		m_pSteamPoint02->AttachToObject(this, pos);
		if (GetEffectPosition(pos, "FLAREPOS01")) {
			flare.m_Pos = pos;
			flare.m_Color.Red = m_EngineFlareColour.Red;
			flare.m_Color.Green = m_EngineFlareColour.Green;
			flare.m_Color.Blue = m_EngineFlareColour.Blue;
			flare.m_Color.Alpha = m_EngineFlareColour.Alpha;
			flare.m_Size = 6.0f;
			flare.m_Texture = m_EngineFlareTexture;
			gTheGameManager.pEffectsManager->m_pFXFlares->StartFlare(flare);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4520d0
void cThrusterMobile::ShutDownObject()
{
	cGeneralMobile::ShutDownObject();
	m_pSteamPoint02->ShutDownObject();
	delete m_pSteamPoint02;
	m_pSteamPoint01->ShutDownObject();
	delete m_pSteamPoint01;
}

// FUNCTION: LEGORACERS2 0x4047a0 FOLDED
int cThrusterMobile::UpdateObject(float p_time)
{
	return 0;
}

// Finds the mesh of the model whose material texture has the base name p_name and returns the
// average of its vertices in p_out (0 when there is no such mesh).
// FUNCTION: LEGORACERS2 0x452110
int cThrusterMobile::GetEffectPosition(Vector& p_out, char* p_name)
{
	Vector zero;
	zero.x = 0.0f;
	zero.y = 0.0f;
	zero.z = 0.0f;
	p_out = zero;
	cModel* model = pRenderObject->pModel;
	int count = model->pDetailLevels->NumRenderGroups;
	int i;
	for (i = 0; i < count; i++) {
		cRenderGroup* mesh = &model->pDetailLevels->pRenderGroups[i];
		cTextureBlend* layer = mesh->FUN_inline_FindLayer(0);
		int id;
		if (layer) {
			id = layer->TextureIndex;
		} else {
			id = -1;
		}

		cBaseTexture* texture = (cBaseTexture*) gpRenderer->GetTexture(id);
		sFileName file(texture->m_Name);
		String24 base;
		file.GetSmallerName(base);
		if (strcmp(p_name, base.Name) == 0) {
			cVertexBuffer* verts = mesh->pVertexBuffer;
			int n = verts->GetNumVertices();
			verts->Open(0, n, 0, 0);
			verts->SetVertex(0);
			int left = n;
			if (n > 0) {
				do {
					Vector* v = verts->GetVector();
					p_out.x = p_out.x + v->x;
					p_out.y = v->y + p_out.y;
					p_out.z = v->z + p_out.z;
					verts->SetNextVertex();
					left--;
				} while (left != 0);
			}

			verts->Close(0);
			gpRenderer->GetMaterial(mesh->Material)->m_Transparency = 2.0f;
			float scale = 1.0f / (float) n;
			p_out.x = scale * p_out.x;
			p_out.y = scale * p_out.y;
			p_out.z = scale * p_out.z;
			return 1;
		}
	}

	return 0;
}

// VTABLE: LEGORACERS2 0x531e00
class cRegisterThrusterMobile : public cObjectFactory {
public:
	cRegisterThrusterMobile() : cObjectFactory("cThrusterMobile") {}
	virtual cObject* MakeGameObj(int p_unused, void* p_desc);
};

// FUNCTION: LEGORACERS2 0x4522f0
cObject* cRegisterThrusterMobile::MakeGameObj(int p_unused, void* p_desc)
{
	return new cThrusterMobile((sThrusterMobileDesc*) p_desc);
}

// GLOBAL: LEGORACERS2 0x56f6e0
cRegisterThrusterMobile theThrusterMobileRegistration;

// GLOBAL: LEGORACERS2 0x543518
cObjectFactory* pRegisterThrusterMobile = &theThrusterMobileRegistration;
