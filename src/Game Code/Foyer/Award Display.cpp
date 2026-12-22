#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Foyer/Award Display.h"
#include "Engine/Objects/GenMobile.h"
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Terrain/Terrain.h"

// Static initialisers: 0x439070/0x439080 (2 pi, from maths.h), 0x439090/0x4390a0 and
// 0x4390c0/0x4390d0 (the two values below), 0x4390f0/0x439100 (the factory).

// GLOBAL: LEGORACERS2 0x56c2f0
cRegisterAwardDisplay RegisterAwardDisplay = cRegisterAwardDisplay("cAwardDisplay");

// GLOBAL: LEGORACERS2 0x541b64
cObjectFactory* pRegisterAwardDisplay = &RegisterAwardDisplay;

// cAwardDisplay::`scalar deleting destructor' (0x4391c0) is an ICF fold group: paired through the fold pin in
// third_party/strmbase/library_folds.txt (tools/foldsyms.py), whichever copy the linker keeps.

// 0x4391b0 cAwardDisplay::GetObjectSize is in-class (header).

// FUNCTION: LEGORACERS2 0x4391e0
void cAwardDisplay::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_pModel1 = cModel::Read(m_Name1.Name, 1, 0, 0);
		m_pModel2 = cModel::Read(m_Name2.Name, 1, 0, 0);
	}

	cGeneralStatic::InitialiseObject();

	if (IsAwardOn()) {
		m_AwardShown = 1;
		pRenderObject->pModel = m_pModel2;
	}
}

// FUNCTION: LEGORACERS2 0x439250
void cAwardDisplay::ShutDownObject()
{
	pRenderObject->pModel = m_pModel1;
	cGeneralStatic::ShutDownObject(); // folded with cGeneralMobile::ShutDownObject at 0x4bcef0
	ModelTracker.DeleteModel(m_pModel2);
	ModelTracker.DeleteModel(m_pModel1);
}

// FUNCTION: LEGORACERS2 0x439290
int cAwardDisplay::UpdateObject(float p_time)
{
	int result = 0;

	if (m_AwardShown == 0 && IsAwardOn()) {
		result = 1;
		m_AwardShown = result;
		pRenderObject->pModel = m_pModel2;
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x4392d0
int cAwardDisplay::IsAwardOn()
{
	cGoldenBrickAwards first = gTheGameManager.pStoryManager->m_Unlocks;

	switch (m_Type) {
	case 0:
	case 1:
	case 2:
	case 3:
		return first.HasGoldenBrickRace(gpRaceData->WorldID, m_Type + 1);
	case 4:
	case 5:
	case 6:
		return first.HasGoldenBrickHidden(gpRaceData->WorldID, m_Type - 4);
	case 7:
		break;
	default:
		return 0;
	}

	if (gpRaceData->WorldID == tWorldXalax) {
		return gTheGameManager.pStoryManager->m_XalaxBossBeaten;
	}

	return gTheGameManager.pStoryManager->m_Medals.HasCarUpgradeForWorld(gpRaceData->WorldID);
}
