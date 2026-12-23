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
};
