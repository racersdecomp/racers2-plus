// The chopped vehicles (included by Plus Chop.cpp only): where each of the game's models is cut, and how it goes.
//
// A model's parts are what hangs together in it, numbered in the order of its triangles. A cut takes what lies beyond a plane
// across an axis (0 x, 1 y, 2 z) off a part, as a new part with the next number. A loose piece is one part and the small ones
// next to it on the same bone; of a limb the highest tier goes first. The frame is what never comes off.

const sCut s_TrikeCuts[] = {
	{0, 1, 0.62f}, {36, 2, -1.2f}, {36, 2, -2.0f}, {37, 0, 0.0f}, {37, 2, 0.3f}, {39, 2, 0.3f}, {37, 1, 1.45f}, {39, 1, 1.45f},
	{0, 2, -2.2f},
};
const sLoose s_TrikeLoose[] = {
	{38, 'T', 1}, {36, 'T', 2}, {0, 'T', 2}, {42, 'B', 1}, {43, 'C', 1}, {37, 'B', 2}, {39, 'C', 2}, {40, 'B', 3}, {41, 'C', 3}, {31, 'D', 1},
	{27, 'D', 2}, {32, 'E', 1}, {33, 'E', 1}, {34, 'E', 2}, {35, 'E', 2}, {4, 'G', 1}, {5, 'G', 1}, {14, 'G', 2}, {16, 'G', 2}, {9, 'H', 1},
	{11, 'H', 1}, {8, 'H', 2}, {10, 'H', 2}, {6, 'J', 1}, {7, 'J', 1}, {12, 'W', 1}, {18, 'W', 1}, {20, 'W', 1}, {22, 'J', 2}, {23, 'J', 2},
};
const short s_TrikeFrame[] = {44, 13, 19, 21, 24, 25, 26};
const sWheel s_TrikeWheels[] = {
	{13, 12}, {19, 18}, {21, 20},
};

const sCut s_RedWalkerCuts[] = {
	{0, 2, 3.2f}, {0, 0, -0.52f}, {139, 0, -0.52f}, {1, 2, 1.5f}, {1, 0, -0.52f}, {142, 0, -0.52f}, {40, 1, 7.1f}, {19, 0, -5.4f},
	{4, 2, 5.6f}, {18, 2, -2.1f}, {5, 2, 7.0f}, {31, 1, 6.3f}, {30, 1, 6.3f}, {148, 0, -5.1f}, {149, 0, 5.1f},
};
const sLoose s_RedWalkerLoose[] = {
	{139, 'B', 2}, {141, 'B', 2}, {0, 'B', 2}, {140, 'B', 2}, {145, 'B', 4}, {40, 'B', 3}, {46, 'B', 4}, {41, 'B', 4}, {43, 'B', 4}, {34, 'B', 2},
	{142, 'B', 1}, {144, 'B', 1}, {31, 'L', 1}, {150, 'L', 3}, {64, 'L', 2}, {65, 'L', 3}, {75, 'L', 4}, {54, 'L', 5}, {30, 'R', 1}, {151, 'R', 3},
	{58, 'R', 2}, {59, 'R', 3}, {106, 'R', 5}, {42, 'R', 4}, {146, 'P', 2}, {25, 'P', 3}, {147, 'Q', 2}, {13, 'Q', 3}, {148, 'P', 1}, {152, 'P', 1},
	{33, 'P', 4}, {149, 'Q', 1}, {153, 'Q', 1}, {32, 'Q', 4},
};
const short s_RedWalkerFrame[] = {1, 143, 105, 57, 102, 19, 4, 18, 5};
const short s_RedWalkerGone[] = {131, 132, 133, 134, 135, 136, 137, 138}; // who sits in it in the original
const sJoin s_RedWalkerJoins[] = {
	{79, 140}, {82, 140}, {88, 0}, {91, 0},
};

const sCut s_FourLegsCuts[] = {
	{0, 1, 5.0f}, {144, 2, 1.0f}, {57, 2, -5.6f}, {58, 0, -3.4f}, {66, 0, 3.6f}, {59, 1, 11.8f}, {137, 1, 10.2f}, {67, 0, 5.8f},
	{83, 0, 4.0f}, {88, 0, -5.1f}, {93, 0, -4.9f}, {81, 1, 6.0f},
};
const sLoose s_FourLegsLoose[] = {
	{144, 'S', 1}, {145, 'S', 1}, {3, 'S', 2}, {1, 'S', 3}, {146, 'B', 1}, {147, 'C', 2}, {58, 'C', 1}, {148, 'D', 2}, {66, 'D', 1}, {149, 'B', 3},
	{59, 'B', 2}, {137, 'B', 2}, {150, 'B', 3}, {18, 'G', 1}, {21, 'G', 2}, {24, 'H', 1}, {23, 'H', 2}, {119, 'H', 3}, {129, 'H', 4}, {130, 'H', 4},
	{155, 'K', 1}, {72, 'K', 2}, {75, 'K', 3}, {78, 'K', 4}, {122, 'K', 5}, {131, 'K', 6}, {132, 'K', 6}, {151, 'T', 1}, {152, 'U', 1}, {88, 'V', 1},
	{93, 'W', 1}, {10, 'U', 2}, {29, 'V', 2}, {35, 'T', 2}, {41, 'W', 2},
};
const short s_FourLegsFrame[] = {0, 2, 7, 4, 57, 67, 83, 153, 154, 9, 28, 34, 40, 15, 46, 49, 52};
const short s_FourLegsGone[] = {138, 139, 140, 141, 142, 143}; // who sits in it in the original
const sJoin s_FourLegsJoins[] = {
	{22, 21},
};

// The boulder: the model's faces in their order, two for each side and one for each of the six of its top and bottom. A chip is a
// face or two and what is under them, down to a core which is the same rock, smaller.
const short s_BoulderChips[] = {
	0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
};
const sLoose s_BoulderLoose[] = {
	{0, 'A', 1}, {1, 'B', 1}, {2, 'C', 1}, {3, 'D', 1}, {4, 'E', 1}, {5, 'F', 1}, {6, 'G', 1}, {7, 'H', 1}, {8, 'I', 1}, {9, 'J', 1},
	{10, 'K', 1}, {11, 'L', 1}, {12, 'M', 1}, {13, 'N', 1}, {14, 'O', 1}, {15, 'P', 1}, {16, 'Q', 1}, {17, 'R', 1}, {18, 'S', 1},
	{19, 'T', 1}, {20, 'U', 1}, {21, 'V', 1}, {22, 'W', 1}, {23, 'X', 1},
};
const short s_BoulderFrame[] = {24};

// Whose pilots are not ours.
const short s_BlueMechGone[] = {59, 96, 97, 98, 99, 100, 101, 102, 103, 104};
const short s_HopperGone[] = {65, 66, 67, 68};

#define SIZE(p_array) p_array, sizeof(p_array) / sizeof(p_array[0])
#define MARS "game data\\sounds\\mars\\bluemech\\"

const sGiant s_Giants[] = {
	// The three-wheeler that stands by the shuttle on Mars.
	{"3wheeler", "3-WHEELER", "game data\\lom\\cars\\models\\3wheeler.md2", 0, 0, 0.85f, 0.62f, 0,
		SIZE(s_TrikeCuts), SIZE(s_TrikeLoose), SIZE(s_TrikeFrame), 0, 0, 0, 0, SIZE(s_TrikeWheels),
		0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f, 0, Vector(0.0f, 0.05f, 1.4f), 0.0f, 9.5f, 0.0f, 0.0f, 0.0f, 2.6f, 3.4f, {0, 0}},
	// The red walker that wanders on Mars, as big as it is there.
	{"redwalker", "RED WALKER", "game data\\animation\\red_mech\\redmech.md2", "game data\\animation\\red_mech\\redmech.bsb",
		"game data\\animation\\red_mech\\run_loop.bsa", 1.0f, 0.2f, 0,
		SIZE(s_RedWalkerCuts), SIZE(s_RedWalkerLoose), SIZE(s_RedWalkerFrame), SIZE(s_RedWalkerGone), SIZE(s_RedWalkerJoins), 0, 0,
		0x39c000, 0x210000, 19.5f, 0.35f, 2.2f, 1.5f, 0.0f, 2, Vector(-0.52f, 4.0f, 2.6f), 18.5f, 20.0f, 9.0f, -4.0f, 5.0f, 7.0f, 6.0f,
		{MARS "foot.vag", MARS "pressure.vag"}},
	// The beige one on four legs, which walks the other way in its file.
	{"fourlegs", "MARS CRAWLER", "game data\\animation\\beige_beast\\beige.md2", "game data\\animation\\beige_beast\\beige.bsb",
		"game data\\animation\\beige_beast\\run_loop.bsa", 1.0f, 0.16f, 1,
		SIZE(s_FourLegsCuts), SIZE(s_FourLegsLoose), SIZE(s_FourLegsFrame), SIZE(s_FourLegsGone), SIZE(s_FourLegsJoins), 0, 0,
		0xfc0001f8, 0x90000120, 1.8f, 1.0f, 8.0f, 2.4f, 0.0f, 17, Vector(0.6f, 9.6f, -6.2f), 26.0f, 27.0f, 11.0f, -9.0f, 7.0f, 8.0f, 11.0f,
		{MARS "foot.vag", MARS "pressure.vag"}},
	// One of the loose boulders in the cave behind the waterfall on Mars. Its driver runs on top of it.
	{"boulder", "MARS BOULDER", "game data\\lom\\objects\\models\\waterfall_rock.md2", 0, 0, 0.72f, 0.8f, 0,
		0, 0, SIZE(s_BoulderLoose), SIZE(s_BoulderFrame), 0, 0, 0, 0, 0, 0,
		0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, Vector(0.0f, 0.0f, 0.0f), 0.0f, 13.0f, 2.0f, 2.6f, 0.0f, 4.4f, 4.4f,
		{"game data\\sounds\\car effects\\looped\\grass.vag", "game data\\sounds\\impacts\\col06.vag"}, s_BoulderChips, 0.78f},
	// The champion's of Mars, cut by rule.
	{"bluemech", "BLUE MECH", "game data\\animation\\bluemech\\bluemech.md2", "game data\\animation\\bluemech\\bluemech.bsb",
		"game data\\animation\\bluemech\\run_loop.bsa", 1.0f, 0.2f, 0, 0, 0, 0, c_ruled, 0, 0, SIZE(s_BlueMechGone), 0, 0, 0, 0,
		0xee000, 0x88000, 19.5f, 0.35f, 2.2f, 1.4f, 0.0f, 2, Vector(-0.55f, 12.7f, 2.7f), 18.5f, 20.0f, 9.0f, -4.0f, 5.0f, 7.0f, 6.0f,
		{MARS "foot.vag", MARS "pressure.vag"}},
	// The one on a single leg that hops about there.
	{"marshopper", "MARS HOPPER", "game data\\animation\\hopper\\hopper.md2", "game data\\animation\\hopper\\hopper.bsb",
		"game data\\animation\\hopper\\run_loop.bsa", 0.62f, 0.6f, 0, 0, 0, 0, c_ruled, 0, 0, SIZE(s_HopperGone), 0, 0, 0, 0,
		0, 1, 6.0f, 0.4f, 2.4f, 1.0f, 0.0f, 3, Vector(0.0f, 0.3f, -1.9f), 0.0f, 10.0f, 1.0f, 0.5f, 2.0f, 3.0f, 3.4f,
		{"game data\\sounds\\mars\\frogfoot.vag", "game data\\sounds\\mars\\froghop.vag"}, 0, 0.0f, 0, 1, 1},
};

// --- the machines: stiff models of traffic and of what stands about, cut by rule

#define SANDY "game data\\sandy island\\objects\\models\\"
#define ARCTIC "game data\\arctic\\objects\\models\\"
#define HOVER "game data\\lom\\cars\\models\\"

const sRotor s_CoastRotors[] = {
	{SANDY "cg_chopper_rotor_01.md2", Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 6.2f, 0.0f), 1},
	{SANDY "cg_chopper_rotor_02.md2", Vector(0.0f, 0.0f, 0.0f), Vector(-1.87f, 3.94f, -6.4f), 0},
};
const sRotor s_FireRotors[] = {
	{SANDY "fire_chopper_rotor_01.md2", Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 6.8f, -0.16f), 1},
	{SANDY "fire_chopper_rotor_02.md2", Vector(0.0f, 0.0f, 0.0f), Vector(-1.87f, 5.05f, -6.56f), 0},
};
const sRotor s_PoliceRotors[] = {
	{SANDY "police_chopper rotor.md2", Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 2.9f, 0.0f), 1},
};
const sRotor s_NewsRotors[] = {
	{SANDY "tv_chopper rotor1.md2", Vector(0.0f, 0.0f, 0.0f), Vector(-0.4f, 3.0f, 0.2f), 1},
	{SANDY "tv_chopper rotor2.md2", Vector(0.0f, 0.0f, 0.0f), Vector(1.45f, 0.97f, -5.4f), 0},
};
const sRotor s_ArcticRotors[] = {
	{ARCTIC "heli_blades.md2", Vector(-0.02f, -0.39f, 0.06f), Vector(0.0f, 3.2f, 0.05f), 1},
	{ARCTIC "heli_blades2.md2", Vector(0.01f, 1.66f, -5.89f), Vector(-1.35f, 0.0f, 0.0f), 0},
};
const sRotor s_CargoRotors[] = {
	{ARCTIC "artplaneprop.md2", Vector(4.0f, 2.91f, 2.98f), Vector(0.0f, 0.0f, 0.2f), 2},
	{ARCTIC "artplaneprop.md2", Vector(-3.97f, 2.91f, 2.98f), Vector(0.0f, 0.0f, 0.2f), 2},
};
const sRotor s_SnowRotors[] = {
	{ARCTIC "plane_propellor.md2", Vector(14.0f, 3.3f, -2.0f), Vector(0.0f, 0.0f, 0.0f), 2},
};
const sRotor s_PurpleRotors[] = {
	{HOVER "hover_prop.md2", Vector(-2.38f, 0.69f, -2.02f), Vector(0.0f, 0.0f, 0.0f), 2},
	{HOVER "hover_prop.md2", Vector(2.39f, 0.65f, -2.06f), Vector(0.0f, 0.0f, 0.0f), 2},
};

const sMachine s_Machines[] = {
	// Sandy Bay's traffic.
	{"postvan", "POSTMAN'S VAN", SANDY "postvan.md2", 1, 1.0f, 4, 0.0f, 2.4f, 4.8f, Vector(0.0f, -0.4f, 0.9f), cLegoCar::eEngineSmallDiesel, 0, 0, 0, 0},
	{"towtruck", "TOW TRUCK", SANDY "breakdown_truck.md2", 3, 0.9f, 6, 0.0f, 2.2f, 7.2f, Vector(0.0f, -0.55f, 2.45f), cLegoCar::eEngineBigDiesel, 0, 0, 0, 0},
	{"policecar", "PATROL CAR", SANDY "police_car.md2", 0, 1.0f, 4, 0.0f, 2.0f, 4.3f, Vector(0.0f, -0.55f, 0.0f), cLegoCar::eEnginePetrol2, 0, 0, 0, 0},
	{"towncar", "TOWN CAR", SANDY "car_type02.md2", 1, 1.0f, 4, 0.0f, 2.8f, 4.0f, Vector(0.0f, -0.55f, -0.3f), cLegoCar::eEnginePetrol1, 0, 0, 0, 0},
	{"coastcar", "COAST GUARD CAR", SANDY "cg_4x4.md2", 1, 1.0f, 4, 0.0f, 2.0f, 4.8f, Vector(0.0f, -1.2f, 0.2f), cLegoCar::eEnginePetrol1, 0, 0, 0, 0},
	{"coasttrike", "COAST GUARD TRIKE", SANDY "cg_trike.md2", 1, 1.0f, 3, 0.0f, 2.0f, 4.2f, Vector(0.0f, 1.0f, -0.1f), cLegoCar::eEngineTwoStroke, 0, 0, 0, 0},
	{"digger", "DIGGER", SANDY "digger.md2", 1, 0.9f, 4, 0.0f, 2.2f, 6.0f, Vector(0.0f, -0.45f, 0.1f), cLegoCar::eEngineBigDiesel, 0, 0, 0, 0},
	{"dumper", "DUMPER", SANDY "dumper.md2", 1, 0.95f, 6, 0.0f, 3.0f, 7.3f, Vector(0.0f, -0.4f, 2.0f), cLegoCar::eEngineBigDiesel, 0, 0, 0, 0},
	{"sitedumper", "SITE DUMPER", SANDY "small_dumptruck.md2", 1, 1.0f, 4, 0.0f, 2.4f, 3.7f, Vector(0.0f, 0.0f, -0.6f), cLegoCar::eEngineSmallDiesel, 0, 0, 0, 0},
	// Its harbour and its sky.
	{"lifeboat", "LIFEBOAT", SANDY "cg_boat.md2", 1, 0.28f, 0, 0.25f, 2.7f, 8.1f, Vector(0.0f, -1.2f, 0.6f), cLegoCar::eEngineBoat, 0, 0, 0, 0},
	{"dinghy", "DINGHY", SANDY "dingy.md2", 1, 1.0f, 0, 0.25f, 2.8f, 4.8f, Vector(0.0f, -0.3f, -0.8f), cLegoCar::eEngineBoat, 0, 0, 0, 0},
	{"firedinghy", "FIRE DINGHY", SANDY "fire_dingy.md2", 1, 1.0f, 0, 0.25f, 2.8f, 5.0f, Vector(0.0f, -0.3f, -0.8f), cLegoCar::eEngineBoat, 0, 0, 0, 0},
	{"coastheli", "COAST GUARD COPTER", SANDY "cg_chopper.md2", 0, 0.5f, 0, 0.5f, 2.8f, 6.5f, Vector(0.0f, 1.6f, 1.0f), cLegoCar::eEngineHelicopter, s_CoastRotors, 2, 0, 0},
	{"fireheli", "FIRE COPTER", SANDY "fire_chopper.md2", 0, 0.5f, 0, 0.5f, 3.0f, 6.5f, Vector(0.0f, 1.8f, 1.0f), cLegoCar::eEngineHelicopter, s_FireRotors, 2, 0, 0},
	{"policeheli", "POLICE COPTER", SANDY "police_chopper.md2", 0, 0.5f, 0, 0.5f, 2.6f, 6.0f, Vector(0.0f, -1.3f, 1.0f), cLegoCar::eEngineHelicopter, s_PoliceRotors, 1, 0, 0},
	{"newsheli", "NEWS COPTER", SANDY "tv_chopper.md2", 0, 0.5f, 0, 0.5f, 2.8f, 6.5f, Vector(0.0f, -1.2f, 1.0f), cLegoCar::eEngineHelicopter, s_NewsRotors, 2, 0, 0},
	// Dino Island.
	{"transporter", "DINO TRANSPORTER", "game data\\adventurers\\objects\\models\\transporter_truck.md2", 2, 0.65f, 8, 0.0f, 1.9f, 9.4f,
		Vector(0.0f, -0.2f, 5.2f), cLegoCar::eEngineBigDiesel, 0, 0, 0, 0},
	// The Arctic.
	{"arcticheli", "ARCTIC COPTER", ARCTIC "helecopter2.md2", 0, 0.62f, 0, 0.5f, 2.2f, 6.6f, Vector(0.0f, -0.8f, 0.7f), cLegoCar::eEngineHelicopter, s_ArcticRotors, 2, 0, 0},
	{"cargoplane", "CARGO PLANE", ARCTIC "artplane.md2", 0, 0.34f, 4, 0.0f, 4.4f, 5.0f, Vector(0.0f, 2.4f, 0.0f), cLegoCar::eEnginePlane, s_CargoRotors, 2, 0, 0},
	{"snowplane", "SNOW PLANE", ARCTIC "plane.md2", 2, 0.3f, 2, 0.0f, 3.6f, 5.4f, Vector(2.0f, 3.5f, 6.0f), cLegoCar::eEnginePlane, s_SnowRotors, 1, 0, 0},
	{"submarine", "SUBMARINE", ARCTIC "submarine.md2", 0, 0.42f, 0, 0.35f, 2.5f, 7.9f, Vector(0.0f, 3.3f, -1.7f), cLegoCar::eEngineSubmarine, 0, 0, 0, 0},
	// What the Martians fly.
	{"redhover", "RED HOVERER", HOVER "red_hoverer.md2", 0, 0.5f, 0, 0.6f, 5.0f, 6.0f, Vector(0.0f, 0.2f, 1.6f), cLegoCar::eEngineUfo, 0, 0, 0, 0},
	{"bluehover", "BLUE HOVERER", HOVER "blue_hover.md2", 0, 0.75f, 0, 0.6f, 5.0f, 4.4f, Vector(0.0f, 1.8f, 0.4f), cLegoCar::eEngineUfo, 0, 0, 0, 0},
	{"purplehover", "PURPLE HOVERER", HOVER "purp_hover.md2", 0, 0.9f, 0, 0.6f, 4.6f, 5.0f, Vector(0.0f, 0.0f, 0.2f), cLegoCar::eEngineUfo, s_PurpleRotors, 2, 0, 0},
	{"beigehover", "BEIGE HOVERER", HOVER "beige_hover.md2", 0, 0.75f, 0, 0.6f, 4.0f, 6.0f, Vector(0.0f, -1.6f, 2.4f), cLegoCar::eEngineUfo, 0, 0, 0, 0},
	{"spacebuggy", "SPACE BUGGY", HOVER "space_buggy.md2", 0, 1.6f, 4, 0.0f, 2.7f, 4.4f, Vector(0.0f, 0.5f, 0.0f), cLegoCar::eEngineTwoStroke, 0, 0, 0, 0},
};

// --- the hidden planes (Plus Plane.cpp): no cars, so none of the menus' either. Cut as the machines are.

const sRotor s_SeaRotors[] = { // in the model itself
	{0, Vector(0.0f, 0.0f, 3.38f), Vector(3.0f, -0.08f, 3.5f), 2},
	{0, Vector(0.0f, 0.0f, 3.38f), Vector(-3.0f, -0.08f, 3.5f), 2},
};

const sMachine s_Planes[] = {
	{"lightplane", "", ARCTIC "plane.md2", 2, 0.5f, 0, 0.0f, 6.0f, 9.0f, Vector(2.0f, 3.5f, 6.0f), cLegoCar::eEnginePlane, s_SnowRotors, 1, 0, 0},
	{"arcticplane", "", ARCTIC "artplane.md2", 0, 0.55f, 0, 0.0f, 7.0f, 8.0f, Vector(0.0f, 2.4f, 0.0f), cLegoCar::eEnginePlane, s_CargoRotors, 2, 0, 0},
	{"seaplane", "", "game data\\adventurers\\objects\\models\\large_sea_plane.md2", 0, 0.75f, 0, 0.0f, 7.0f, 8.0f, Vector(0.0f, -0.3f, 1.6f), cLegoCar::eEnginePlane, s_SeaRotors, 2, 0, 0},
	{"shuttle", "", "game data\\lom\\objects\\models\\shuttle.md2", 0, 0.42f, 0, 0.0f, 6.0f, 12.0f, Vector(0.0f, 2.2f, 10.0f), cLegoCar::eEnginePlane, 0, 0, 0, 0},
	{"redjet", "", HOVER "red_hoverer.md2", 0, 0.8f, 0, 0.0f, 8.0f, 9.0f, Vector(0.0f, 0.2f, 1.6f), cLegoCar::eEngineUfo, 0, 0, 0, 0},
};
