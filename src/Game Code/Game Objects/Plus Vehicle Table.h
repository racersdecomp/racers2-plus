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

const sInfo s_Infos[c_kinds] = {
	{"berg", "BERG", 24, 24, 0, 0, 11.0f, 0.0f, 0.0f, 0.0f, 0},
	// Sandy Bay's Adventurers airship, its two propellers as SANDY.WRL places and turns them.
	{"blimp", "BLIMP", 9, 9, s_BlimpBricks, 12, 11.0f, 8.0f, 6.0f, 0.35f, 3,
		{{"game data\\sandy island\\objects\\models\\air_ship.md2", Vector(0.0f, 0.0f, 0.0f), 0.0f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", Vector(-2.416f, -3.012f, -7.005f), 13.09f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", Vector(2.296f, -3.005f, -7.006f), 13.09f}}},
};
