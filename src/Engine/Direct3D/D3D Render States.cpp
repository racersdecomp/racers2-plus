// Material render-state lists and the material builders, with the cDisplay methods that are interleaved with
// them. The builders make materials from function-local static arrays of sRenderState.
//
// Compilation unit: 0x4e1930 - 0x4e6380.

#include "Engine/Core/maths.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Render States.h"

// UNIT-COUNT-PAD: 5 symbols; the file-context tie (G10) of BuildSingleMapMaterial 0x4e2850 (tools/header_pads.tsv).
extern int g_tempRenderStatePad0, g_tempRenderStatePad1, g_tempRenderStatePad2, g_tempRenderStatePad3, g_tempRenderStatePad4;

// Size of cMaterialList::m_Index in the ints it is cleared by. UNSURE-NAME
static const int MaterialIndexSize = 0x200;


// FUNCTION: LEGORACERS2 0x4e1950
int CheckDeviceResult(int p_value)
{
	return p_value;
}

// FUNCTION: LEGORACERS2 0x4e1960
void cMaterialList::InitializeTables()
{
	int i;
	int* index = (int*) m_Index;
	for (i = 0; i < MaterialIndexSize; i++) {
		index[i] = -1;
	}

	for (i = 0; i < 10; i++) {
		m_Tiers[i].m_Enabled = 0;
		m_Tiers[i].m_Priority = 1;
	}
	m_Tiers[0].m_Priority = 1;
	m_Tiers[5].m_Priority = 2;
	m_Tiers[7].m_Priority = 3;
	m_Tiers[6].m_Priority = 7;
	m_Tiers[4].m_Priority = 5;
	m_Tiers[1].m_Priority = 6;
	m_Tiers[9].m_Priority = 4;
	m_Tiers[2].m_Priority = 8;
	m_Tiers[3].m_Priority = 9;
	m_Tiers[0].m_Enabled = 1;

	sMaterialSlot* slot0 = &m_Slots[0];
	slot0->m_Op1 = 4;
	slot0->m_A = 2;
	slot0->m_B = 0;
	slot0->m_Op2 = 4;
	slot0->m_C = 2;
	slot0->m_D = 0;
	slot0->m_E = 0;

	if ((g_display.m_pCurAdapter->m_Caps.DevCaps & 0x4000) == 0) {
		sMaterialSlot* slot4 = &m_Slots[4];
		slot4->m_Op2 = 3;
		slot4->m_Op1 = 7;
		slot4->m_A = 2;
		slot4->m_B = 1;
		slot4->m_C = 2;
		slot4->m_D = 1;
		slot4->m_E = 0;
		if (IsStageSetupSupported(4)) {
			m_Tiers[4].m_Enabled = 1;
		}

		sMaterialSlot* slot8 = &m_Slots[8];
		slot8->m_Op1 = 10;
		slot8->m_A = 0x12;
		slot8->m_B = 0x11;
		slot8->m_Op2 = 3;
		slot8->m_C = 2;
		slot8->m_D = 1;
		slot8->m_E = 0;
		if (IsStageSetupSupported(8)) {
			m_Tiers[8].m_Enabled = 1;
		}

		sMaterialSlot* slot1 = &m_Slots[1];
		slot1->m_Op1 = 0xb;
		slot1->m_A = 2;
		slot1->m_B = 1;
		slot1->m_Op2 = 3;
		slot1->m_C = 2;
		slot1->m_D = 1;
		slot1->m_E = 2;
		if (!IsStageSetupSupported(1)) {
			m_Slots[1].m_Op1 = 7;
		}
		if (IsStageSetupSupported(1)) {
			m_Tiers[1].m_Enabled = 1;
		}

		sMaterialSlot* slot2 = &m_Slots[2];
		slot2->m_Op1 = 0x12;
		slot2->m_A = 2;
		slot2->m_B = 1;
		slot2->m_Op2 = 3;
		slot2->m_C = 2;
		slot2->m_D = 1;
		slot2->m_E = 0;
		if (IsStageSetupSupported(2)) {
			m_Tiers[2].m_Enabled = 1;
		}

		sMaterialSlot* slot5 = &m_Slots[5];
		slot5->m_Op1 = 4;
		slot5->m_A = 2;
		slot5->m_B = 1;
		slot5->m_Op2 = 3;
		slot5->m_C = 2;
		slot5->m_D = 1;
		slot5->m_E = 0;
		if (IsStageSetupSupported(5)) {
			m_Tiers[5].m_Enabled = 1;
		}

		sMaterialSlot* slot6 = &m_Slots[6];
		slot6->m_Op1 = 0xd;
		slot6->m_A = 2;
		slot6->m_B = 1;
		slot6->m_Op2 = 2;
		slot6->m_C = 2;
		slot6->m_D = 1;
		slot6->m_E = 0;
		if (IsStageSetupSupported(6)) {
			m_Tiers[6].m_Enabled = 1;
		}

		sMaterialSlot* slot7 = &m_Slots[7];
		slot7->m_Op1 = 0xe;
		slot7->m_A = 2;
		slot7->m_B = 1;
		slot7->m_Op2 = 3;
		slot7->m_C = 2;
		slot7->m_D = 1;
		slot7->m_E = 0;
		if (IsStageSetupSupported(7)) {
			m_Tiers[7].m_Enabled = 1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e1c30
unsigned int cMaterialList::DropTopTierMapType(unsigned int p_mask)
{
	unsigned int best = 0;
	unsigned int bestPriority = 0;
	unsigned int i;
	for (i = 0; i < 10; i++) {
		if (bestPriority <= (unsigned int) m_Tiers[i].m_Priority && (p_mask & (1 << i)) != 0) {
			bestPriority = m_Tiers[i].m_Priority;
			best = i;
		}
	}
	return ~(1 << best) & p_mask;
}

// FUNCTION: LEGORACERS2 0x4e1c80
int cMaterialList::IsTextureOpSupported(int p_type)
{
	unsigned int bit = 0;
	switch (p_type) {
	case D3DTOP_DISABLE:
		bit = D3DTEXOPCAPS_DISABLE;
		break;
	case D3DTOP_SELECTARG1:
		bit = D3DTEXOPCAPS_SELECTARG1;
		break;
	case D3DTOP_SELECTARG2:
		bit = D3DTEXOPCAPS_SELECTARG2;
		break;
	case D3DTOP_MODULATE:
		bit = D3DTEXOPCAPS_MODULATE;
		break;
	case D3DTOP_MODULATE2X:
		bit = D3DTEXOPCAPS_MODULATE2X;
		break;
	case D3DTOP_MODULATE4X:
		bit = D3DTEXOPCAPS_MODULATE4X;
		break;
	case D3DTOP_ADD:
		bit = D3DTEXOPCAPS_ADD;
		break;
	case D3DTOP_ADDSIGNED:
		bit = D3DTEXOPCAPS_ADDSIGNED;
		break;
	case D3DTOP_ADDSIGNED2X:
		bit = D3DTEXOPCAPS_ADDSIGNED2X;
		break;
	case D3DTOP_SUBTRACT:
		bit = D3DTEXOPCAPS_SUBTRACT;
		break;
	case D3DTOP_ADDSMOOTH:
		bit = D3DTEXOPCAPS_ADDSMOOTH;
		break;
	case D3DTOP_BLENDDIFFUSEALPHA:
		bit = D3DTEXOPCAPS_BLENDDIFFUSEALPHA;
		break;
	case D3DTOP_BLENDTEXTUREALPHA:
		bit = D3DTEXOPCAPS_BLENDTEXTUREALPHA;
		break;
	case D3DTOP_BLENDFACTORALPHA:
		bit = D3DTEXOPCAPS_BLENDFACTORALPHA;
		break;
	case D3DTOP_BLENDTEXTUREALPHAPM:
		bit = D3DTEXOPCAPS_BLENDTEXTUREALPHAPM;
		break;
	case D3DTOP_BLENDCURRENTALPHA:
		bit = D3DTEXOPCAPS_BLENDCURRENTALPHA;
		break;
	case D3DTOP_PREMODULATE:
		bit = D3DTEXOPCAPS_PREMODULATE;
		break;
	case D3DTOP_MODULATEALPHA_ADDCOLOR:
		bit = D3DTEXOPCAPS_MODULATEALPHA_ADDCOLOR;
		break;
	case D3DTOP_MODULATECOLOR_ADDALPHA:
		bit = D3DTEXOPCAPS_MODULATECOLOR_ADDALPHA;
		break;
	case D3DTOP_MODULATEINVALPHA_ADDCOLOR:
		bit = D3DTEXOPCAPS_MODULATEINVALPHA_ADDCOLOR;
		break;
	case D3DTOP_MODULATEINVCOLOR_ADDALPHA:
		bit = D3DTEXOPCAPS_MODULATEINVCOLOR_ADDALPHA;
		break;
	case D3DTOP_BUMPENVMAP:
		bit = D3DTEXOPCAPS_BUMPENVMAP;
		break;
	case D3DTOP_BUMPENVMAPLUMINANCE:
		bit = D3DTEXOPCAPS_BUMPENVMAPLUMINANCE;
		break;
	case D3DTOP_DOTPRODUCT3:
		bit = D3DTEXOPCAPS_DOTPRODUCT3;
		break;
	}
	return (g_display.m_pCurAdapter->m_Caps.TextureOpCaps & bit) != 0;
}

// FUNCTION: LEGORACERS2 0x4e1dd0
int cMaterialList::IsStageSetupSupported(int p_slot)
{
	if (IsTextureOpSupported(m_Slots[p_slot].m_Op1)) {
		if (IsTextureOpSupported(m_Slots[p_slot].m_Op2)) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4e1e20
int cMaterialList::ApplyMaterialPass(cTextureBlends* p_tex, int p_pass)
{
	sMaterial* material = FindMaterial(p_tex->Effects);
	if (material == 0) {
		return 0;
	}
	if (p_pass >= material->m_numPasses) {
		return 0;
	}
	return material->m_Passes[p_pass].Apply(p_tex);
}

// FUNCTION: LEGORACERS2 0x4e1e60
void cDisplay::SetClampedTexture(int p_value)
{
	SetUntexturedStages();

	int texture = m_TextureRedirection[p_value];
	int* cache = m_StageTextures;
	if (cache[0] != texture) {
		cache[0] = texture;
		gfx::GetDevice()->SetTexture(0, m_Textures[texture].D3dTextures[1]);
	}
	SetTextureStageState(0, D3DTSS_MIPFILTER, 2);
	SetTextureStageState(0, D3DTSS_ADDRESSU, 3);
	SetTextureStageState(0, D3DTSS_ADDRESSV, 3);
}

// FUNCTION: LEGORACERS2 0x4e1f20
int cDisplay::DoesMapTypeUseAlphaChannel(int p_value)
{
	switch (p_value) {
	case tMapTypeGloss:
		return 1;
	case tMapTypeBump:
		return SupportsDotProduct3() != 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4e1f50
int cDisplay::DoesMapTypeHaveCoordSet(int p_value)
{
	switch (p_value) {
	case tMapTypeSpecular:
		return 0;
	case tMapTypeBump:
		return SupportsDotProduct3() != 1;
	case tMapTypeReflect:
		return 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4e1f80
int cDisplay::DoesMapTypeModifyVertices(int p_value)
{
	switch (p_value) {
	case tMapTypeSpecular:
		return 0;
	case tMapTypeBump:
		return 1;
	case tMapTypeReflect:
		return 0;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4e1fa0
void cDisplay::SetUntexturedStages()
{
	int texture = m_WhiteTexture;
	int* cache = m_StageTextures;
	if (cache[0] != texture) {
		cache[0] = texture;
		gfx::GetDevice()->SetTexture(0, m_Textures[texture].D3dTextures[1]);
	}
	SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
	SetTextureStageState(0, D3DTSS_COLOROP, 4);
	SetTextureStageState(0, D3DTSS_COLORARG1, 2);
	SetTextureStageState(0, D3DTSS_COLORARG2, 0);
	SetTextureStageState(0, D3DTSS_ALPHAOP, 4);
	SetTextureStageState(0, D3DTSS_ALPHAARG1, 2);
	SetTextureStageState(0, D3DTSS_ALPHAARG2, 0);
	SetTextureStageState(0, D3DTSS_MIPFILTER, 1);
	SetTextureStageState(1, D3DTSS_COLOROP, 1);
	SetTextureStageState(1, D3DTSS_ALPHAOP, 1);
}

// Opaque white with the given alpha (inferred helper, no PS2 pair).
inline int AlphaColour(int p_alpha) { return p_alpha << 24 | 0xffffff; }

// Applies the render states of a pass and binds its textures. Returns m_drawsGeometry.
// FUNCTION: LEGORACERS2 0x4e2160
int sRenderPass::Apply(cTextureBlends* p_tex)
{
	for (sRenderStateNode* node = m_pHead; node != 0; node = node->m_pNext) {
		sRenderState* rs = &node->m_State;
		if (rs->m_Type == 1) {
			g_display.SetTextureStageState(
				rs->m_Stage,
				(D3DTEXTURESTAGESTATETYPE) rs->m_State,
				rs->m_Value
			);
		}
		else if (rs->m_Type == 0) {
			g_display.SetRenderState((D3DRENDERSTATETYPE) rs->m_State, rs->m_Value);
		}
		else {
			int state;
			int alpha;
			switch (rs->m_Type) {
			case c_renderStateSource2:
				// An empty display member (FOLDED 0x479030), called before the value is fetched.
				g_display.FlushTextureFactor();
				{
				state = rs->m_State;
				g_display.SetRenderState((D3DRENDERSTATETYPE) state, g_display.GetTextureFactor());
				}
				break;
			case c_renderStateSource3:
				g_display.FlushTextureFactor();
				{
				state = rs->m_State;
				g_display.SetRenderState((D3DRENDERSTATETYPE) state, g_display.GetInverseTextureFactor());
				}
				break;
			case c_renderStateAlpha:
				{
				alpha = FloatToInt(g_display.m_DrawMaterial.Ambient.a * 255.0f);
				state = rs->m_State;
				g_display.SetRenderState((D3DRENDERSTATETYPE) state, AlphaColour(alpha));
				}
				break;
			case c_renderStateAlphaScaled:
				{
				alpha = FloatToInt(g_display.GetAmbientAlpha() * g_display.m_CustomAlpha * 255.0f);
				state = rs->m_State;
				g_display.SetRenderState((D3DRENDERSTATETYPE) state, AlphaColour(alpha));
				}
				break;
			case c_renderStateAlphaInvScaled:
				g_display.SetRenderState(
					(D3DRENDERSTATETYPE) rs->m_State,
					AlphaColour(FloatToInt((1.0f - g_display.GetFade()) * g_display.m_DrawMaterial.Ambient.a * 255.0f))
				);
				break;
			}
		}
	}

	// Two walking pointers beside the counter, set up after the stage test; an indexed loop compiles differently.
	int stage = m_maxIndex;
	if (stage >= 0) {
		int* slot = &m_StageMapTypes[stage];
		int* cache = &g_display.m_StageTextures[stage];
		do {
			if (*slot != -1) {
				cTextureBlend* entry = p_tex->FUN_inline_FindBlend(*slot);
				unsigned int texcoord = (((int) entry->CoordIndex & 0xfffffff0U) << 12) | ((int) entry->CoordIndex & 0xf);
				int texture = g_display.m_TextureRedirection[entry->TextureIndex];
				if (*cache != texture) {
					*cache = texture;
					gfx::GetDevice()->SetTexture(stage, g_display.m_Textures[texture].D3dTextures[1]);
				}

				g_display.SetTextureStageState(stage, D3DTSS_ADDRESSU, g_display.m_AddressModes[entry->TilingInfo & 5]);
				g_display.SetTextureStageState(stage, D3DTSS_ADDRESSV, g_display.m_AddressModes[entry->TilingInfo & 10]);
				g_display.SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, texcoord);
				g_display.SetStageTextureTransform(entry, stage);
			}
			stage--, slot--, cache--;
		} while (stage >= 0);
	}

	return m_DrawsGeometry;
}

// FUNCTION: LEGORACERS2 0x4e2490
void sRenderPass::UsePointMipFilter()
{
	for (sRenderStateNode* node = m_pHead; node != 0; node = node->m_pNext) {
		if (node->m_State.m_Type == 1 && node->m_State.m_State == D3DTSS_MIPFILTER) {
			node->m_State.m_Value = 1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e24c0
sMaterial* cMaterialList::FindMaterial(int p_id)
{
	signed char index = (signed char) m_Index[p_id];
	if (index != -1) {
		return &m_Materials[index];
	}
	return 0;
}

// The material id (the map type mask). The read must go through an inline, probably a cTextureBlends member.
// UNSURE-NAME
inline int GetMaterialId(cTextureBlends* p_tex) { return p_tex->Effects; }

// FUNCTION: LEGORACERS2 0x4e2750
inline void cTextureBlends::RemoveEffect(unsigned int p_id)
{
	short count = NumEffects;
	short i;
	for (i = 0; i < count; i++) {
		if ((unsigned int) Blends[i].Effect == p_id) {
			int n = i;
			if (n < count - 1) {
				do {
					Blends[n] = Blends[n + 1];
					i++;
					n = i;
				} while (n < NumEffects - 1);
			}
			NumEffects--;
			break;
		}
	}
	Effects = Effects & ~(1 << p_id);
}

// Drops every layer whose map type is not in the mask. Must stay one helper shared by its uses.
inline void cTextureBlends::KeepKinds(unsigned int p_mask)
{
	for (short i = 0; i < NumEffects; i++) {
		if ((p_mask & (1 << Blends[i].Effect)) == 0) {
			RemoveEffect(Blends[i].Effect);
		}
	}
	Effects = Effects & p_mask;
}

// Finds or builds the material for the group's layers; when the hardware cannot do it, layers are dropped
// (highest tier priority first) and the builders are tried again.
// FUNCTION: LEGORACERS2 0x4e24f0
void cDisplay::CreateRenderSetup(cRenderGroup& p_group)
{
	cTextureBlends* tex = &p_group.TextureBlends;
	unsigned int origMask = p_group.TextureBlends.Effects;
	int i;

	for (i = 0; i < p_group.TextureBlends.NumEffects; i++) {
		SetTextureCoordModifier(&p_group.TextureBlends.Blends[i], 0);
	}

	unsigned int id0 = tex->Effects;
	cMaterialList* list = &m_MaterialList;
	if (list->FindMaterial(id0) != 0) {
		return;
	}

	if (DetailLevel < 2) {
		// Low detail drops the reflection layers, then the specular ones.
		p_group.TextureBlends.KeepKinds(p_group.TextureBlends.Effects & ~(1 << tMapTypeReflect));
		p_group.TextureBlends.KeepKinds(p_group.TextureBlends.Effects & ~(1 << tMapTypeSpecular));
	}

	for (;;) {
		if (list->ConstructMainMaterial(&p_group, m_Nvidia) == 1) {
			list->AliasMaterial(origMask, GetMaterialId(tex));
			return;
		}
		if (list->ConstructDualPassMaterial(&p_group, m_Nvidia) == 1) {
			list->AliasMaterial(origMask, GetMaterialId(tex));
			return;
		}

		unsigned int before = GetMaterialId(tex);
		unsigned int kept = list->DropTopTierMapType(before);
		tex->KeepKinds(kept);
		if (list->FindMaterial(GetMaterialId(tex)) != 0) {
			list->AliasMaterial(origMask, GetMaterialId(tex));
			return;
		}
		if (tex->Effects == before) {
			return;
		}
	}
}



// FUNCTION: LEGORACERS2 0x4e27c0
sMaterial* cMaterialList::AddMaterial(int p_id)
{
	m_Index[p_id] = (unsigned char) m_numMaterials;
	sMaterial* material = &m_Materials[m_numMaterials];
	material->m_numPasses = 0;
	for (int i = 0; i < 4; i++) {
		sRenderPass* pass = &material->m_Passes[i];
		pass->m_pHead = 0;
		pass->m_DrawsGeometry = 1;
		pass->m_maxIndex = 0;
		for (int j = 0; j < 8; j++) {
			pass->m_StageMapTypes[j] = -1;
		}
	}
	m_SavedNumMaterials = m_numMaterials;
	m_SavedNumNodes = m_numNodes;
	return &m_Materials[m_numMaterials++];
}

// Builds the material for the map type mask p_group->m_layers.m_effects: passes, render state lists and stage
// map types. Returns 1 when a material was built. The per-case locals `id` and `caps` emit no code but raise
// the inliner budget; keep them.
// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4e2850
int cMaterialList::ConstructMainMaterial(cRenderGroup* p_group, int p_nvidia)
{
	sMaterial* material;
	sRenderStateNode* node;

	switch ((int) p_group->TextureBlends.Effects) {
	case 0:
		material = AddMaterial(0);
		material->m_numPasses = 1;
		node = &m_Nodes[m_numNodes++];
		material->m_Passes[0].PushTextureStageState(node, 0, 1, 1);
		return 1;
	case (1 << tMapTypeBase): {
		// UNSURE-NAME
		static sRenderState s_baseLayer0Values[9] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		int id = GetMaterialId(&p_group->TextureBlends);
		material = AddMaterial(id);
		material->m_numPasses = 1;
		AddRenderStates(material, 0, s_baseLayer0Values, 9);
		material->m_Passes[0].SetStageMapType(0, 0);
		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeSpecular): {
		// UNSURE-NAME
		static sRenderState s_specularUnit0Nodes[10] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(24, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_specularLayer1List[1] = {
			sRenderState(24, 0, 0),
		};
		int id = GetMaterialId(&p_group->TextureBlends);
		material = AddMaterial(id);
		material->m_numPasses = 2;
		AddRenderStates(material, 0, s_specularUnit0Nodes, 10);
		AddRenderStates(material, 1, s_specularLayer1List, 1);
		material->m_Passes[0].SetStageMapType(1, 0);
		material->m_Passes[1].m_DrawsGeometry = 0;
		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeReflect): {
		// match-only NAME-FIT: the name fixes this array's .bss position, directly before s_morphStage1StateBlock.
		// UNSURE-NAME (NAME-FIT)
		static sRenderState s_reflectLayer0Nodes[9] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_reflectUnit1States[1] = {
			sRenderState(24, 0, 0),
		};
		int id = GetMaterialId(&p_group->TextureBlends);
		material = AddMaterial(id);
		material->m_numPasses = 2;
		AddRenderStates(material, 0, s_reflectLayer0Nodes, 9);
		AddRenderStates(material, 1, s_reflectUnit1States, 1);
		material->m_Passes[0].SetStageMapType(9, 0);
		material->m_Passes[1].m_DrawsGeometry = 0;
		int caps = g_display.AreCubeTexturesAvailable();
		if (caps == 0) {
			material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 2);
		}
		else {
			material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 3);
		}

		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeAdd):
		if (p_nvidia == 1) {
			static sRenderState s_addPass0Values[63] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 4, 0),
				sRenderState(5, 2, 0),
				sRenderState(6, 0, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 7, 1),
				sRenderState(2, 0, 1),
				sRenderState(3, 0, 1),
				sRenderState(4, 7, 1),
				sRenderState(5, 0, 1),
				sRenderState(6, 0, 1),
				sRenderState(18, 2, 1),
				sRenderState(11, 2, 2),
				sRenderState(1, 4, 2),
				sRenderState(2, 2, 2),
				sRenderState(3, 2, 2),
				sRenderState(4, 4, 2),
				sRenderState(5, 2, 2),
				sRenderState(6, 2, 2),
				sRenderState(18, 2, 2),
				sRenderState(11, 3, 3),
				sRenderState(1, 2, 3),
				sRenderState(2, 0, 3),
				sRenderState(3, 0, 3),
				sRenderState(4, 2, 3),
				sRenderState(5, 0, 3),
				sRenderState(6, 0, 3),
				sRenderState(18, 2, 3),
				sRenderState(11, 4, 4),
				sRenderState(1, 4, 4),
				sRenderState(2, 1, 4),
				sRenderState(3, 0, 4),
				sRenderState(4, 4, 4),
				sRenderState(5, 1, 4),
				sRenderState(6, 0, 4),
				sRenderState(18, 2, 4),
				sRenderState(11, 5, 5),
				sRenderState(1, 7, 5),
				sRenderState(2, 19, 5),
				sRenderState(3, 3, 5),
				sRenderState(4, 7, 5),
				sRenderState(5, 19, 5),
				sRenderState(6, 3, 5),
				sRenderState(18, 2, 5),
				sRenderState(11, 6, 6),
				sRenderState(1, 4, 6),
				sRenderState(2, 3, 6),
				sRenderState(3, 3, 6),
				sRenderState(4, 4, 6),
				sRenderState(5, 3, 6),
				sRenderState(6, 3, 6),
				sRenderState(18, 2, 6),
				sRenderState(11, 7, 7),
				sRenderState(1, 2, 7),
				sRenderState(2, 3, 7),
				sRenderState(3, 3, 7),
				sRenderState(4, 2, 7),
				sRenderState(5, 3, 7),
				sRenderState(6, 3, 7),
				sRenderState(18, 2, 7),
				sRenderState(60, -1),
			};
			int id = GetMaterialId(&p_group->TextureBlends);
			material = AddMaterial(id);
			material->m_numPasses = 1;
			AddRenderStates(material, 0, s_addPass0Values, 0x3f);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(4, 1);
			return 1;
		}
		break;
	case (1 << tMapTypeBase) | (1 << tMapTypeSpecular):
		if (p_nvidia == 1) {
			static sRenderState s_specularLayer0Mode[64] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 4, 0),
				sRenderState(5, 2, 0),
				sRenderState(6, 0, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 7, 1),
				sRenderState(2, 0, 1),
				sRenderState(3, 0, 1),
				sRenderState(4, 7, 1),
				sRenderState(5, 0, 1),
				sRenderState(6, 0, 1),
				sRenderState(18, 2, 1),
				sRenderState(11, 2, 2),
				sRenderState(1, 4, 2),
				sRenderState(2, 2, 2),
				sRenderState(3, 2, 2),
				sRenderState(4, 4, 2),
				sRenderState(5, 2, 2),
				sRenderState(6, 2, 2),
				sRenderState(18, 2, 2),
				sRenderState(11, 3, 3),
				sRenderState(1, 2, 3),
				sRenderState(2, 0, 3),
				sRenderState(3, 0, 3),
				sRenderState(4, 2, 3),
				sRenderState(5, 0, 3),
				sRenderState(6, 0, 3),
				sRenderState(18, 2, 3),
				sRenderState(11, 4, 4),
				sRenderState(1, 4, 4),
				sRenderState(2, 1, 4),
				sRenderState(3, 0, 4),
				sRenderState(4, 4, 4),
				sRenderState(5, 1, 4),
				sRenderState(6, 0, 4),
				sRenderState(18, 2, 4),
				sRenderState(11, 5, 5),
				sRenderState(1, 7, 5),
				sRenderState(2, 19, 5),
				sRenderState(3, 3, 5),
				sRenderState(4, 7, 5),
				sRenderState(5, 19, 5),
				sRenderState(6, 3, 5),
				sRenderState(18, 2, 5),
				sRenderState(11, 6, 6),
				sRenderState(1, 4, 6),
				sRenderState(2, 3, 6),
				sRenderState(3, 3, 6),
				sRenderState(4, 4, 6),
				sRenderState(5, 3, 6),
				sRenderState(6, 3, 6),
				sRenderState(18, 2, 6),
				sRenderState(11, 7, 7),
				sRenderState(1, 2, 7),
				sRenderState(2, 3, 7),
				sRenderState(3, 3, 7),
				sRenderState(4, 2, 7),
				sRenderState(5, 3, 7),
				sRenderState(6, 3, 7),
				sRenderState(18, 2, 7),
				sRenderState(24, 2, 1),
				sRenderState(60, -1),
			};
			static sRenderState s_specular1State[1] = {
				sRenderState(24, 0, 1),
			};
			int id = GetMaterialId(&p_group->TextureBlends);
			material = AddMaterial(id);
			material->m_numPasses = 2;
			AddRenderStates(material, 0, s_specularLayer0Mode, 0x40);
			AddRenderStates(material, 1, s_specular1State, 1);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(1, 1);
			material->m_Passes[1].m_DrawsGeometry = 0;
			return 1;
		}
		break;
	case (1 << tMapTypeBase) | (1 << tMapTypeReflect):
		if (p_nvidia == 1) {
			static sRenderState s_reflect0Tss[63] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 4, 0),
				sRenderState(5, 2, 0),
				sRenderState(6, 0, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 7, 1),
				sRenderState(2, 0, 1),
				sRenderState(3, 0, 1),
				sRenderState(4, 7, 1),
				sRenderState(5, 0, 1),
				sRenderState(6, 0, 1),
				sRenderState(18, 2, 1),
				sRenderState(11, 2, 2),
				sRenderState(1, 4, 2),
				sRenderState(2, 2, 2),
				sRenderState(3, 2, 2),
				sRenderState(4, 4, 2),
				sRenderState(5, 2, 2),
				sRenderState(6, 2, 2),
				sRenderState(18, 2, 2),
				sRenderState(11, 3, 3),
				sRenderState(1, 2, 3),
				sRenderState(2, 0, 3),
				sRenderState(3, 0, 3),
				sRenderState(4, 2, 3),
				sRenderState(5, 0, 3),
				sRenderState(6, 0, 3),
				sRenderState(18, 2, 3),
				sRenderState(11, 4, 4),
				sRenderState(1, 4, 4),
				sRenderState(2, 1, 4),
				sRenderState(3, 0, 4),
				sRenderState(4, 4, 4),
				sRenderState(5, 1, 4),
				sRenderState(6, 0, 4),
				sRenderState(18, 2, 4),
				sRenderState(11, 5, 5),
				sRenderState(1, 7, 5),
				sRenderState(2, 19, 5),
				sRenderState(3, 3, 5),
				sRenderState(4, 7, 5),
				sRenderState(5, 19, 5),
				sRenderState(6, 3, 5),
				sRenderState(18, 2, 5),
				sRenderState(11, 6, 6),
				sRenderState(1, 4, 6),
				sRenderState(2, 3, 6),
				sRenderState(3, 3, 6),
				sRenderState(4, 4, 6),
				sRenderState(5, 3, 6),
				sRenderState(6, 3, 6),
				sRenderState(18, 2, 6),
				sRenderState(11, 7, 7),
				sRenderState(1, 2, 7),
				sRenderState(2, 3, 7),
				sRenderState(3, 3, 7),
				sRenderState(4, 2, 7),
				sRenderState(5, 3, 7),
				sRenderState(6, 3, 7),
				sRenderState(18, 2, 7),
				sRenderState(60, -1),
			};
			static sRenderState s_reflectPass1Data[1] = {
				sRenderState(24, 0, 1),
			};
			int id = GetMaterialId(&p_group->TextureBlends);
			material = AddMaterial(id);
			material->m_numPasses = 2;
			AddRenderStates(material, 0, s_reflect0Tss, 0x3f);
			AddRenderStates(material, 1, s_reflectPass1Data, 1);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(9, 1);
			material->m_Passes[1].m_DrawsGeometry = 0;
			int caps = g_display.AreCubeTexturesAvailable();
			if (caps == 0) {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 2);
			}
			else {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 3);
			}

			return 1;
		}
		break;
	case (1 << tMapTypeBase) | (1 << tMapTypeAlphaMorph) | (1 << tMapTypeReflect): {
		if (g_display.SupportsMultiTexture() == 1) {
			static sRenderState s_morphUnit0Blend[18] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 3, 0),
				sRenderState(6, 0, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 16, 1),
				sRenderState(2, 2, 1),
				sRenderState(3, 1, 1),
				sRenderState(4, 3, 1),
				sRenderState(6, 3, 1),
				sRenderState(18, 2, 1),
				sRenderState(1, 1, 2),
				sRenderState(4, 1, 2),
				sRenderState(15, 0),
				sRenderState(141, 1),
				sRenderState(145, 1),
				sRenderState(c_renderStateAlpha, 60),
			};
			static sRenderState s_morphStage1Desc[3] = {
				sRenderState(141, 0),
				sRenderState(145, 0),
				sRenderState(24, 0, 1),
			};
			int id = GetMaterialId(&p_group->TextureBlends);
			material = AddMaterial(id);
			material->m_numPasses = 2;
			AddRenderStates(material, 0, s_morphUnit0Blend, 0x12);
			AddRenderStates(material, 1, s_morphStage1Desc, 3);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(9, 1);
			material->m_Passes[1].m_DrawsGeometry = 0;
			int caps = g_display.AreCubeTexturesAvailable();
			if (caps == 0) {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 2);
			}
			else {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 3);
			}

			if (ValidateNewMaterial(material, p_group, 0) == 1) {
				return 1;
			}
		}

		static sRenderState s_morphPass0States[12] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 3, 0),
			sRenderState(6, 3, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
			sRenderState(15, 0),
			sRenderState(141, 1),
			sRenderState(145, 1),
			sRenderState(c_renderStateAlphaScaled, 60),
		};
		static sRenderState s_morphStage1StateBlock[5] = {
			sRenderState(1, 2, 0),
			sRenderState(27, 1),
			sRenderState(19, 5),
			sRenderState(20, 6),
			sRenderState(c_renderStateAlphaInvScaled, 60),
		};
		static sRenderState s_morphUnit2States[3] = {
			sRenderState(141, 0),
			sRenderState(145, 0),
			sRenderState(24, 0, 0),
		};
		int id = GetMaterialId(&p_group->TextureBlends);
		material = AddMaterial(id);
		material->m_numPasses = 3;
		AddRenderStates(material, 0, s_morphPass0States, 0xc);
		AddRenderStates(material, 1, s_morphStage1StateBlock, 5);
		AddRenderStates(material, 2, s_morphUnit2States, 3);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(9, 0);
		material->m_Passes[2].m_DrawsGeometry = 0;
		int caps = g_display.AreCubeTexturesAvailable();
		if (caps == 0) {
			material->m_Passes[1].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 2);
		}
		else {
			material->m_Passes[1].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 3);
		}

		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeGloss) | (1 << tMapTypeReflect):
		if (p_nvidia == 1) {
			static sRenderState s_glossPass0Desc[47] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 4, 0),
				sRenderState(5, 2, 0),
				sRenderState(6, 0, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 7, 1),
				sRenderState(2, 19, 1),
				sRenderState(3, 3, 1),
				sRenderState(4, 7, 1),
				sRenderState(5, 19, 1),
				sRenderState(6, 3, 1),
				sRenderState(18, 2, 1),
				sRenderState(1, 4, 2),
				sRenderState(2, 2, 2),
				sRenderState(3, 2, 2),
				sRenderState(4, 4, 2),
				sRenderState(5, 3, 2),
				sRenderState(6, 3, 2),
				sRenderState(1, 2, 3),
				sRenderState(2, 34, 3),
				sRenderState(4, 2, 3),
				sRenderState(5, 3, 3),
				sRenderState(1, 4, 4),
				sRenderState(2, 1, 4),
				sRenderState(3, 0, 4),
				sRenderState(4, 4, 4),
				sRenderState(5, 1, 4),
				sRenderState(6, 0, 4),
				sRenderState(1, 7, 5),
				sRenderState(2, 0, 5),
				sRenderState(3, 0, 5),
				sRenderState(4, 7, 5),
				sRenderState(5, 3, 5),
				sRenderState(6, 3, 5),
				sRenderState(1, 4, 6),
				sRenderState(2, 3, 6),
				sRenderState(3, 3, 6),
				sRenderState(4, 4, 6),
				sRenderState(5, 3, 6),
				sRenderState(6, 3, 6),
				sRenderState(1, 2, 7),
				sRenderState(2, 3, 7),
				sRenderState(4, 2, 7),
				sRenderState(5, 3, 7),
				sRenderState(60, -1),
			};
			static sRenderState s_gloss1Init[1] = {
				sRenderState(24, 0, 1),
			};
			int id = GetMaterialId(&p_group->TextureBlends);
			material = AddMaterial(id);
			material->m_numPasses = 2;
			AddRenderStates(material, 0, s_glossPass0Desc, 0x2f);
			AddRenderStates(material, 1, s_gloss1Init, 1);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(9, 1);
			material->m_Passes[1].m_DrawsGeometry = 0;
			int caps = g_display.AreCubeTexturesAvailable();
			if (caps == 0) {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 2);
			}
			else {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 3);
			}

			return 1;
		}
		break;
	}

	return 0;
}

// The second builder (more map type combinations; see ConstructMainMaterial). The cases are in the
// original's declaration order, which fixes the statics' guard bits and atexit thunks.
// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4e4fd0
int cMaterialList::ConstructDualPassMaterial(cRenderGroup* p_group, int p_nvidia)
{
	sMaterial* material;
	sRenderStateNode* node;

	switch ((int) p_group->TextureBlends.Effects) {
	case (1 << tMapTypeBase) | (1 << tMapTypeAdd): {
		// UNSURE-NAME
		static sRenderState s_add0Values[9] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_addUnit1Setup[4] = {
			sRenderState(27, 1),
			sRenderState(15, 0),
			sRenderState(19, 2),
			sRenderState(20, 2),
		};
		material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
		material->m_numPasses = 2;
		AddRenderStates(material, 0, s_add0Values, 9);
		AddRenderStates(material, 1, s_addUnit1Setup, 4);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(4, 0);
		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeSubtract): {
		// UNSURE-NAME
		static sRenderState s_subtractPass0Nodes[8] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 2, 0),
			sRenderState(5, 2, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_subtractUnit1Settings[5] = {
			sRenderState(1, 2, 0),
			sRenderState(27, 1),
			sRenderState(15, 0),
			sRenderState(19, 1),
			sRenderState(20, 4),
		};
		material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
		material->m_numPasses = 2;
		AddRenderStates(material, 0, s_subtractPass0Nodes, 8);
		AddRenderStates(material, 1, s_subtractUnit1Settings, 5);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(8, 0);
		return ValidateNewMaterial(material, p_group, 0);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeModulate): {
		// UNSURE-NAME
		static sRenderState s_modulateStage0Program[7] = {
			sRenderState(1, 2, 0),
			sRenderState(2, 2, 0),
			sRenderState(4, 2, 0),
			sRenderState(5, 2, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_modulate1Config[7] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(27, 1),
			sRenderState(15, 0),
			sRenderState(19, 1),
			sRenderState(20, 3),
		};
		material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
		material->m_numPasses = 2;
		AddRenderStates(material, 0, s_modulateStage0Program, 7);
		AddRenderStates(material, 1, s_modulate1Config, 7);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(5, 0);
		return ValidateNewMaterial(material, p_group, 0);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeBump):
		return 0;
		{
			// UNREACHABLE; contents guessed. Nine dynamically initialised statics that only take guard bits and
			// inliner budget, so later constructors are called instead of expanded. Their count (guard bits) and
			// total size are evidenced: the original .bss has 106 unreferenced records in runs of 26, 5, 21, 11, 1,
			// 12, 5 and 25, and only 85 initialised elements here plus 21 after case 3 keep this function's code
			// (ilcost digest scan). Which runs hold two statics (UNSURE-SPLIT) is not known.
			static sRenderState s_bumpPass0Blend[25] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpStage1List[1] = {
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpStage1Ops[5] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bump1State[11] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpUnit0Ops[1] = {
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpPass2Source[12] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpLayer2State[5] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bumpPass3StateBlock[24] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_bump3Config[1] = {
				sRenderState(1, 1, 0),
			};
		}
	case (1 << tMapTypeBase) | (1 << tMapTypeReflect): {
		// UNSURE-NAME
		static sRenderState s_reflectUnit0Settings[9] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		// UNSURE-NAME
		static sRenderState s_reflectLayer1Array[4] = {
			sRenderState(27, 1),
			sRenderState(15, 0),
			sRenderState(19, 2),
			sRenderState(20, 2),
		};
		// UNSURE-NAME
		static sRenderState s_reflectLayer2Setup[1] = {
			sRenderState(24, 0, 0),
		};
		material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
		material->m_numPasses = 3;
		AddRenderStates(material, 0, s_reflectUnit0Settings, 9);
		AddRenderStates(material, 1, s_reflectLayer1Array, 4);
		AddRenderStates(material, 2, s_reflectLayer2Setup, 1);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(9, 0);
		material->m_Passes[2].m_DrawsGeometry = 0;
		if (g_display.AreCubeTexturesAvailable() == 0) {
			material->m_Passes[1].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 2);
		}
		else {
			material->m_Passes[1].PushTextureStageState(&m_Nodes[m_numNodes++], 0, 0x18, 3);
		}

		return ValidateNewMaterial(material, p_group, 1);
	}
	case (1 << tMapTypeBase) | (1 << tMapTypeGloss) | (1 << tMapTypeReflect):
		if (g_display.SupportsMultiTexture() == 1) {
			static sRenderState s_glossUnit0State[15] = {
				sRenderState(1, 4, 0),
				sRenderState(2, 2, 0),
				sRenderState(3, 0, 0),
				sRenderState(4, 2, 0),
				sRenderState(5, 2, 0),
				sRenderState(18, 2, 0),
				sRenderState(1, 18, 1),
				sRenderState(2, 2, 1),
				sRenderState(3, 1, 1),
				sRenderState(4, 3, 1),
				sRenderState(5, 2, 1),
				sRenderState(6, 1, 1),
				sRenderState(18, 2, 1),
				sRenderState(1, 1, 2),
				sRenderState(4, 1, 2),
			};
			static sRenderState s_gloss1Table[1] = {
				sRenderState(24, 0, 1),
			};
			material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
			material->m_numPasses = 2;
			AddRenderStates(material, 0, s_glossUnit0State, 0xf);
			AddRenderStates(material, 1, s_gloss1Table, 1);
			material->m_Passes[0].SetStageMapType(0, 0);
			material->m_Passes[0].SetStageMapType(9, 1);
			material->m_Passes[1].m_DrawsGeometry = 0;
			if (g_display.AreCubeTexturesAvailable() == 0) {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 2);
			}
			else {
				material->m_Passes[0].PushTextureStageState(&m_Nodes[m_numNodes++], 1, 0x18, 3);
			}

			return ValidateNewMaterial(material, p_group, 0);
		}
	case (1 << tMapTypeBase) | (1 << tMapTypeSpecular): {
		static sRenderState s_specular0Setup[9] = {
			sRenderState(1, 4, 0),
			sRenderState(2, 2, 0),
			sRenderState(3, 0, 0),
			sRenderState(4, 4, 0),
			sRenderState(5, 2, 0),
			sRenderState(6, 0, 0),
			sRenderState(18, 2, 0),
			sRenderState(1, 1, 1),
			sRenderState(4, 1, 1),
		};
		static sRenderState s_specularUnit1Tss[5] = {
			sRenderState(24, 2, 0),
			sRenderState(27, 1),
			sRenderState(15, 0),
			sRenderState(19, 2),
			sRenderState(20, 2),
		};
		static sRenderState s_specularPass2Desc[1] = {
			sRenderState(24, 0, 0),
		};
		material = AddMaterial(GetMaterialId(&p_group->TextureBlends));
		material->m_numPasses = 3;
		AddRenderStates(material, 0, s_specular0Setup, 9);
		AddRenderStates(material, 1, s_specularUnit1Tss, 5);
		AddRenderStates(material, 2, s_specularPass2Desc, 1);
		material->m_Passes[0].SetStageMapType(0, 0);
		material->m_Passes[1].SetStageMapType(1, 0);
		material->m_Passes[2].m_DrawsGeometry = 0;
		return ValidateNewMaterial(material, p_group, 1);
		{
			// UNREACHABLE STAND-IN; contents guessed. The original .bss run of 21 unreferenced records, as 20 + 1 like the
			// other nvidia cases: a 25th static gives the fourth guard, the 8 bytes before 0x67dd00. Its size is
			// fixed by the budget (see the block above): only a static after the last case, past the last inline decision,
			// adds IL without inline charges.
			static sRenderState s_nvidiaUnit0State[20] = {
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
				sRenderState(1, 1, 0),
			};
			static sRenderState s_nvidiaLayer1State[1] = {
				sRenderState(1, 1, 0),
			};
		}
	}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4e5e70
void sRenderPass::PushTextureStageState(sRenderStateNode* p_node, int p_stage, int p_state, int p_value)
{
	p_node->m_State.m_State = p_state;
	p_node->m_State.m_Stage = p_stage;
	p_node->m_State.m_Type = 1;
	p_node->m_State.m_Value = p_value;
	PushState(p_node);
}

// FUNCTION: LEGORACERS2 0x4e5ea0
void sRenderPass::PushState(sRenderStateNode* p_node)
{
	p_node->m_pNext = m_pHead;
	m_pHead = p_node;
}

// FUNCTION: LEGORACERS2 0x4e5eb0
void cMaterialList::AddRenderStates(sMaterial* p_material, int p_pass, const sRenderState* p_states, int p_count)
{
	sRenderPass* pass = &p_material->m_Passes[p_pass];
	for (int i = 0; i < p_count; i++, p_states++) {
		sRenderState* state = &m_Nodes[m_numNodes].m_State;
		state->m_Type = p_states->m_Type;
		state->m_State = p_states->m_State;
		state->m_Value = p_states->m_Value;
		state->m_Stage = p_states->m_Stage;
		pass->PushState(&m_Nodes[m_numNodes++]);
	}
}

// FUNCTION: LEGORACERS2 0x4e5f30
int cMaterialList::ValidateNewMaterial(sMaterial* p_material, cRenderGroup* p_group, int p_flag)
{
	if (!g_display.ValidateMaterial(p_material, p_group, p_flag)) {
		m_numMaterials = m_SavedNumMaterials;
		m_numNodes = m_SavedNumNodes;
		m_Index[p_group->TextureBlends.Effects] = 0xff;
		return 0;
	}

	return 1;
}

// Validates a material on the device: sets the passes up for a test triangle list and asks Direct3D whether it
// can render it (ValidateDevice), falling back to point mip filtering if it cannot. Returns 0 when the device
// cannot do the material. With p_flag 1 nothing is tested.
// FUNCTION: LEGORACERS2 0x4e5f90
int cDisplay::ValidateMaterial(sMaterial* p_material, cRenderGroup* p_group, int p_flag)
{
	int result;
	if (p_flag == 1) {
		return 1;
	}
	{
		cTextureBlends* tex = &p_group->TextureBlends;
		cD3DVertexBuffer* source = (cD3DVertexBuffer*) p_group->pVertexBuffer;
		result = 1;
		gfx::VertexBuffer* vertexBuffer;
		gfx::IndexBuffer* indexBuffer;
		gfx::Texture* saved[4]; // 4 in the original (frame 0x64); more entries would overrun it
		DWORD validatePasses;
		D3DMATERIAL8 d3dMaterial;
		int i;

		ResetStates();

		// stored per colour as b, g, r, a
		d3dMaterial.Ambient.b = 0.5f;
		d3dMaterial.Ambient.g = 0.5f;
		d3dMaterial.Ambient.r = 0.5f;
		d3dMaterial.Ambient.a = 0.5f;
		d3dMaterial.Diffuse.b = 1.0f;
		d3dMaterial.Diffuse.g = 1.0f;
		d3dMaterial.Diffuse.r = 1.0f;
		d3dMaterial.Diffuse.a = 0.5f;
		d3dMaterial.Emissive.b = 0.1f;
		d3dMaterial.Emissive.g = 0.1f;
		d3dMaterial.Emissive.r = 0.1f;
		d3dMaterial.Emissive.a = 0.5f;
		d3dMaterial.Specular.b = 0.2f;
		d3dMaterial.Specular.g = 0.2f;
		d3dMaterial.Specular.r = 0.2f;
		d3dMaterial.Specular.a = 0.5f;
		d3dMaterial.Power = 0.3f;
		gfx::GetDevice()->SetMaterial(&d3dMaterial);

		int fvf = source->m_pEntry->m_Fvf;
		gfx::GetDevice()->CreateVertexBuffer(source->GetVertexSize() * 3, 8, fvf, D3DPOOL_DEFAULT, &vertexBuffer);
		gfx::GetDevice()->CreateIndexBuffer(6, 8, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &indexBuffer);

		int shader = source->m_pEntry->m_Fvf;
		int stride = source->GetVertexSize();
		if (vertexBuffer == 0) {
			m_StreamSource = 0;
			if (m_VertexShader != shader) {
				m_VertexShader = shader;
				gfx::GetDevice()->SetVertexShader(shader);
			}
		} else if ((gfx::VertexBuffer*) m_StreamSource != vertexBuffer) {
			m_StreamSource = (intptr_t) vertexBuffer; // PORT
			gfx::GetDevice()->SetStreamSource(0, vertexBuffer, stride);
			if (m_VertexShader != shader) {
				m_VertexShader = shader;
				gfx::GetDevice()->SetVertexShader(shader);
			}
		}
		gfx::GetDevice()->SetIndices(indexBuffer, 0);

		for (i = 0; i < tex->NumEffects; i++) {
			if (tex->Blends[i].TextureIndex != -1) {
				cTexture* texture = &m_Textures[m_TextureRedirection[tex->Blends[i].TextureIndex]];
				saved[i] = texture->D3dTextures[1];
				if (saved[i] == 0) {
					CreateVideoTexture(texture);
					texture->UpdateVideoTexture();
				}
			}
		}

		int pass = 1;
		int valid = m_MaterialList.ApplyMaterialPass(tex, 0);
		while (valid == 1) {
			if (CheckDeviceResult(gfx::GetDevice()->ValidateDevice(&validatePasses)) != 0) {
				for (i = 0; i < p_material->m_numPasses; i++) {
					p_material->m_Passes[i].UsePointMipFilter();
				}
				if (CheckDeviceResult(gfx::GetDevice()->ValidateDevice(&validatePasses)) != 0) {
					ResetStates();
					result = 0;
					break;
				}
			}
			valid = m_MaterialList.ApplyMaterialPass(tex, pass++);
		}

		for (i = tex->NumEffects - 1; i >= 0; i--) {
			if (tex->Blends[i].TextureIndex != -1 && saved[i] == 0) {
				m_Textures[m_TextureRedirection[tex->Blends[i].TextureIndex]].ReleaseSystemCopy();
			}
		}

		gfx::GetDevice()->ReleaseIndexBuffer(indexBuffer);
		gfx::GetDevice()->ReleaseVertexBuffer(vertexBuffer);
		m_StreamSource = 0;
		if (m_VertexShader != (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)) {
			m_VertexShader = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;
			gfx::GetDevice()->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
		}
		gfx::GetDevice()->SetIndices(0, 0);
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4e6360
void cMaterialList::AliasMaterial(int p_id, int p_other)
{
	m_Index[p_id] = m_Index[p_other];
}

// FUNCTION: LEGORACERS2 0x4e6380
int cDisplay::SupportsDotProduct3()
{
	return m_MaterialList.IsTextureOpSupported(0x18);
}

