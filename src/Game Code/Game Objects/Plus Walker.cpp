#include "Game Code/Game Objects/Plus Walker.h"

#include "Engine/Core/Description Init.h"
#include "Engine/Core/Text Case.h"
#include "Engine/Animation/skeleton.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scSphere.h"
#include "Engine/Render/Models.h"

#define WALKER_DESC(var, dir, file)                                                                                     \
	static sInitSkeleton var = sInitSkeleton(                                                                          \
		sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("BIG STOMPY MECH RACER"), \
							  &String24("")),                                                                          \
			sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),      \
								   0.5f, 0.2f, 0),                                                                     \
				2000.0f, MatDiag(0.005f, 0.005f, 0.005f)),                                                             \
			"game data\\animation\\" dir "\\" file ".md2", 1),                                                         \
		"game data\\animation\\" dir "\\" file ".bsb", "game data\\animation\\" dir "\\" file ".skn")

WALKER_DESC(s_redMech, "red_mech", "redmech");
WALKER_DESC(s_hopper, "hopper", "hopper");
WALKER_DESC(s_beast, "beige_beast", "beige");

#define MARS "game data\\sounds\\mars\\"

static const PlusWalker::sModel s_models[] = {
	{"redmech", &s_redMech, 0, 0.4f, 45.0f, 1.8f, 14.0f, 1.0f,
		{MARS "bluemech\\foot.vag", MARS "bluemech\\pressure.vag", MARS "bluemech\\turner.vag",
			MARS "bluemech\\foot.vag", MARS "bluemech\\pressure.vag", MARS "bluemech\\turner.vag"},
		6, {0.0f, 2.0f, 5.0f, 15.0f, 17.0f, 20.0f}},
	{"hopper", &s_hopper, 0, 0.8f, 45.0f, 1.8f, 12.0f, 1.0f,
		{MARS "froghop.vag", MARS "frogfoot.vag", MARS "froghop.vag", MARS "frogfoot.vag", MARS "froghop.vag",
			MARS "frogfoot.vag"},
		2, {16.0f, 30.0f}},
	{"beast", &s_beast, 1, 0.28f, 45.0f, 3.0f, 15.0f, 1.0f,
		{MARS "scorleg.vag", MARS "bluemech\\foot.vag", MARS "scorleg.vag", MARS "bluemech\\foot.vag",
			MARS "scorleg.vag", MARS "bluemech\\foot.vag"},
		4, {1.0f, 40.0f, 51.0f, 90.0f}},
};

const PlusWalker::sModel* PlusWalker::Selected = 0;
const cSkeleton* PlusWalker::Turned = 0;
const cGeneralMobile* PlusWalker::Body = 0;

static void Scale(Vector& p_v, float p_s)
{
	p_v.x *= p_s;
	p_v.y *= p_s;
	p_v.z *= p_s;
}

static void ScaleShell(cCollisionShell* p_shell, float p_s)
{
	scShape& shape = p_shell->m_Shape;
	for (int i = 0; i < shape.m_numSpheres; i++) {
		Scale(shape.m_pSpheres[i].m_Centre, p_s);
		shape.m_pSpheres[i].m_Radius *= p_s;
		shape.m_pSpheres[i].m_RadiusSq *= p_s * p_s;
	}
	for (int j = 0; j < shape.m_numBoxes; j++) {
		Scale(shape.m_pBoxes[j].m_Centre, p_s);
		Scale(shape.m_pBoxes[j].m_Half, p_s);
	}
	p_shell->m_Bounds.m_Radius *= p_s;
	Scale(p_shell->m_Bounds.m_Min, p_s);
	Scale(p_shell->m_Bounds.m_Max, p_s);
	scChilds& childs = p_shell->m_Childs;
	for (int c = 0; c < childs.m_numChildren; c++) {
		Scale(childs.m_pPhysics[c].m_Pos, p_s);
	}
	for (int k = 0; k < childs.m_numShells; k++) {
		ScaleShell(childs.m_ppShells[k], p_s);
	}
}

void PlusWalker::ScaleModel(cModel* p_model, float p_scale)
{
	if (p_scale == 1.0f) {
		return;
	}
	p_model->Radius *= p_scale;
	cBoundingBox* box = p_model->pBoundingBox;
	if (box) {
		for (int i = 0; i < 8; i++) {
			Scale(box->Corners[i], p_scale);
		}
		Scale(box->Centre, p_scale);
		box->Radius *= p_scale;
	}
	cRenderSkin* skin = p_model->pRenderSkin;
	if (skin) {
		sSkinVertex* vertex = (sSkinVertex*) skin->m_pBlend;
		for (int v = 0; v < skin->m_numBlendVertices; v++, vertex++) {
			sSkinInfluence* influence = &vertex->m_Inf[0];
			for (int k = 0; k < vertex->m_Count; k++, influence++) {
				influence->m_X *= p_scale;
				influence->m_Y *= p_scale;
				influence->m_Z *= p_scale;
			}
		}
	}
	if (p_model->pCollData) {
		ScaleShell(p_model->pCollData, p_scale);
	}
}

void PlusWalker::ScaleBones(cSkeleton* p_skeleton, float p_scale)
{
	for (int i = 0; i < p_skeleton->m_numBones; i++) {
		Scale(p_skeleton->m_pBones[i].m_Offset, p_scale);
	}
	p_skeleton->RefreshSkeletonForNewFrame();
}

void PlusWalker::Select(const char* p_name)
{
	Selected = 0;
	Turned = 0;
	Body = 0;
	for (int i = 0; p_name && i < 3; i++) {
		if (StrCompareNoCase(p_name, s_models[i].m_Name) == 0) {
			Selected = &s_models[i];
		}
	}
}
