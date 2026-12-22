#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/CDF MiniFigs.h"

#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"

// Static initialisers: 0x43c3a0/0x43c3b0 (2 pi, maths.h), 0x43c3c0/0x43c3d0, 0x43c3e0/0x43c3f0,
// 0x43c410/0x43c420 (Game Statics.h), 0x43c440/0x43c450 (fig_init), 0x43c580/0x43c590 (factory).

// The object description of a cLegoMiniFig as the factory receives it: the object head, then these in place of the
// placement. UNSURE-NAME
struct sMiniFigParams : public sInitCObject {
	int m_character; // 0x34 index into MiniFigCharacters
	Vector m_StartPos; // 0x38
	Quaternion m_StartRot; // 0x44
};

// GLOBAL: LEGORACERS2 0x541f10
char* MiniFigCharacters[] = {
	"alexis sanister",
	"rocket racer",
	"postman",
	"fireman",
	"policeman",
	"doctor",
	"nurse",
	"fisherman",
	"workman1",
	"workman2",
	"workman3",
	"lighthouse keeper",
	"Jan",
	"Gillian",
	"Suzie",
	"Steve",
	"generic male1",
	"generic male2",
	"generic male3",
	"generic female1",
	"generic female2",
	"generic female3",
	"coastguard",
	"bb",
	"doc",
	"foreman",
	"eskimo1",
	"eskimo2",
	"ross",
	"crystal",
	"arctic doc",
	"cosmo",
	"sparky",
	"slyboots",
	"achu",
	"tribesman1",
	"tribesman2",
	"alexis sanister",
	"mike",
	"professor",
	"johnny thunder",
	"pippin",
	"altair",
	"antares",
	"cassiopeia",
	"rigel",
	"scientist",
	"vega",
	"beige racer",
	"green racer",
	"halloween",
	"lightor",
	"warrior",
	"xmas1",
	"xmas2",
};

// GLOBAL: LEGORACERS2 0x56cc30
sInitLegoMiniFig fig_init(0, 6, 0, 0, 0, NoName);

// FUNCTION: LEGORACERS2 0x43c470
cObject* cRegisterMiniFig::MakeGameObj(int p_unused, void* p_desc)
{
	int result;
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	char* name = MiniFigCharacters[((sMiniFigParams*) p_desc)->m_character];

	unsigned char layer = ((sMiniFigParams*) p_desc)->State.LayerNumber;
	fig_init.State.LayerNumber = layer;
	fig_init.m_SkeletonName = ((sMiniFigParams*) p_desc)->ObjName;
	fig_init.m_HeadID = db->GetHeadID(name, result);
	fig_init.m_TorsoID = db->GetTorsoID(name, result);

	if (result == 0) {
		fig_init.m_FaceID = fig_init.m_HeadID;
		fig_init.m_LegsID = db->GetLegsID(name);
	}
	else {
		fig_init.m_FaceID = result == 1 ? -1 : -2;
	}

	cLegoMiniFig* fig = new cLegoMiniFig(fig_init);
	sMiniFigParams* params = (sMiniFigParams*) p_desc;
	(Vector&) fig->m_StartPos = params->m_StartPos;
	(Quaternion&) fig->m_StartRot = params->m_StartRot;
	return fig;
}

// GLOBAL: LEGORACERS2 0x56ccb0
cRegisterMiniFig theMiniFigRegistration = cRegisterMiniFig("cMiniFig");

// GLOBAL: LEGORACERS2 0x541fec
cObjectFactory* pRegisterMiniFig = &theMiniFigRegistration;
