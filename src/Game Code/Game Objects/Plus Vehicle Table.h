// The vehicles (included by Plus Vehicle.cpp only). Brick numbers are the game's own, as in a saved car.

// What flies off, from within the model: it is there to be lost, and to come back in the repair lane.
const sBrick s_BlimpBricks[] = {
	{124, 0, Vector(0.0f, 0.8f, 0.0f)}, // 4x2 grey
	{124, 0, Vector(0.0f, 1.8f, 0.8f)}, // 4x2 grey
	{124, 0, Vector(0.0f, 1.8f, -0.8f)}, // 4x2 grey
	{120, 0, Vector(0.4f, 1.3f, 0.0f)}, // 4x1 grey
	{120, 0, Vector(-0.4f, 1.3f, 0.0f)}, // 4x1 grey
	{117, 0, Vector(0.4f, 2.2f, 0.4f)}, // 2x2 grey thin
	{117, 0, Vector(-0.4f, 2.2f, -0.4f)}, // 2x2 grey thin
	{116, 0, Vector(0.0f, 0.5f, 0.4f)}, // 2x2 brown
	{207, 0, Vector(0.0f, 0.5f, 1.2f)}, // 2x1 sloped brown
	{125, 0, Vector(0.0f, 2.4f, -1.4f)}, // 4x2 red thin
	{209, 0, Vector(0.0f, 1.3f, 1.5f)}, // 2x1 sloped grey
	{78, 0, Vector(0.0f, 0.5f, -1.2f)}, // 2x1 grey grooved
};

// The beasts' shards, knocked off and back again like bricks: pieces in their colours, the same places for all.
const sBrick s_IceShards[] = {
	{175, 0, Vector(0.0f, 1.0f, 1.0f)},
	{212, 1, Vector(0.6f, 1.2f, 0.4f)},
	{180, 2, Vector(-0.6f, 1.2f, 0.4f)},
	{185, 3, Vector(0.7f, 1.8f, 0.0f)},
	{141, 0, Vector(-0.7f, 1.8f, 0.0f)},
	{212, 1, Vector(0.0f, 2.0f, 0.6f)},
	{175, 2, Vector(0.4f, 2.4f, 0.0f)},
	{212, 3, Vector(-0.4f, 2.4f, 0.0f)},
	{180, 0, Vector(0.0f, 2.8f, 0.0f)},
	{185, 1, Vector(0.5f, 1.4f, -0.6f)},
	{141, 2, Vector(-0.5f, 1.4f, -0.6f)},
	{212, 3, Vector(0.0f, 1.8f, -0.7f)},
	{175, 0, Vector(0.5f, 0.7f, 0.5f)},
	{212, 1, Vector(-0.5f, 0.7f, 0.5f)},
	{180, 2, Vector(0.5f, 0.7f, -0.5f)},
	{185, 3, Vector(-0.5f, 0.7f, -0.5f)},
	{141, 0, Vector(0.8f, 1.6f, 0.5f)},
	{212, 1, Vector(-0.8f, 1.6f, 0.5f)},
};

const sBrick s_BrownShards[] = {
	{207, 0, Vector(0.0f, 1.0f, 1.0f)},
	{116, 1, Vector(0.6f, 1.2f, 0.4f)},
	{207, 2, Vector(-0.6f, 1.2f, 0.4f)},
	{116, 3, Vector(0.7f, 1.8f, 0.0f)},
	{207, 0, Vector(-0.7f, 1.8f, 0.0f)},
	{116, 1, Vector(0.0f, 2.0f, 0.6f)},
	{207, 2, Vector(0.4f, 2.4f, 0.0f)},
	{116, 3, Vector(-0.4f, 2.4f, 0.0f)},
	{207, 0, Vector(0.0f, 2.8f, 0.0f)},
	{116, 1, Vector(0.5f, 1.4f, -0.6f)},
	{207, 2, Vector(-0.5f, 1.4f, -0.6f)},
	{116, 3, Vector(0.0f, 1.8f, -0.7f)},
	{207, 0, Vector(0.5f, 0.7f, 0.5f)},
	{116, 1, Vector(-0.5f, 0.7f, 0.5f)},
	{207, 2, Vector(0.5f, 0.7f, -0.5f)},
	{116, 3, Vector(-0.5f, 0.7f, -0.5f)},
	{207, 0, Vector(0.8f, 1.6f, 0.5f)},
	{116, 1, Vector(-0.8f, 1.6f, 0.5f)},
};

const sBrick s_GreyShards[] = {
	{124, 0, Vector(0.0f, 1.0f, 1.0f)},
	{120, 1, Vector(0.6f, 1.2f, 0.4f)},
	{117, 2, Vector(-0.6f, 1.2f, 0.4f)},
	{209, 3, Vector(0.7f, 1.8f, 0.0f)},
	{78, 0, Vector(-0.7f, 1.8f, 0.0f)},
	{124, 1, Vector(0.0f, 2.0f, 0.6f)},
	{120, 2, Vector(0.4f, 2.4f, 0.0f)},
	{117, 3, Vector(-0.4f, 2.4f, 0.0f)},
	{209, 0, Vector(0.0f, 2.8f, 0.0f)},
	{78, 1, Vector(0.5f, 1.4f, -0.6f)},
	{124, 2, Vector(-0.5f, 1.4f, -0.6f)},
	{120, 3, Vector(0.0f, 1.8f, -0.7f)},
	{117, 0, Vector(0.5f, 0.7f, 0.5f)},
	{209, 1, Vector(-0.5f, 0.7f, 0.5f)},
	{78, 2, Vector(0.5f, 0.7f, -0.5f)},
	{124, 3, Vector(-0.5f, 0.7f, -0.5f)},
	{120, 0, Vector(0.8f, 1.6f, 0.5f)},
	{117, 1, Vector(-0.8f, 1.6f, 0.5f)},
};

#define VOICES "game data\\sounds\\voices\\ingame char spots\\berg\\"
#define DINOS "game data\\sounds\\adventure\\"
#define FOOT "game data\\sounds\\mars\\bluemech\\foot.vag" // what the game's own T-Rex and stegosaurus tread with

const sBeast s_Berg = {"theberg\\theberg", "IDLE_LOOP", "RUN_LOOP", 1.0f, 1.0f, 1.85f, 0.0f, Vector(1.35f, 1.5f, 1.2f), 18.0f, 0.4f,
	4.0f, 0.0f, 5.0f, 0, 1.0f, 0.0f, 0, 1.2f, 1.8f, 1.0f, 0xffffffff,
	{"game data\\sounds\\footstep\\grass07.vag", VOICES "berg_ow.vag", VOICES "bergwoah.vag", 0}};

// Dino Island's. The T-Rex runs as its clip does. The clips of the two on four legs are a slow walk: they are played
// faster, with a longer stride. The pteranodon's run is its flight.
const sBeast s_TRex = {"t-rex\\t-rex", "IDLE_LOOP", "RUN_LOOP", 0.48f, 0.4f, 5.0f, -1.6f, Vector(1.2f, 1.5f, 1.9f), 11.3f, 0.4f, 4.5f,
	3.0f, 17.0f, 0, 1.0f, 0.0f, 0, 2.0f, 1.8f, 1.0f, 0xff7a8a50, {FOOT, DINOS "bigroar.vag", DINOS "bigroar.vag", DINOS "bigroar.vag"}};
const sBeast s_Stegosaurus = {"stegosaurus\\steg1", 0, "RUN_LOOP", 0.55f, 0.46f, 5.3f, 0.5f, Vector(1.2f, 1.45f, 1.9f), 3.3f, 0.4f, 7.0f,
	0.0f, 15.0f, 12, 1.8f, 0.35f, 0, 1.6f, 1.6f, 0.75f, 0xff7a5a38, {FOOT, DINOS "triroar.vag", DINOS "triroar.vag", DINOS "triroar.vag"}};
const sBeast s_Triceratops = {"triceratops\\triceratops", 0, "RUN_LOOP", 0.55f, 0.46f, 5.0f, 0.5f, Vector(1.2f, 1.4f, 1.9f), 3.3f, 0.4f, 7.0f,
	0.0f, 30.0f, 12, 1.8f, 0.35f, 0, 1.4f, 1.6f, 1.0f, 0xff606468, {FOOT, DINOS "triroar.vag", DINOS "triroar.vag", DINOS "triroar.vag"}};
const sBeast s_Pteranodon = {"ptera\\ptera", 0, "RUN_LOOP", 0.8f, 0.75f, 3.1f, 0.0f, Vector(1.2f, 1.45f, 1.6f), 25.0f, 0.7f, 1.8f,
	0.0f, 5.0f, 0, 1.0f, 0.0f, 1, 1.2f, 1.6f, 1.0f, 0xff7a5a38, {0, DINOS "bigbird1.vag", DINOS "bigbird3.vag", DINOS "bigbird2.vag"}};

// The Arctic's.
#define ICE "game data\\sounds\\arctic\\"
const sBeast s_PolarBear = {"polar_bear\\polar_bear", 0, "RUN_LOOP", 1.9f, 1.5f, 1.27f, 0.0f, Vector(1.2f, 1.45f, 1.9f), 8.5f, 0.4f, 3.0f,
	1.0f, 8.0f, 12, 1.2f, 0.1f, 0, 1.4f, 1.6f, 1.0f, 0xffe8ecf0, {FOOT, ICE "pbear03.vag", ICE "pbear01.vag", ICE "pbear05.vag"}, 6};
const sBeast s_Albatross = {"albatros\\albatros", 0, "RUN_LOOP", 1.5f, 1.1f, 1.8f, 0.0f, Vector(1.2f, 1.45f, 1.5f), 15.0f, 0.6f, 1.9f,
	0.0f, 5.0f, 0, 1.0f, 0.0f, 1, 1.0f, 1.6f, 1.3f, 0xffc0c4c8, {0, DINOS "bigbird1.vag", DINOS "bigbird3.vag", DINOS "bigbird2.vag"}};
const sBeast s_TyreMan = {"tyreman\\tyreman", "IDLE_LOOP", "RUN_LOOP", 1.05f, 0.95f, 1.83f, -0.4f, Vector(1.4f, 1.5f, 1.2f), 7.5f, 0.4f,
	4.0f, 1.0f, 8.0f, 0, 1.0f, 0.0f, 0, 1.2f, 1.8f, 0.8f, 0xffffffff, {FOOT, ICE "pbear03.vag", ICE "pbear01.vag", ICE "pbear05.vag"}};

const sInfo s_Infos[c_kinds] = {
	{"berg", "BERG", &s_Berg, 24, 24, s_IceShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	// Sandy Bay's Adventurers airship, its two propellers as SANDY.WRL places and turns them.
	{"blimp", "BLIMP", 0, 9, 9, s_BlimpBricks, 12, 11.0f, 8.0f, 6.0f, 0.35f, 3,
		{{"game data\\sandy island\\objects\\models\\air_ship.md2", Vector(0.0f, 0.0f, 0.0f), 0.0f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", Vector(-2.416f, -3.012f, -7.005f), 13.09f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", Vector(2.296f, -3.005f, -7.006f), 13.09f}}},
	{"trex", "T-REX", &s_TRex, 24, 24, s_GreyShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"stegosaurus", "STEGOSAURUS", &s_Stegosaurus, 24, 24, s_BrownShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"triceratops", "TRICERATOPS", &s_Triceratops, 24, 24, s_GreyShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"pteranodon", "PTERANODON", &s_Pteranodon, 24, 24, s_BrownShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"polarbear", "POLAR BEAR", &s_PolarBear, 24, 24, s_IceShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"albatross", "ALBATROSS", &s_Albatross, 24, 24, s_IceShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	{"icemonster", "ICE MONSTER", &s_TyreMan, 24, 24, s_IceShards, 18, 11.0f, 0.0f, 0.0f, 0.0f, 0},
};
