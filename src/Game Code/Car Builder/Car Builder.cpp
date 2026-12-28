#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Car Builder/Car Builder.h"
#include "Game Code/Game Objects/Game Statics.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Misc.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Game Code/Bricks/Brick Builder.h"

#include <stdio.h>
#include <math.h>
#include "Engine/Render/Lighting.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Overlay.h"

#include "Game Code/Bricks/Brick Builder.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Engine/Sound/PC Sound Engine.h"

#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "port/lobby.h" // PLUS
#include "Game Code/Game Control/Story Control.h" // PLUS
#include "Game Code/Car Builder/Car Builder Entry.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Overlay/Text Box.h"
#include "Game Code/NPC/NPC Text.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Car Builder/Car Builder Menu.h"
#include "Game Code/Car Builder/Car Builder Overlays.h"
#include "Game Code/Front End/Plus Cheats.h" // PLUS



// Compilation unit 0x4663c0 - 0x46a240: the car builder front-end screen ("Stored wheel models for car builder", "Game Data\Frontend\Ch Builder Bits\blue_peg_tile.tga").
//
// The unit starts with dynamic initialisers: each global with a constructor / non-constant
// initialiser has its own 5-byte jmp thunk (0x4663c0, 0x4663e0, ...) and initialiser (not annotated
// here, listed next to the global). 0x4663d0 is this unit's TWOPI copy (0x5714d4).

// Constants of this unit (.rdata, loaded rather than folded).
// GLOBAL: LEGORACERS2 0x5327b0
const float g_cbPreviewX = 0.015f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327b4
const float g_cbPreviewY = 0.315f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327b8
const float g_cbPreviewWidth = 0.585f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327bc
const float g_cbPreviewHeight = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327c0
const float g_cb3DViewX = 0.615f; // second view rectangle x (screen fraction). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327c4
const float g_cb3DViewY = 0.36f; // second view rectangle y (screen fraction). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327c8
const float g_cb3DViewWidth = 0.365f; // second view rectangle width (screen fraction). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5327cc
const float g_cb3DViewHeight = 0.455f; // UNSURE-NAME

// Float pairs (size, offset) per car.
// GLOBAL: LEGORACERS2 0x5327d0
extern const float CarDisplayInfo[76] = {
	1.2f, 0.0f, 1.0f, 0.5f, 1.0f, 0.7f, 1.4f, 0.2f,
	0.9f, 0.0f, 1.0f, 0.0f, 0.9f, 1.2f, 1.3f, 0.5f,
	1.3f, 0.2f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.6f,
	1.0f, 0.6f, 0.9f, 0.0f, 0.9f, 1.8f, 1.3f, 0.2f,
	1.3f, 0.3f, 1.3f, 0.4f, 1.0f, 0.4f, 1.0f, 0.0f,
	1.1f, 0.5f, 1.1f, 1.0f, 1.0f, 0.0f, 1.4f, 0.2f,
	1.5f, 0.5f, 1.2f, 0.2f, 1.2f, 0.0f, 1.1f, -0.3f,
	1.5f, 0.0f, 1.2f, 0.3f, 1.2f, 0.4f, 1.3f, 0.8f,
	1.2f, 0.5f, 1.1f, -0.1f, 1.1f, 0.2f, 1.1f, 0.1f,
	1.0f, 0.3f, 0.8f, -0.4f,
};

// 0x5328f8 / 0x5328fc (0.8f, -0.4f) are entries 74 / 75 of the table above (index 0x25 of the
// GLOBAL: LEGORACERS2 0x532900
const float g_cbTitleY = 0.009f; // y of the first heading. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532904
const float g_cbSubtitleY = 0.055f; // y of the second heading. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532908
const float g_cbSubtitleX = 0.9f; // x of the second heading. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53290c
const float g_cbTitleMinMargin = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532910
const float g_cbTextShadowOffset = 0.005f; // offset of a heading's shadow text. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532914
const float g_cbTextScale = 0.71428573f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532918
const float g_cbCounterScale = 0.3f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53291c
const float g_cbPreviewFov = 15.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532920
const float g_cb3DViewFov = 15.0f; // UNSURE-NAME
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532924
const float g_carBuilderOrbitRadius = 30.0f;
// GLOBAL: LEGORACERS2 0x532928
const float g_cbBackTimeLimit = 20.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53292c
const float g_cbFinishTime = 5.0f; // UNSURE-NAME

// 0x532984 (6.0) is shared with other units: used as a literal.
// 0x532988 (1 / 2.2) and 0x53298c (2.2) are literals in UpdateCameras.

// The table's constructors are inline: the initialiser (0x466470) expands the first entries and calls the
// out-of-line copies (0x404100, 0x467380) once the compiler's inline budget runs out.
// FUNCTION: LEGORACERS2 0x467380
inline sCarBuilderEntry::sCarBuilderEntry(int p_type, const Vector& p_a, const Vector& p_b, const Vector& p_c)
	: m_Type(p_type), m_A(p_a), m_B(p_b), m_C(p_c)
{
}

// 0x466470: the dynamic initialiser of the wheel placement table, one entry per chassis of
// ChassisNames (41): the wheel model index (gLegoWheelModelFileNames), the wheel offset (m_a: x, y, z) and the
// half extents of the wheel box (m_b.x, m_b.z). The last entry keeps the default constructor.
// GLOBAL: LEGORACERS2 0x570e08
sCarBuilderEntry WheelData[41] = {
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.2f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.1f, 0.0f), Vector(0.8f, 0.0f, 2.0f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.0f), Vector(1.4f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(9, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
	sCarBuilderEntry(11, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.0f), Vector(0.9f, 0.0f, 1.0f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
	sCarBuilderEntry(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
	sCarBuilderEntry(11, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
	sCarBuilderEntry(10, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
	sCarBuilderEntry(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.2f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.2f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(12, Vector(0.0f, 0.0f, 0.0f), Vector(1.6f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.2f, 0.5f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.1f, 0.1f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.0f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(12, Vector(0.0f, 0.0f, 0.0f), Vector(1.6f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
	sCarBuilderEntry(1, Vector(0.0f, 0.1f, 0.0f), Vector(1.0f, 0.0f, 2.2f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, -0.05f, 0.2f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.4f), Vector(0.8f, 0.0f, 1.1f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.1f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
	sCarBuilderEntry(2, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(6, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(3, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(7, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(4, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(8, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
	sCarBuilderEntry(5, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, 0.1f, 0.0f)),
	sCarBuilderEntry(0, Vector(0.0f, 0.0f, -0.825f), Vector(1.1f, 0.0f, 1.275f), Vector(0.0f, 0.0f, 0.0f))
};

// FUNCTION: LEGORACERS2 0x4673e0
sCarBuilderEntry::sCarBuilderEntry()
{
	m_Type = 0;
	m_A.x = 0;
	m_A.y = 0;
	m_A.z = 0;
	m_B.x = 0;
	m_B.y = 0;
	m_B.z = 0;
	m_C.x = 0;
	m_C.y = 0;
	m_C.z = 0;
}

// 0x467420
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x571480
float g_maxCarModelSize = g_cbSubtitleX - 0.05f;

// 0x467450
// GLOBAL: LEGORACERS2 0x5715e0
const sPoint CarBuilderString3DPos = sPoint(g_cb3DViewX + g_cb3DViewWidth, g_cb3DViewY - 0.08f);

// 0x467490
// GLOBAL: LEGORACERS2 0x571608
const sPoint CarBuilderStringBricksLeftPos = sPoint(0.08f, 0.845f);

// 0x4674c0
// GLOBAL: LEGORACERS2 0x5715f8
const Vector NowhereVec(10000.0f, 10000.0f, 10000.0f);

// 0x4674f0
// GLOBAL: LEGORACERS2 0x571498
const Vector CarBuilderCarPosition(0.0f, -10.0f, 10.0f);

// 0x467520
// GLOBAL: LEGORACERS2 0x5714a8
sBCDGridVector CarBuilderGridSize(10, 27, 17);

// 0x467550
// GLOBAL: LEGORACERS2 0x571610
sBCDGridVector CarBuilderGridCentre(5, 0, 8);

// 0x467580
// GLOBAL: LEGORACERS2 0x571488
const Vector TopDownCameraOffset = Vector(0.0f, 34.0f, 0.0f);

// 0x4675b0
// GLOBAL: LEGORACERS2 0x5715c0
const Vector TopDownCameraLookOffsetBuild = Vector(-0.2f, 0.0f, 0.4f);

// 0x4675e0
// GLOBAL: LEGORACERS2 0x571470
const Vector TopDownCameraLookOffsetDisplay(0.0f, 0.0f, 0.0f);

// 0x467610
// GLOBAL: LEGORACERS2 0x5714b8
const Vector TopDownCameraUpDir = Vector(-1.0f, 0.0f, 0.0f);

// 0x467640
// GLOBAL: LEGORACERS2 0x5714d8
const Vector ThreeDCameraCircleCentre(0.0f, 5.0f, 0.0f);

// 0x467670
// GLOBAL: LEGORACERS2 0x5714c8
const Vector ThreeDCameraTargetOffset(0.0f, 2.0f, 0.0f);

// 0x4676a0
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5715b8
float CarBuilderAngleStep = g_pi * 0.2f;

// 0x4676d0
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5714ac
float g_displayTiltAngle = g_pi * 0.1f;

// 0x467700
// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5715f4
float g_modelRotationSpeed = g_pi * 4.0f;

// 0x467730
// GLOBAL: LEGORACERS2 0x5715d0
const Vector ThreeDCameraUpDir(0.0f, 1.0f, 0.0f);

// 0x467760
// GLOBAL: LEGORACERS2 0x5715e8
const Vector CarDisplayCarPosition(0.0f, 1000.0f, -2000.0f);

// 0x467790
// GLOBAL: LEGORACERS2 0x5714b0
cRGBA CarBuilderAmbLightCol(100, 100, 100, 255);

// The three directional lights of the car builder scene (Lighting.h sLightInit). The original builds each
// colour and the direction as a by-value temporary (stack stores, then copies: 0x4677c0).

// 0x4677c0: the dynamic initialiser of the three lights of the car builder scene.
// GLOBAL: LEGORACERS2 0x5714e8
sLightInit CarBuilderDirLightInit[3] = {
	sLightInit(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f), sColour(0.5f, 0.5f, 0.5f, 1.0f),
		Vector(0.0f, -1.0f, 0.0f)),
	sLightInit(sColour(0.7f, 0.7f, 0.7f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
		Vector(3.0f, -1.0f, 1.0f)),
	sLightInit(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f), sColour(0.2f, 0.2f, 0.3f, 1.0f),
		Vector(-1.0f, -1.0f, 0.0f))
};

// The rows and items of the menu and their counts (Car Builder Menu.cpp).

// The icons of the car builder screen and their count (Car Builder Overlays.cpp: the table is filled by that unit's
// dynamic initialiser).

// FUNCTION: LEGORACERS2 0x467af0
cCarBuilderManager::cCarBuilderManager() : m_Worlds(0), m_Player(-1), m_State(CBS_Inactive), m_CanGoBack(0), m_Choose(0), m_Special(0), m_MenuB(800)
{
	m_AmbientLightHandle = -1;
	m_MiniFigHandle = -1;
	int i;
	for (i = 0; i < 2; i++) {
		m_Handles2[i] = -1;
	}
	for (i = 0; i < 3; i++) {
		m_Handles3[i] = -1;
	}
	for (i = 0; i < 4; i++) {
		m_Texts[i] = 0;
	}
	for (i = 0; i < 2; i++) {
		m_Counters[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x467b80
cCarBuilderManager::~cCarBuilderManager()
{
}

#define g_wheelModelFileNameRows ((char (*)[0x80]) gLegoWheelModelFileNames)

// FUNCTION: LEGORACERS2 0x467ba0
void cCarBuilderManager::Initialise(cFont* p_font, int p_player)
{
	if (p_player == -1) {
		m_Worlds = p_player;
	}
	else {
		m_Worlds = 1 << p_player;
	}
	m_pFont = p_font;
	LoadWheelModels();

	// A named head: top-level &String24 arguments are built right to left (parent first).
	sInitCObject head(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	sCarBuilderDesc desc(
		head,
		m_Worlds, CarBuilderCarPosition, CarBuilderGridSize, CarBuilderGridCentre
	);

	m_pObject = new cBrickManager(&desc);
	m_pObject->InitialiseObject();

	m_pFramedCar = 0; // PLUS
	m_pCarDisplay = new cCarDisplay(m_pObject->m_pUniqueBricks);
	m_pCarDisplay->Initialise();
	m_MenuA.Build(CarBuilderProps, NumCarBuilderProps);
	BuildScrollingMenu();
	m_PegTexture = cRenderer::Instance()->LoadTexture(g_bluePegTexture, tMapTypeBase, -1, 1, 1);
}

// 0x467db0 is the scalar deleting destructor (the body is inlined into it, so it cannot be annotated).
#ifndef __EMSCRIPTEN__ // PORT: clang's wasm ABI then emits no vtable anywhere
inline
#endif
cBrickManager::~cBrickManager()
{
}

// FUNCTION: LEGORACERS2 0x467de0
void cCarBuilderManager::LoadWheelModels()
{
	m_ppWheelModels = (cModel**) cMemorySystem::GetMemorySys()->GetMemory(14 * sizeof(cModel*), "Stored wheel models for car builder") /* PORT: was 0x38 */;
	for (int i = 0; i < 14; i++) {
		if (g_wheelModelFileNameRows[i][0]) {
			m_ppWheelModels[i] = cModel::Read(g_wheelModelFileNameRows[i], 0, 0, 0);
		} else {
			m_ppWheelModels[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x467e50
void cCarBuilderManager::DestroyWheelModels()
{
	for (int i = 13; i >= 0; i--) {
		cModel* model = m_ppWheelModels[i];
		if (model) {
			if (ModelTracker.DeleteModel(model)) {
				m_ppWheelModels[i] = 0;
			}
		}
	}
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppWheelModels);
}

// FUNCTION: LEGORACERS2 0x467ea0
cModel* cCarBuilderManager::GetStoredWheelModel(int p_index)
{
	return m_ppWheelModels[p_index];
}


// FUNCTION: LEGORACERS2 0x467eb0
void cCarBuilderManager::LoadPreBuiltCars()
{
	m_CountA = 0;
	m_CountB = 0;
	if (m_Special) { // PLUS
		for (; m_CountA < PlusSpecial::Listed(); m_CountA++) {
			m_List[m_CountA] = PlusSpecial::Set(m_CountA);
		}
		return;
	}
	int first = FirstCarsPerWorld[m_Player];
	int last = NumCarsPerWorld[m_Player] - 1 + first;
	int n = 0;
	if (first <= last) {
		sBrickCreationWrapper** src = gTheGameManager.pSecondaryManager->pCarCreationData;
		for (int i = first; i <= last; i++) {
			m_List[n++] = src[i];
			m_CountA++;
		}
	}
	sBrickCreationWrapper* entry = &gpGameData->m_GarageCars[m_Player * 8];
	for (int j = 0; j < 8; j++) {
		if (entry->ActiveBricks) {
			m_List[n++] = entry;
			m_CountB++;
		}
		entry++;
	}
}

// FUNCTION: LEGORACERS2 0x467f50
void cCarBuilderManager::DestroyPreBuiltCars()
{
	int remaining = m_CountA + m_CountB;
	if (remaining > 0) {
		sBrickCreationWrapper** entry = &m_List[remaining];
		do {
			entry--;
			remaining--;
			*entry = 0;
		} while (remaining);
	}
	m_CountA = 0;
	m_CountB = 0;
}

// FUNCTION: LEGORACERS2 0x467f80
void cCarBuilderManager::SaveCarToGarage(int p_slot)
{
	sBrickCreationWrapper* dst = &gpGameData->m_GarageCars[m_Player * 8];
	if (p_slot == -1) {
		int i = 0;
		while (1) {
			if (dst->ActiveBricks == 0) {
				break;
			}
			i++;
			dst++;
			if (i >= 8) {
				break;
			}
		}
		if (i >= 8) {
			return;
		}
	}
	else {
		dst += p_slot;
	}
	*dst = m_pObject->m_Saved;
}

// A file-local max macro: the original re-evaluates its operands (the compare loads box[6] and the
// taken arm loads it again), which a by-value inline cannot do.
#define MaxF(p_a, p_b) ((p_a) > (p_b) ? (p_a) : (p_b))

// FUNCTION: LEGORACERS2 0x467ff0
void cCarBuilderManager::Begin(int p_a, int p_b, int p_c, int p_choose)
{
	m_Choose = p_choose; // PLUS
	m_Special = p_choose && p_b == PlusSpecial::Category;
	if (m_Special) {
		p_b = 0;
	}
	int mask = m_Worlds;
	int i;
	m_Player = p_b;
	m_CanGoBack = p_c;
	m_State = CBS_Intro;
	m_Racer = p_a;
	int bNew = mask == -1 ? p_b : 0; // the menu owner: the player, or 0 in the shared set-up (kept in p_b: its slot, F8)
	m_Flags = 0;
	m_Selected = -1;
	m_Timer = 0.0f;
	LoadPreBuiltCars();

	int limit = OwnCar();
	int numTotal = m_CountB + m_CountA;
	i = 0;
	if (limit > 0 && !m_Special) { // PLUS: m_Special
		do {
			m_MenuB.SetItemEnabled(1, i, i < numTotal, bNew);
			i++;
		} while (i < limit);
	}
	OfferOwnCar(bNew); // PLUS
	i = 1;
	do {
		if (i != 2) {
			m_MenuB.SetCurrList(i, bNew);
		}
		i++;
	} while (i <= 8);
	m_MenuB.SetCurrList(0xb, bNew);
	m_MenuA.Show();
	m_MenuB.Show(m_PegTexture, 1);
	m_MenuB.HideText();
	m_MenuB.HideIcons();
	DisableMenuItems();
	SetUpCameras();
	SetUpLights();
	SetUpMiniFig();

	sTextStringProps desc;
	i = 0;
	desc.m_font = m_pFont;
	desc.Scale = g_cbTextScale;

	cTextString** text = m_Texts;
	for (; i < 4; i++, text++) {
		int id = 0x394;
		if (i > 1) {
			id = 0x395;
		}
		*text = gOverlayManager.GetTextString(desc, -1);
		(*text)->SetText(id, 0xa, 0.0f);
		int odd = i & 1;
		(*text)->SetLayer(odd ? 5 : 6);
		if (odd) {
			(*text)->SetColour(cBGRA(0, 0, 0, 0x80));
		}
	}

	PlaceTitle();

	desc.Scale = 1.0f;
	m_Counters[0] = gOverlayManager.GetTextString(desc, -1);
	m_Counters[0]->SetPosition(CarBuilderString3DPos, -1);
	m_Counters[0]->SetLayer(6);
	m_Counters[0]->SetText(0x61, 2, 0.0f);
	m_Counters[1] = gOverlayManager.GetTextString(desc, -1);
	m_Counters[1]->SetPosition(CarBuilderStringBricksLeftPos, -1);
	m_Counters[1]->SetLayer(6);
	m_Counters[1]->SetScale(g_cbCounterScale);
	SetBricksLeftText();
	ScaleSpecials(); // PLUS
	if (m_Choose) { // PLUS: at the row of cars, before the one he has
		m_Selected = 0;
		int there = m_Special ? numTotal : KeptCar() + 1;
		for (i = 0; i < there; i++) {
			if ((i < numTotal || i >= limit) && m_List[i] && !memcmp((const void*) m_List[i], (const void*) &gpRaceData->RacerData[m_Racer].Bricks, sizeof(sBrickCreationWrapper))) {
				m_Selected = i;
			}
		}
		m_MenuB.SetDefaultSelection(CarsRow(), m_Selected, bNew);
		m_MenuB.Show(m_PegTexture, 0);
		m_MenuB.StartAt(CarsRow());
		m_State = CBS_Menu;
		m_pCarDisplay->SetNewCar(m_List[m_Selected], CarDisplayCarPosition, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0);
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
		ShowChosen();
	}
}

// PLUS: the car driven in the adventure, if it is not in the garage
void cCarBuilderManager::OfferOwnCar(int p_column)
{
	if (m_Special) {
		return;
	}
	if (!PlusSpecial::Kinds()) {
		m_List[OwnCar()] = m_List[KeptCar()] = 0;
		return;
	}
	sBrickCreationWrapper* driven = gTheGameManager.pStoryManager->GetCarCreationData(0, m_Player);
	int own = (m_Choose || gTheGameManager.pStoryManager->ChangingCar()) && driven->ActiveBricks > 0;
	for (int i = 0; own && i < m_CountA + m_CountB; i++) {
		own = memcmp((const void*) driven, (const void*) m_List[i], sizeof(*driven)) != 0;
	}
	m_List[OwnCar()] = own ? driven : 0;
	m_MenuB.SetItemEnabled(CBR_PreBuiltCar, OwnCar(), own, p_column);
	int kept = m_Choose && Lobby::OfferKeptCar(m_Player);
	m_List[KeptCar()] = kept ? Lobby::KeptCar() : 0;
	m_MenuB.SetItemEnabled(CBR_PreBuiltCar, KeptCar(), kept, p_column);
}

// PLUS
void cCarBuilderManager::ListCars(int p_special)
{
	if (m_Special == p_special) {
		return;
	}
	m_Special = p_special;
	LoadPreBuiltCars();
	OfferOwnCar(m_Worlds == -1 ? m_Player : 0);
}

// PLUS: their icons' sizes; not before the screen is begun, their models are not ready while the front end loads
void cCarBuilderManager::ScaleSpecials()
{
	for (int i = 0; i < PlusSpecial::Listed(); i++) {
		Vector low, high;
		PlusSpecial::Bounds(i, low, high);
		float wide = MaxF(high.x - low.x, high.z - low.z), tall = high.y - low.y;
		float scale = MaxF(wide, tall * 1.3f) / 5.0f;
		m_MenuB.FindTierItemWithId(CBR_PlusCar, i, 0)->m_Scale = scale;
		if (i == 0) {
			m_MenuB.FindTierItemWithId(0, CBR_PlusCar, 0)->m_Scale = scale * 0.6f; // the top row's
		}
	}
}

// PLUS
void cCarBuilderManager::ShowChosen()
{
	static const char* const Worlds[5] = {"SANDY BAY", "ARCTIC", "DINO", "MARS", "XALAX"};
	char name[40];
	if (m_Special) {
		snprintf(name, sizeof(name), "%s", PlusSpecial::Title(m_Selected));
	}
	else if (m_Selected < m_CountA) {
		snprintf(name, sizeof(name), "%s %d", Worlds[m_Player], m_Selected + 1);
	}
	else {
		snprintf(name, sizeof(name), "YOUR OWN");
	}
	for (int i = 0; i < 4; i++) {
		m_Texts[i]->SetText((unsigned char*) (i < 2 ? "CHOOSE A CAR" : name), 0xa, 0.0f);
	}
	for (int k = 0; k < 2; k++) {
		m_Counters[k]->SetText(-1, 0, 0.0f);
	}
	m_MenuA.GetOverlay("BricksLeft")->SetVisibility(0);
	PlaceTitle();
}

// PLUS: a part of Begin's, as the lines change
void cCarBuilderManager::PlaceTitle()
{
	float width0 = m_Texts[0]->StringWidth;
	float width2 = m_Texts[2]->StringWidth;
	float size = (g_cbSubtitleX - width2) + width0 * 0.5f;
	if (size > g_maxCarModelSize) {
		size = g_maxCarModelSize;
	}
	float lower = width0 + g_cbTitleMinMargin;
	if (size < lower) {
		size = lower;
	}
	m_Texts[0]->SetPosition(sPoint(size, g_cbTitleY), -1);
	m_Texts[1]->SetPosition(sPoint(size + g_cbTextShadowOffset, g_cbTextShadowOffset + g_cbTitleY), -1);
	m_Texts[2]->SetPosition(sPoint(g_cbSubtitleX, g_cbSubtitleY), -1);
	m_Texts[3]->SetPosition(sPoint(g_cbTextShadowOffset + g_cbSubtitleX, g_cbSubtitleY + g_cbTextShadowOffset), -1);
}

// The identity rotation as an argument temporary (the original builds it from a zero vector).
// A copy of a vector as an argument temporary.
struct sCbVec3Copy : public Vector {
	sCbVec3Copy(const Vector& p_v) { Vector::operator=(p_v); }
};

// FUNCTION: LEGORACERS2 0x468350
int cCarBuilderManager::Update(float p_time, cSecondaryControls* p_input)
{
	sEdgeControlData input;
	input.EdgeAxesBits = 0;
	input.AxesBits = 0;
	input.EdgeButtons = 0;
	input.Buttons = 0;
	if (p_input) {
		int i = 0;
		do {
			if (p_input->IsControllerActive(i)) {
				input.MergeControlData(*p_input->GetEdgeControlData(i));
			}
			i++;
		} while (i <= 2);
	}
	cMouseControl* mouse = gTheGameManager.pSecondaryManager->pMouseControl;
	if (mouse) {
		mouse->SetCursorActive(0);
	}
	int result = CBRes_None;
	int sound = -1;
	int active = m_MenuB.Update(p_time);

	switch (m_State) {
	case CBS_Intro:
		if (!(m_Flags & 1)) {
			m_Flags |= 1;
			gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			m_Timer = 0.0f;
			break;
		}
		m_Timer = p_time + m_Timer;
		if (m_Timer <= g_cbBackTimeLimit && !(input.EdgeButtons & 1) && !gTheGameManager.pStoryManager->ChangingCar()) { // PLUS: ChangingCar
			if ((input.EdgeButtons & 0x202) && m_CanGoBack != 0) {
				result = CBRes_Back;
			}
			break;
		}
		m_Timer = 0.0f;
		m_State = CBS_Menu;
		m_MenuB.Show(m_PegTexture, 0);
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
		m_Flags |= 0x10;
		sound = 0;
		break;

	case CBS_Menu: {
		int bSlot = 0;
		int bBack = 0;
		int bList = 0;
		if (active == 0) {
			break;
		}
		sScrollingMenuItem sel;
		m_MenuB.GetCurrentSelection(sel);
		if (sel.m_Row == CBR_Chassis && m_pObject->m_numActive == 0) {
			bBack = 1;
		}
		int select = input.EdgeButtons & 1;
		int nav = 0;
		if (select == 0) {
			if (input.AxesBits & 1) {
				nav = 1;
			}
			else if (input.AxesBits & 2) {
				nav = 2;
			}
			else if (mouse != 0 && mouse->m_Active != 0) {
				switch (m_MenuB.CheckMouseActivation(mouse)) {
				case 1:
					nav = 1;
					break;
				case 2:
					nav = 2;
					break;
				case 3:
					select = 1;
					break;
				}
			}
		}
		if (nav != 0) {
			if (nav == 1) {
				if (m_MenuB.MoveLeft() != 0) {
					sound = 3;
				}
			}
			else {
				if (m_MenuB.MoveRight() != 0) {
					sound = 3;
				}
			}
			if (sel.m_Row == CBR_PreBuiltCar || sel.m_Row == CBR_PlusCar) {
				bSlot = 1;
			}
			else if (sel.m_Row == CBR_Chassis) {
				bBack = 1;
			}
			else if (sel.m_Row == CBR_GarageCar) {
				bList = 1;
			}
		}
		else if (select != 0) {
		if (sel.m_Row > 2 && sel.m_Row != CBR_PlusCar && sel.m_Id != 999) {
			if (sel.m_Row == CBR_UseCar) {
				if (sel.m_Id == 0) {
					sound = 0;
					if (m_Flags & 4) {
						m_Flags |= 8;
						m_pObject->CreateEscapeList();
						m_pObject->StoreOutCarCreationData(0);
						gpRaceData->RacerData[m_Racer].Bricks = m_pObject->m_Saved;
						m_pCarDisplay->SetNewCar(&gpRaceData->RacerData[m_Racer].Bricks, CarBuilderCarPosition, *(&Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f)), 0);
						m_MenuB.MoveDown(10);
					}
					else {
						gpRaceData->RacerData[m_Racer].Bricks = *m_List[m_Selected];
						m_State = CBS_Finished;
						if (m_Choose || gTheGameManager.pStoryManager->ChangingCar()) { // PLUS: no farewell
							result = CBRes_Finished;
						}
					}
					{
						sBrickCreationInfo* brick = gpRaceData->RacerData[m_Racer].Bricks.GetLastBrick();
						m_pObject->m_pUniqueBricks->FindSeatPosition(brick->UniqueID, brick->UniqueRotation, gpRaceData->RacerData[m_Racer].SeatPos, 0);
						gpRaceData->RacerData[m_Racer].pWheelData = &WheelData[gpRaceData->RacerData[m_Racer].Bricks.ChassisIndex];
					}
				}
				else {
					sound = 2;
					m_MenuB.MoveUp();
					if ((m_Flags & 4) && m_pObject->m_numActive == 0x14) {
						m_pObject->CycleThruActiveBricks(-1);
						m_pObject->RemoveCurrentBrick();
						m_State = CBS_PlaceBrick;
						m_MenuB.HideText();
					}
				}
				gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			}
			else if (sel.m_Row == CBR_SaveCar) {
				sound = 0;
				if (sel.m_Id == 0) {
					int n;
					sBrickCreationWrapper* save = &gpGameData->m_GarageCars[m_Player * 8];
					for (n = 0; n < 8; n++, save++) {
						if (save->ActiveBricks == 0) {
							break;
						}
					}
					if (n == 8) {
						m_MenuB.MoveDown(0xb);
						bList = 1;
					}
					else {
						SaveCarToGarage(n);
						m_State = CBS_Finished;
					}
				}
				else {
					m_State = CBS_Finished;
				}
				gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			}
			else if (sel.m_Row == CBR_GarageCar) {
				sound = 0;
				SaveCarToGarage(sel.m_Id);
				m_pCarDisplay->SetNewCar(&gpGameData->m_GarageCars[sel.m_Id + m_Player * 8], CarBuilderCarPosition, *(&Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f)), 0);
				m_State = CBS_Finished;
				gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			}
			else {
			if (sel.m_Row == CBR_Chassis) {
				sound = 5;
				m_pObject->PlaceCurrentBrick();
				DisableMenuItems();
				m_MenuB.MoveUp();
				m_pObject->DeselectCurrentBrick();
				gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			}
			else {
				sound = 7;
				m_pObject->ActivateANewBrick(sel.m_Id, 0);
				m_pObject->PositionCurrentBrickInBestPos(*(&sCbVec3Copy(CarBuilderCarPosition)), 0);
				m_State = CBS_PlaceBrick;
				m_MenuB.HideText();
			}
			gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			if (m_pObject->m_numActive == 1) {
				m_Flags |= 0x400;
			}
			else if (m_pObject->m_numActive == 2) {
				m_Flags |= 0x800;
			}
			else {
				m_Flags |= 0x1000;
			}
			}
		}
		else {
		sound = 5;
		m_MenuB.MoveDown(-1);
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
		if (PlusSpecial::Kinds() && (sel.m_Link == CBR_PreBuiltCar || sel.m_Link == CBR_PlusCar)) { // PLUS
			ListCars(sel.m_Link == CBR_PlusCar);
		}
		switch (sel.m_Link) {
		case CBR_PlusCar: // PLUS
		case 1:
			bSlot = 1;
			m_Flags = (m_Flags & ~4) | 0x20;
				break;
		case 2:
			m_Flags |= 4;
			if (m_pObject->m_numActive == 0) {
				m_Flags |= 0x40;
			}
			else {
				m_Flags |= 0x80;
			}
			break;
		case 3:
			m_Flags |= 0x100;
				bBack = 1;
				break;
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
			m_Flags |= 0x200;
			break;
		}
		}
		}
		else
			if ((input.EdgeButtons & 0x202) || (m_Choose && mouse && mouse->m_Active && (mouse->EdgeButtons & 2))) {
				sound = 2;
				if (sel.m_Row == 0 || (m_Choose && sel.m_Row == CarsRow())) { // PLUS: or
					if (m_CanGoBack != 0) {
						result = CBRes_Back;
					}
				}
				else {
					if (sel.m_Row == CBR_Chassis) {
						m_pObject->DeactivateCurrentBrick();
						bBack = 0;
						DisableMenuItems();
					}
					m_MenuB.MoveUp();
					gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
					if (sel.m_Row == CBR_UseCar && (m_Flags & 4) && m_pObject->m_numActive == 0x14) {
						m_pObject->CycleThruActiveBricks(-1);
						m_pObject->RemoveCurrentBrick();
						m_State = CBS_PlaceBrick;
						m_MenuB.HideText();
					}
				}
			}
			else if ((input.EdgeButtons & 0xc) && (m_Flags & 4) && m_pObject->m_numActive > 0 && sel.m_Row != CBR_Chassis && sel.m_Row != CBR_UseCar) {
				sound = 9;
				m_pObject->CycleThruActiveBricks(((input.EdgeButtons & 8) ? 1 : -1));
				m_pObject->RemoveCurrentBrick();
				if (m_pObject->m_numActive == 1) {
					m_MenuB.MoveDown(3);
				}
				else {
					m_State = CBS_PlaceBrick;
					m_MenuB.HideText();
				}
				gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			}
		if (bSlot || bBack || bList) {
			sScrollingMenuItem sel2;
			m_MenuB.GetCurrentSelection(sel2);
			if (bSlot) {
				m_Selected = sel2.m_Id;
				if (m_Choose) { // PLUS
					ShowChosen();
				}
				m_pCarDisplay->SetNewCar(m_List[sel2.m_Id], CarDisplayCarPosition, *(&Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f)), 0);
			}
			else if (bList) {
				m_pCarDisplay->SetNewCar(&gpGameData->m_GarageCars[sel2.m_Id + m_Player * 8], CarBuilderCarPosition, *(&Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f)), 0);
			}
			else {
				if (m_pObject->m_numActive != 0) {
					m_pObject->DeactivateCurrentBrick();
				}
				m_pObject->ActivateANewBrick(sel2.m_Id, 0);
				m_pObject->PositionCurrentBrickInBestPos(*(&sCbVec3Copy(CarBuilderCarPosition)), 0);
			}
		}
		break;
	}

	case CBS_PlaceBrick:
		m_pObject->Update(p_time, input);
		if (input.EdgeButtons & 1) {
			int brick = m_pObject->GetCurrentBrickUniqueID();
			if (m_pObject->PlaceCurrentBrick() != 0) {
				sound = 7;
				if (m_pObject->m_numActive >= 0x14) {
					GoBackToScrollingMenu();
				}
				else {
					m_pObject->ActivateANewBrick(brick, 0);
					m_pObject->PositionCurrentBrickInBestPos(*(&sCbVec3Copy(CarBuilderCarPosition)), 0);
					m_Flags |= 0x1000;
				}
			}
			else {
				sound = 2;
			}
		}
		else if (input.EdgeButtons & 0x202) {
			sound = 8;
			m_pObject->DeactivateCurrentBrick();
			GoBackToScrollingMenu();
		}
		else if (input.EdgeButtons & 0xc) {
			if (m_pObject->PlaceCurrentBrick() != 0) {
				sound = 9;
				int dir;
				if (input.EdgeButtons & 8) {
					dir = 1;
				}
				else {
					dir = -1;
				}
				m_pObject->CycleThruActiveBricks(dir);
				m_pObject->RemoveCurrentBrick();
			}
			else {
				sound = 2;
			}
		}
		break;

	case CBS_Finished:
		if (!(m_Flags & 2)) {
			m_Flags |= 2;
			gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
			m_MenuB.HideText();
			m_Timer = 0.0f;
		}
		else {
			m_Timer = p_time + m_Timer;
			if (m_Timer > g_cbFinishTime || (input.EdgeButtons & 1)) {
				result = CBRes_Finished;
			}
		}
		break;
	}
	if (sound != -1) {
		cSoundVoice* ui = gTheGameManager.pSecondaryManager->pSounds[sound];
		if (ui) {
			ui->StartSound();
		}
	}
	UpdateCameras(p_time);
	if (!(m_Flags & 8) && !m_Choose) { // PLUS: m_Choose
		SetBricksLeftText();
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x468e30
void cCarBuilderManager::End()
{
	m_State = CBS_Inactive;
	if (gTheGameManager.pNPCTextManager->m_Id == 0) {
		gTheGameManager.pNPCTextManager->RemoveNPCText(tNPCTypeSparky);
	}
	m_pObject->ClearBrickManager();
	m_pCarDisplay->DestroyCar();
	m_MenuA.Hide();
	m_MenuB.Hide();

	cTextString** text = &m_Counters[1];
	int i = 2;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);

	text = &m_Texts[3];
	i = 4;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);

	ReturnMiniFig();
	ReturnLights();
	ReturnCameras();
	DestroyPreBuiltCars();
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cCarBuilderManager::MakeDividerMenuItem is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCarBuilderManager::MakeDividerMenuItem(int p_a, int* p_b, cScrollingMenu::sInitScrollingMenuItem& p_desc)
{
	ForceGameObjectLinking(); ForceGameObjectLinking();
}

// FUNCTION: LEGORACERS2 0x468ee0
void cCarBuilderManager::Destroy()
{
	cRenderer::Instance()->UnloadTexture(m_PegTexture, 1);
	m_MenuB.Destroy();
	m_MenuA.Destroy();
	m_pCarDisplay->ShutDown();
	delete m_pCarDisplay;
	m_pObject->ShutDownObject();
	if (m_pObject) {
		delete m_pObject;
	}
	DestroyWheelModels();
}

// FUNCTION: LEGORACERS2 0x468f40
void cCarBuilderManager::BuildScrollingMenu()
{
	cScrollingMenu::sInitScrollingMenuItem desc;
	int cols[5];
	int pos[5];
	int counts[5];
	int left[5];
	int acc[5];
	int quot[5];
	int rem[5];
	int unused[5]; // written below, never read (as in the original)
	int i;
	int k;
	int world;
	int category;
	tBrickType cat;
	int sel;

	m_MenuB.BeginBuild();
	for (i = 0; i < NumCarBuilderMenuTiers; i++) {
		m_MenuB.AddTier(CarBuilderMenuTiers[i]);
	}
	for (i = 0; i < NumCarBuilderMenuItems; i++) {
		m_MenuB.AddItem(CarBuilderMenuItems[i], 1);
	}

	sel = -1;
	for (world = 0; world < 5; world++) {
		if ((1 << world) & m_Worlds) {
			unsigned int mask;
			if (m_Worlds != -1) {
				sel = world;
			}
			if (m_Worlds == -1) {
				mask = 1 << world;
			}
			else {
				mask = 1;
			}

			int first = FirstCarsPerWorld[world];
			int last = NumCarsPerWorld[world] - 1 + first;
			sBrickCreationWrapper** ids = (sBrickCreationWrapper**) gTheGameManager.pSecondaryManager->pCarCreationData;
			for (i = first; i <= last; i++) {
				MakePreBuiltCarMenuItem(i - first, i, ids[i], desc);
				m_MenuB.AddItem(desc, mask);
			}

			for (i = 0; i < 8; i++) {
				sBrickCreationWrapper* save = &gpGameData->m_GarageCars[world * 8 + i];
				MakePreBuiltCarMenuItem(last - first + 1 + i, i + 0x25, save, desc);
				m_MenuB.AddItem(desc, mask);
				MakeGarageCarMenuItem(i, save, desc);
				m_MenuB.AddItem(desc, mask);
			}
			if (PlusSpecial::Kinds()) { // PLUS
				MakePreBuiltCarMenuItem(last - first + 1 + 8, 0x25, gTheGameManager.pStoryManager->GetCarCreationData(0, world), desc);
				m_MenuB.AddItem(desc, mask);
				MakePreBuiltCarMenuItem(last - first + 1 + 9, 0x25, Lobby::KeptCar(), desc);
				m_MenuB.AddItem(desc, mask);
			}
		}
	}

	for (i = 0; i < PlusSpecial::Listed(); i++) { // PLUS
		if (i == 0) {
			sInitScrollingMenuTier tier = {CBR_PlusCar, 0, 89, 1};
			m_MenuB.AddTier(tier);
			MakePreBuiltCarMenuItem(CBR_PlusCar, 0x25, PlusSpecial::Set(0), desc); // beside the garage and the builder
			desc.m_Row = 0;
			desc.m_Link = CBR_PlusCar;
			desc.m_OffsetY = 0.0f;
			desc.m_TextId = cScrollingTextString::c_plus;
			m_MenuB.AddItem(desc, 1);
		}
		MakePreBuiltCarMenuItem(i, 0x25, PlusSpecial::Set(i), desc);
		desc.m_Row = CBR_PlusCar;
		desc.m_OffsetY = 0.0f;
		m_MenuB.AddItem(desc, 1);
	}

	cLegoUniqueBlocks* bricks = m_pObject->m_pUniqueBricks;
	int count = bricks->m_Count;
	sFileName name;
	for (category = 0; category <= 5; category++) {
		counts[0] = 0;
		counts[1] = 0;
		counts[2] = 0;
		counts[3] = 0;
		counts[4] = 0;
		for (i = 0; i < count; i++) {
			unsigned int brickMask = bricks->GetWorldMask(i) & m_Worlds;
			if (brickMask != 0) {
				name = *bricks->GetName(i, cat);
				if (cat == category) {
					for (k = 0; k < 5; k++) {
						if (brickMask & (1 << k)) {
							counts[k]++;
						}
					}
				}
			}
		}

		cols[0] = 1;
		cols[1] = 1;
		cols[2] = 1;
		cols[3] = 1;
		cols[4] = 1;
		for (k = 0; k < 5; k++) {
			if (counts[k] > 0) {
				cols[k] = (counts[k] - 1) / 6 + 1;
			}
			quot[k] = counts[k] / cols[k];
			rem[k] = counts[k] - quot[k] * cols[k];
		}

		pos[0] = 0;
		pos[1] = 0;
		pos[2] = 0;
		pos[3] = 0;
		pos[4] = 0;
		for (k = 0; k < 5; k++) {
			left[k] = quot[k];
			acc[k] = rem[k];
			if (acc[k] >= cols[k]) {
				left[k] = quot[k] + 1;
				acc[k] = rem[k] - cols[k];
			}
		}

		for (i = 0; i < count; i++) {
			unsigned int brickMask = bricks->GetWorldMask(i) & m_Worlds;
			if (brickMask != 0) {
				name = *bricks->GetName(i, cat);
				if (cat == category) {
					MakeBrickMenuItem(bricks, name.Name, cat, i, desc);
					unsigned int visible = 1;
					if (m_Worlds == -1) {
						visible = brickMask;
					}
					m_MenuB.AddItem(desc, visible);

					unsigned int rowEnd = 0;
					for (k = 0; k < 5; k++) {
						unsigned int kbit = 1 << k;
						if (brickMask & kbit) {
							if (--left[k] == 0) {
								if (m_Worlds == -1) {
									rowEnd |= kbit;
								}
								else {
									rowEnd |= 1;
								}
								left[k] = quot[k];
								acc[k] += rem[k];
								if (acc[k] >= cols[k]) {
									left[k] = quot[k] + 1;
									acc[k] -= cols[k];
								}
							}
						}
					}

					if (rowEnd != 0 && category != 0) {
						MakeTickMenuItem(cat + 3, desc);
						m_MenuB.AddItem(desc, rowEnd);
						unsigned int done = 0; // never read (as in the original)
						for (k = 0; k < 5; k++) {
							unsigned int kbit = 1 << k;
							if (rowEnd & kbit) {
								int index = sel == -1 ? k : sel;
								int number = pos[index] + 1;
								pos[index] = number;
								if ((number & 1) == 0 || number == cols[index]) {
									done |= kbit;
									if (number == cols[index]) {
										unused[k] = 1;
									}
									else {
										unused[k] = (number >> 1) + 1;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	m_MenuB.SetFont(m_pFont);
	m_MenuB.EndBuild();
}

// FUNCTION: LEGORACERS2 0x469450
void cCarBuilderManager::MakeTickMenuItem(int p_type, cScrollingMenu::sInitScrollingMenuItem& p_desc)
{
	p_desc.m_Row = p_type;
	p_desc.m_Link = 9;
	p_desc.m_Id = 999;
	p_desc.m_pTexture = "Game Data\\Frontend\\Ch Builder Bits\\tick.tga";
	p_desc.m_pModel = 0;
	p_desc.m_Creation = 0;
	p_desc.m_Type = eScrollingMenuItemType_Sprite;
	p_desc.m_TextId = 0x57;
	p_desc.m_ChassisIndex = -1;
	p_desc.m_Size = 0;
	p_desc.m_Rotation = 0;
	p_desc.m_OffsetY = 0;
	sCarBuilderIds::Clear(p_desc.m_Values);
}

// FUNCTION: LEGORACERS2 0x4694b0
void cCarBuilderManager::MakePreBuiltCarMenuItem(int p_index, int p_car, sBrickCreationWrapper* p_bricks, cScrollingMenu::sInitScrollingMenuItem& p_desc)
{
	if (p_car > 0x25) {
		p_car = 0x25;
	}
	p_desc.m_Row = CBR_PreBuiltCar;
	p_desc.m_Link = 9;
	p_desc.m_Id = p_index;
	p_desc.m_TextId = -1;
	p_desc.m_pTexture = 0;
	p_desc.m_pModel = 0;
	p_desc.m_Creation = (intptr_t) p_bricks; // PORT
	p_desc.m_Type = eScrollingMenuItemType_CarDisplay;
	p_desc.m_Size = CarDisplayInfo[p_car * 2];
	p_desc.m_Rotation = 0xe1;
	p_desc.m_OffsetY = CarDisplayInfo[p_car * 2 + 1];
	p_desc.m_ChassisIndex = -1;
	sCarBuilderIds::Clear(p_desc.m_Values);
}

// FUNCTION: LEGORACERS2 0x469530
void cCarBuilderManager::MakeGarageCarMenuItem(int p_index, sBrickCreationWrapper* p_bricks, cScrollingMenu::sInitScrollingMenuItem& p_desc)
{
	p_desc.m_Row = CBR_GarageCar;
	p_desc.m_Link = -1;
	p_desc.m_Id = p_index;
	p_desc.m_TextId = -1;
	p_desc.m_pTexture = 0;
	p_desc.m_pModel = 0;
	p_desc.m_Creation = (intptr_t) p_bricks; // PORT
	p_desc.m_Type = eScrollingMenuItemType_CarDisplay;
	p_desc.m_Size = CarDisplayInfo[74];
	p_desc.m_Rotation = 0xe1;
	p_desc.m_OffsetY = CarDisplayInfo[75];
	p_desc.m_ChassisIndex = -1;
	sCarBuilderIds::Clear(p_desc.m_Values);
}

// FUNCTION: LEGORACERS2 0x469590
void cCarBuilderManager::MakeBrickMenuItem(cLegoUniqueBlocks* p_bricks, char* p_name, tBrickType p_flag, int p_id, cScrollingMenu::sInitScrollingMenuItem& p_desc)
{
	p_desc.m_Row = p_flag + CBR_Chassis;
	p_desc.m_Link = 9;
	p_desc.m_Id = p_id;
	p_desc.m_TextId = -1;
	p_desc.m_pTexture = 0;
	p_desc.m_pModel = p_name;
	p_desc.m_Creation = 0;
	p_desc.m_Type = eScrollingMenuItemType_Model;
	p_desc.m_Size = p_bricks->GetBrickScale(p_id);
	p_desc.m_Rotation = p_bricks->GetBrickOriIndex(p_id);
	p_desc.m_OffsetY = p_bricks->GetBrickOffset(p_id);
	if (p_flag == 0) {
		p_desc.m_ChassisIndex = GetChassisIndexFromChassisName(p_name);
	}
	else {
		p_desc.m_ChassisIndex = -1;
	}
	for (int i = 0; i < 5; i++) {
		p_desc.m_Values[i] = -1;
	}
}

// FUNCTION: LEGORACERS2 0x469630
void cCarBuilderManager::GoBackToScrollingMenu()
{
	sScrollingMenuItem info;
	m_MenuB.GetCurrentSelection(info);
	DisableMenuItems();
	int level = m_pObject->m_numActive;
	if ((info.m_Row == CBR_Chassis && level > 0) || (info.m_Row >= 2 && info.m_Row <= 8 && level == 0)) {
		m_MenuB.MoveUp();
	}
	else if (level < 0x14 || info.m_Row < 3 || info.m_Row > 8) {
		m_MenuB.ShowText();
	}
	else {
		m_MenuB.MoveDown(-1);
	}
	m_MenuB.MakeSureCurrentItemIsEnabled();
	m_pObject->DeselectCurrentBrick();
	m_State = CBS_Menu;
	gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCarBuilder, -1.0f, m_Racer);
}

// FUNCTION: LEGORACERS2 0x4696e0
void cCarBuilderManager::DisableMenuItems()
{
	int level = m_pObject->m_numActive;
	int atFirstLevel = 0;
	int advancedEnabled = 0;
	int atEarlyLevel = 0;
	if (level == 0) {
		atFirstLevel = 1;
	}
	else if ((level > 0) && (level < 0x14)) {
		atEarlyLevel = 1;
	}
	int i = 0;
	do {
		int enabled = atFirstLevel;
		if (i != 0) {
			enabled = atEarlyLevel;
		}
		m_MenuB.SetItemEnabled(2, i, enabled, 0);
		i++;
	} while (i < 6);
	if (atFirstLevel) {
		m_MenuB.SetDefaultSelection(2, 0, 0);
	}
	else {
		m_MenuB.SetDefaultSelection(2, 1, 0);
	}
	advancedEnabled = 0;
	if (level >= 2) {
		advancedEnabled = 1;
	}
	i = 2;
	do {
		if (i != 3) {
			int enabled;
			if (m_Worlds == -1) {
				enabled = m_Player;
			}
			else {
				enabled = 0;
			}
			if (i == 2) {
				enabled = 0;
			}
			m_MenuB.SetItemEnabled(i, 999, advancedEnabled, enabled);
		}
		i++;
	} while (i < 9);
}

// FUNCTION: LEGORACERS2 0x4697a0
void cCarBuilderManager::SetUpMiniFig()
{
	if (m_MiniFigHandle == -1) {
		m_MiniFigHandle = gTheGameManager.pSecondaryManager->GetMiniFig(m_pMiniFig);
	}
	if (PlusCheats::AlienInMenus()) { // PLUS
		m_pMiniFig = PlusCheats::Figure();
		m_pMiniFig->ChangeMiniFigMode(4);
		return;
	}
	sCharacterInfo rect = gpRaceData->RacerData[m_Racer].Character;
	int head = rect.HeadID;
	int face = rect.FaceID;
	int torso = rect.TorsoID;
	int legs = rect.LegsID;
	cBodypartManager* limits = gTheGameManager.pBodypartManager;
	int lim0 = limits->m_HeadCount;
	int lim1 = limits->m_FaceGroupCount;
	int lim2 = limits->m_TorsoCount;
	int lim3 = limits->m_LegCount;
	if (head < lim0 - 8 || head >= lim0) {
		head = lim0 - 8;
	}
	if (face < lim1 - 8 || face >= lim1) {
		face = lim1 - 8;
	}
	if (torso < lim2 - 8 || torso >= lim2) {
		torso = lim2 - 8;
	}
	if (legs < lim3 - 8 || legs >= lim3) {
		legs = lim3 - 8;
	}
	m_pMiniFig->PickHead(head);
	m_pMiniFig->PickFace(face);
	m_pMiniFig->PickExpression(0);
	m_pMiniFig->PickTorso(torso, 0);
	m_pMiniFig->PickLegs(legs);
	m_pMiniFig->ChangeMiniFigMode(4);
}

// FUNCTION: LEGORACERS2 0x4698e0
void cCarBuilderManager::ReturnMiniFig()
{
	if (m_MiniFigHandle != -1) {
		cSecondaryManager* mgr = gTheGameManager.pSecondaryManager;
		mgr->ReturnMiniFig(m_pMiniFig, m_MiniFigHandle);
		m_pMiniFig = 0;
		m_MiniFigHandle = -1;
	}
}

// FUNCTION: LEGORACERS2 0x469920
void cCarBuilderManager::SetUpLights()
{
	if (m_AmbientLightHandle == -1) {
		m_AmbientLightHandle = gTheGameManager.pSecondaryManager->GetAmbientLight(m_pAmbientLight);
	}
	m_pAmbientLight->Desc.Colour = CarBuilderAmbLightCol;
	m_pAmbientLight->SetLightInfo();

	for (int i = 0; i < 3; i++) {
		sLightInit* lt = &CarBuilderDirLightInit[i];
		if (m_Handles3[i] == -1) {
			m_Handles3[i] = gTheGameManager.pSecondaryManager->GetDirectionalLight(m_Ptrs3[i]);
			lt->m_Direction.Normalise();
			cDirectionalLight* light = m_Ptrs3[i];
			light->AmbientColour = lt->m_Ambient;
			light->DiffuseColour = lt->m_Diffuse;
			light->SpecularColour = lt->m_Specular;
			light->Direction = lt->m_Direction;
			light->SwitchLight(1);
			light->SetLightInfo();
		}
	}
}

// STAND-IN, size fitted: PS2 cCarBuilderManager::GetBrickRootName is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cCarBuilderManager::GetBrickRootName(char*, char*)
{
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking();

	return 0;
}

// FUNCTION: LEGORACERS2 0x469a30
void cCarBuilderManager::ReturnLights()
{
	for (int i = 2; i >= 0; i--) {
		if (m_Handles3[i] != -1) {
			cSecondaryManager* mgr = gTheGameManager.pSecondaryManager;
			mgr->ReturnDirectionalLight(m_Ptrs3[i], m_Handles3[i]);
			m_Handles3[i] = -1;
			m_Ptrs3[i] = 0;
		}
	}
	if (m_AmbientLightHandle != -1) {
		cSecondaryManager* mgr = gTheGameManager.pSecondaryManager;
		mgr->ReturnAmbientLight(m_pAmbientLight, m_AmbientLightHandle);
		m_AmbientLightHandle = -1;
		m_pAmbientLight = 0;
	}
}

// FUNCTION: LEGORACERS2 0x469aa0
void cCarBuilderManager::SetUpCameras()
{
	for (int i = 0; i < 2; i++) {
		m_Handles2[i] = gTheGameManager.pSecondaryManager->GetCamera3D(m_Ptrs2[i]);
	}
	float width = (float) gpDisplayChars->m_Width;
	cCamera* camera = m_Ptrs2[0];
	float height = (float) gpDisplayChars->m_Height;
	int y1 = FloatToInt(g_cbPreviewHeight * height);
	int x1 = FloatToInt(g_cbPreviewWidth * width);
	int y0 = FloatToInt(g_cbPreviewY * height);
	int x0 = FloatToInt(g_cbPreviewX * width);
	ScreenShape::Window(camera, cRect(x0, y0, x1, y1)); // PLUS: widescreen
	{ float fov = g_cbPreviewFov; camera->Zoom = fov; }
	camera->SetCameraActive();

	camera = m_Ptrs2[1];
	y1 = FloatToInt(g_cb3DViewHeight * height);
	x1 = FloatToInt(g_cb3DViewWidth * width);
	y0 = FloatToInt(g_cb3DViewY * height);
	x0 = FloatToInt(g_cb3DViewX * width);
	ScreenShape::Window(camera, cRect(x0, y0, x1, y1)); // PLUS: widescreen
	{ float fov = g_cb3DViewFov; camera->Zoom = fov; }
	camera->SetCameraActive();

	m_OrbitAngle = 0.0f;
	m_OrbitSpeed = CarBuilderAngleStep;
	UpdateCameras(0.0f);
}

// FUNCTION: LEGORACERS2 0x469c10
void cCarBuilderManager::ReturnCameras()
{
	for (int i = 1; i >= 0; i--) {
		if (m_Handles2[i] != -1) {
			cSecondaryManager* mgr = gTheGameManager.pSecondaryManager;
			mgr->ReturnCamera3D(m_Ptrs2[i], m_Handles2[i]);
			m_Handles2[i] = -1;
			m_Ptrs2[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x469c50
void cCarBuilderManager::UpdateCameras(float p_dt)
{
	float dist = 1.0f;
	float scale = 1.0f;
	float zoom = 0.0f;
	Vector off;
	Vector base;

	if (m_Flags & 4) {
		off = CarBuilderCarPosition;
		base = TopDownCameraLookOffsetBuild;
		scale = 1.2f;
	}
	else {
		base = TopDownCameraLookOffsetDisplay;
		off = CarDisplayCarPosition;
		sBrickCreationWrapper* box = m_pCarDisplay->m_pNewCar;
		if (box != 0) {
			if (m_Selected > -1) {
				int index;
				if (m_Selected >= m_CountA) {
					index = 0x25;
				}
				else {
					index = FirstCarsPerWorld[m_Player] + m_Selected;
				}
				zoom = CarDisplayInfo[index * 2];
				if (zoom > 0.001f) {
					dist = 1.0f / zoom;
				}
			}
			scale = dist;
			float w = MaxF(box->CarMaxBound.x, -box->CarMinBound.x);
			if (w > 2.2f) {
				dist = (w * 0.45454544f) * dist;
			}
			float h = box->CarMaxBound.z - box->CarMinBound.z;
			if (h > 6.0f) {
				scale = (h * (1.0f / 6.0f)) * scale; // PORT: times the reciprocal, as VC6 compiled the division
			}
			zoom = (box->CarMinBound.z + box->CarMaxBound.z) * 0.5f + 0.2f;
			if (dist < 1.0f) {
				dist = 1.0f;
			}
			if (scale < 1.0f) {
				scale = 1.0f;
			}
		}
	}

	float middle = 0.0f; // PLUS: how much higher than a car's
	if (m_Special && m_Selected >= 0) { // PLUS
		Vector low, high;
		PlusSpecial::Bounds(m_Selected, low, high);
		float wide = high.x - low.x, length = high.z - low.z, tall = high.y - low.y;
		dist = MaxF(1.0f, MaxF(wide / 4.4f, length / 6.5f)) + tall / 34.0f;
		scale = MaxF(1.0f, MaxF(MaxF(wide, length) / 6.5f, tall / 4.5f));
		zoom = (low.z + high.z) * 0.5f;
		middle = MaxF(0.0f, (low.y + high.y) * 0.5f - 2.0f);
	}
	Vector up = TopDownCameraOffset;
	up *= dist;
	Vector a = off;
	a += up;
	Vector t = base;
	t.z += zoom;
	Vector b = off;
	a += t;
	b += t;
	m_Ptrs2[0]->PointAtThereFromHere(a, b, TopDownCameraUpDir);

	Vector orbit;
	orbit.Set(cos(m_OrbitAngle) * g_carBuilderOrbitRadius, 0.0f, sinf(m_OrbitAngle) * g_carBuilderOrbitRadius);
	orbit.x += ThreeDCameraCircleCentre.x;
	orbit.y += ThreeDCameraCircleCentre.y;
	orbit.z += ThreeDCameraCircleCentre.z;
	orbit *= scale;
	Vector eye = off;
	eye += orbit;
	Vector target = off;
	target += ThreeDCameraTargetOffset;
	target.y += middle; // PLUS
	eye.y += middle;
	m_Ptrs2[1]->PointAtThereFromHere(eye, target, ThreeDCameraUpDir);
	if (SubFrame::On() && !(m_Flags & 4) && m_pFramedCar != m_pCarDisplay->m_pNewCar) { // PLUS: at the new car at once, not in a tick
		m_pFramedCar = m_pCarDisplay->m_pNewCar;
		for (int i = 0; i < 2; i++) {
			if (m_Ptrs2[i]->pPhysicsObject) {
				m_Ptrs2[i]->pPhysicsObject->StoreOldPQ();
			}
		}
	}
	m_OrbitAngle = p_dt * m_OrbitSpeed + m_OrbitAngle;
}

// FUNCTION: LEGORACERS2 0x469fc0
void cCarBuilderManager::SetBricksLeftText()
{
	char buffer[12];
	sprintf(buffer, "x%d", 0x14 - m_pObject->m_numActive);
	m_Counters[1]->SetText((unsigned char*) buffer, 8, 0);
}

// FUNCTION: LEGORACERS2 0x46a000
int cCarBuilderManager::GetState(int& p_out)
{
	p_out = m_Flags;
	int state = m_State;
	if (state == CBS_Menu) {
		return GetChooseBrickState();
	}
	int result = -1;
	switch (state) {
	case CBS_Intro:
		result = CBP_Intro;
		break;
	case CBS_PlaceBrick:
		return CBP_PlaceBrick;
	case CBS_Finished:
		return CBP_Finished;
	}
	return result;
}

// STAND-IN, size fitted: PS2 cCarBuilderManager::GetCarBuilderWorldDir is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (240 bytes, 10 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cCarBuilderManager::GetCarBuilderWorldDir(int, char*)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++;

	return 0;
}

// FUNCTION: LEGORACERS2 0x46a040
int cCarBuilderManager::GetChooseBrickState()
{
	sScrollingMenuItem info;
	int result = -1;
	m_MenuB.GetCurrentSelection(info);
	switch (info.m_Row) {
	case 0:
		result = CBP_TopBar;
		break;
	case CBR_PreBuiltCar:
	case CBR_PlusCar: // PLUS
		result = CBP_PreBuiltCar;
		break;
	case 2:
		result = CBP_BuildStart;
		break;
	case CBR_Chassis:
		result = CBP_Chassis;
		break;
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
		result = CBP_Bricks;
		break;
	case CBR_UseCar:
		result = CBP_UseCar;
		break;
	case CBR_SaveCar:
		result = CBP_SaveCar;
		break;
	case CBR_GarageCar:
		result = CBP_GarageFull;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x46a100
void cCarBuilderManager::GetDriverPos(Vector& p_out)
{
	sScrollingMenuItem info;
	int ok;
	if (m_Flags & 4) {
		m_MenuB.GetCurrentSelection(info);
		if ((info.m_Row == CBR_GarageCar) && (info.m_Creation != 0)) {
			sCarBuilderListEntry* entry = (sCarBuilderListEntry*) info.m_Creation;
			sCarBuilderRec* rec = &entry->m_Recs[entry->m_Index];
			int brick = rec->m_Brick;
			int rotation = rec->m_Rot;
			cLegoUniqueBlocks* blocks = m_pObject->m_pUniqueBricks;
			ok = blocks->FindSeatPosition(brick, rotation, p_out, 1);
		}
		else {
			ok = m_pObject->GetCurrentChassisSeatPos(p_out, 1);
		}
		p_out.x = CarBuilderCarPosition.x + p_out.x;
		p_out.y = CarBuilderCarPosition.y + p_out.y;
		p_out.z = CarBuilderCarPosition.z + p_out.z;
	}
	else {
		ok = 0;
		if (m_Selected > -1 && !m_Special) { // PLUS: the special ones stand without a driver
			sCarBuilderListEntry* entry = (sCarBuilderListEntry*) m_List[m_Selected];
			if (entry) {
				sCarBuilderRec* rec = &entry->m_Recs[entry->m_Index];
				int brick = rec->m_Brick;
				int rotation = rec->m_Rot;
				cLegoUniqueBlocks* blocks = m_pObject->m_pUniqueBricks;
				ok = blocks->FindSeatPosition(brick, rotation, p_out, 1);
				p_out.x = CarDisplayCarPosition.x + p_out.x;
				p_out.y = CarDisplayCarPosition.y + p_out.y;
				p_out.z = CarDisplayCarPosition.z + p_out.z;
			}
		}
	}
	if (ok) {
		return;
	}
	p_out.x = NowhereVec.x;
	p_out.y = NowhereVec.y;
	p_out.z = NowhereVec.z;
}

// GLOBAL: LEGORACERS2 0x546b94
char* ChassisNames[41] = {
	"sandy police chassis", "Chassis beach bug", "Chassis CG4x4", "Chassis digger", "Chassis dumptruck",
	"Chassis firetruck", "Chassis postvan", "Sandy Bonus Car", "arctic utility chassis",
	"arctic skidoo chassis", "arctic buggy chassis", "arctic arm vehicle chassis",
	"arctic outpost chassis", "arctic small skidoo chassis", "arctic surfer",
	"arctic snow plough chassis", "adventures brown pickup chassis", "Chassis Bugatti",
	"Chassis Cattruck", "Chassis dino catcher", "chassis dino chasecar", "Chassis Jeep",
	"Chassis Tritruck", "Chassis Truck", "LOM buggy chassis", "LOM buggy2 chassis",
	"LOM buggy3 chassis", "LOM buggy4 chassis", "lom_hover chassis", "lom_hover2 chassis",
	"lom_hover3 chassis", "lom ATV chassis", "chill_chassis", "duster_chassis", "freeze_chassis",
	"ghost chassis", "lightor_chassis", "snake_chassis", "warrior_chassis", "Rocket Racer Chassis", 0};

// FUNCTION: LEGORACERS2 0x46a200
int cCarBuilderManager::GetChassisIndexFromChassisName(char* p_name)
{
	int i = 0;
	char** entry = ChassisNames;
	do {
		if (!cLegoUniqueBlocks::FindStringInString(*entry, p_name)) {
			entry++;
			i++;
		}
		else {
			return i;
		}
	} while ((intptr_t) entry < (intptr_t) &ChassisNames[41]); // PORT
	return -1;
}

// SYNTHETIC: LEGORACERS2 0x467db0
// cBrickManager::`scalar deleting destructor'
