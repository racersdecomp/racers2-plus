#ifndef RENDERSTATE_H
#define RENDERSTATE_H

#include "Engine/Render/Texture Blend.h"

// Materials as lists of Direct3D 8 state assignments: cMaterialList holds one sMaterial per texture-layer
// combination (map type mask), each with up to four passes. All struct and class names here are guesses.

// Where a render state's value comes from when it is computed as the pass is applied (sRenderState::m_type;
// see sRenderPass::Apply): 2 and 3 read cDisplay::GetTextureFactor / GetInverseTextureFactor; the alpha sources give opaque
// white with the alpha of cDisplay::m_drawMaterial.Ambient (4), that alpha scaled by m_customAlpha (5) or by
// 1 - m_customAlpha (6). Names are ours.
enum eRenderStateSource {
	c_renderStateSource2 = 2,
	c_renderStateSource3 = 3,
	c_renderStateAlpha = 4,
	c_renderStateAlphaScaled = 5,
	c_renderStateAlphaInvScaled = 6
};

// One state assignment: SetRenderState (D3DRENDERSTATETYPE) or SetTextureStageState (D3DTEXTURESTAGESTATETYPE).
// SIZE 0x10
struct sRenderState {
	sRenderState() : m_Type(7) {} // the state of a fresh list node (0x4abea0)
	// Inline; out-of-line copy where the inliner budget runs out.
	// FUNCTION: LEGORACERS2 0x4e4e60
	sRenderState(int p_state, int p_value) // render state
	{
		m_Type = 0;
		m_State = p_state;
		m_Value = p_value;
	}

	// FUNCTION: LEGORACERS2 0x4e4e80
	sRenderState(int p_state, int p_value, int p_stage) // texture stage state
	{
		m_Type = 1;
		m_State = p_state;
		m_Value = p_value;
		m_Stage = p_stage;
	}

	// A render state whose value is computed when the pass is applied (see eRenderStateSource); m_value is not
	// stored.
	sRenderState(eRenderStateSource p_source, int p_state)
	{
		m_Type = p_source;
		m_State = p_state;
	}


	int m_Type;  // 0x00 0 = render state, 1 = texture stage state
	int m_State; // 0x04
	int m_Value; // 0x08
	int m_Stage; // 0x0c texture stage, type 1 only
};

// SIZE 0x14
struct sRenderStateNode {
	sRenderStateNode(); // inline, defined in D3D Renderer Setup.cpp (0x4abea0)

	sRenderState m_State;     // 0x00
	sRenderStateNode* m_pNext; // 0x10
};

struct cTextureBlends;

// SIZE 0x30
struct sRenderPass {
	// Records the map type bound to a texture stage. Inline; out-of-line copy where the inliner budget runs out.
	// FUNCTION: LEGORACERS2 0x4e4ea0
	void SetStageMapType(int p_mapType, int p_stage)
	{
		m_StageMapTypes[p_stage] = p_mapType;
		if (m_maxIndex < p_stage) {
			m_maxIndex = p_stage;
		}
	}

	void PushTextureStageState(sRenderStateNode* p_node, int p_stage, int p_state, int p_value);
	void PushState(sRenderStateNode* p_node); // push front
	void UsePointMipFilter();                 // sets every D3DTSS_MIPFILTER assignment to D3DTEXF_POINT
	int Apply(cTextureBlends* p_tex);         // sets the states and textures; returns m_drawsGeometry

	int m_StageMapTypes[8];    // 0x00 index = texture stage, value = map type of the layer to bind; -1 = none
	sRenderStateNode* m_pHead;  // 0x20
	int m_NodeCount;             // 0x24 UNSURE-NAME
	int m_maxIndex;            // 0x28 highest stage set in m_stageMapTypes
	int m_DrawsGeometry;       // 0x2c 1 = draw the geometry after Apply; 0 = state-only pass
};

// SIZE 0xc4
struct sMaterial {
	sMaterial(); // 0x4abeb0: called by the display constructor

	sRenderPass m_Passes[4]; // 0x00
	int m_numPasses;         // 0xc0
};

// Entry of the tier table at 0x3490.
struct sMaterialTier {
	int m_Enabled;   // 0x00
	int m_Priority;  // 0x04
};

// Entry of the texture stage setups at 0x34e0.
struct sMaterialSlot {
	int m_Op1;       // 0x00 D3DTEXTUREOP that has to be supported
	int m_A;         // 0x04
	int m_B;         // 0x08
	int m_Op2;       // 0x0c second D3DTEXTUREOP that has to be supported
	int m_C;         // 0x10
	int m_D;         // 0x14
	int m_E;         // 0x18
};

// The materials, built on demand per map type mask, and the device capability tables behind the choice.
// Member of cDisplay at 0x25148.
// SIZE 0x3620
class cMaterialList {
public:
	// Init-list form: the counts are stored before m_TextureBlends is constructed.
	cMaterialList() : m_numMaterials(0), m_numNodes(0) {}

	void InitializeTables(); // clears the index table and fills the tier and stage setup tables
	unsigned int DropTopTierMapType(unsigned int p_mask); // removes the highest-priority map type in the mask
	int IsTextureOpSupported(int p_type);                 // D3DTEXTUREOP against the adapter's TextureOpCaps
	int IsStageSetupSupported(int p_slot);                // both ops of m_slots[p_slot]
	int ApplyMaterialPass(cTextureBlends* p_tex, int p_pass);
	sMaterial* FindMaterial(int p_id);
	sMaterial* AddMaterial(int p_id);
	int ConstructMainMaterial(cRenderGroup* p_group, int p_nvidia); // UNSURE-NAME
	int ConstructDualPassMaterial(cRenderGroup* p_group, int p_nvidia);  // UNSURE-NAME
	void AddRenderStates(sMaterial* p_material, int p_pass, const sRenderState* p_states, int p_count);
	int ValidateNewMaterial(sMaterial* p_material, cRenderGroup* p_group, int p_flag); // rolls back on failure
	void AliasMaterial(int p_id, int p_other); // makes mask p_id use p_other's material

	sMaterial m_Materials[32];       // 0x0000
	sRenderStateNode m_Nodes[256];   // 0x1880
	unsigned char m_Index[0x800];    // 0x2c80 id -> material, 0xff when none
	int m_numMaterials;              // 0x3480
	int m_numNodes;                  // 0x3484
	int m_SavedNumMaterials;         // 0x3488
	int m_SavedNumNodes;             // 0x348c
	sMaterialTier m_Tiers[10];       // 0x3490
	sMaterialSlot m_Slots[9];        // 0x34e0
	char m_SlotPadding[0x35f8 - 0x35dc]; // 0x35dc UNSURE-NAME
	cTextureBlends m_TextureBlends;    // 0x35f8 (its constructor 0x479490 is called from cDisplay's). UNSURE-NAME
};

#endif // RENDERSTATE_H
