// The brick walker's layout (included by Plus Brick Walker.cpp only). Numbers are the game's own piece numbers, as in a
// saved car; places are ours. Lengths: a stud is 0.4, a brick 0.48 high, a plate 0.16. A piece's +z is its long side in
// most models, some lie along x; the comments give the size as x * z in studs before the turn.

const float Scale = 0.22f;       // of the scenery's red mech: its bones
const float GroundY = -0.45f;    // the road, from the car's body
const float FootHeight = 0.2f;   // the foot bone above the sole
const float WalkSpeed = 5.0f;    // units a second at the walk clip's own rate
const Vector Seat(0.0f, -0.62f, 0.0f); // the driver, from the chest bone

// What can come off, the first first. At most 35: a set holds 36 with the chassis.
const sPiece s_Pieces[] = {
	{319, Chest, Vector(-0.6f, 1.75f, -0.9f), 0, 0}, // aerial
	{282, ForearmR, Vector(-2.1f, 0.0f, -0.35f), 3, 0}, // right gun
	{225, Chest, Vector(0.0f, 1.55f, 0.0f), 0, 0}, // beacon on the roof
	{144, ForearmL, Vector(0.8f, 0.4f, -0.35f), 1, 0}, // left arm, top
	{231, Chest, Vector(0.0f, 1.15f, -0.1f), 0, 0}, // roof, 4 x 4
	{265, ShoulderR, Vector(0.0f, -0.1f, -0.35f), 1, 0}, // right shoulder
	{282, ForearmL, Vector(2.1f, 0.0f, -0.35f), 1, 0}, // left gun
	{300, Chest, Vector(0.0f, 0.3f, 0.95f), 0, 0}, // windscreen
	{144, ForearmR, Vector(-0.8f, 0.4f, -0.35f), 3, 0}, // right arm, top
	{265, ShoulderL, Vector(0.0f, -0.1f, -0.35f), 1, 0}, // left shoulder
	{119, Chest, Vector(0.0f, 0.86f, -0.95f), 0, 0}, // back, four beige bricks
	{120, ForearmR, Vector(-0.8f, 0.0f, -0.35f), 0, 0}, // right arm, 4 x 1
	{164, Chest, Vector(1.0f, 0.1f, 0.3f), 0, 0}, // left side, top
	{144, FootR, Vector(0.0f, 0.2f, -0.05f), 2, 0}, // right heel
	{119, Chest, Vector(0.0f, 0.38f, -0.95f), 0, 0},
	{120, ForearmL, Vector(0.8f, 0.0f, -0.35f), 0, 0}, // left arm, 4 x 1
	{164, Chest, Vector(-1.0f, 0.1f, 0.3f), 0, 0}, // right side, top
	{265, ShinL, Vector(0.0f, 0.05f, 0.1f), 0, 0}, // left knee
	{184, Chest, Vector(0.0f, -0.14f, 1.5f), 0, 0}, // nose, 4 x 3 slope
	{144, FootL, Vector(0.0f, 0.2f, -0.05f), 2, 0}, // left heel
	{119, Chest, Vector(0.0f, -0.1f, -0.95f), 0, 0},
	{265, ShinR, Vector(0.0f, 0.05f, 0.1f), 0, 0}, // right knee
	{47, AnkleL, Vector(0.0f, -0.03f, 0.74f), 0, 43}, // left instep
	{119, Chest, Vector(0.0f, -0.58f, -0.95f), 0, 0},
	{47, AnkleR, Vector(0.0f, -0.03f, 0.74f), 0, 43}, // right instep
	{67, Chest, Vector(-1.0f, -0.38f, 0.1f), 0, 0}, // right side, 1 x 4
	{47, ShinL, Vector(0.0f, -0.62f, 0.44f), 0, 90}, // left shin
	{67, Chest, Vector(1.0f, -0.38f, 0.1f), 0, 0}, // left side, 1 x 4
	{47, ShinR, Vector(0.0f, -0.62f, 0.44f), 0, 90}, // right shin
	{154, Hips, Vector(0.0f, 0.0f, 0.6f), 0, 0}, // loin, front
	{47, ThighR, Vector(-0.4f, 0.0f, 0.35f), 0, 0}, // right thigh
	{154, Hips, Vector(0.0f, 0.0f, -0.6f), 2, 0}, // loin, back
	{47, ThighL, Vector(0.4f, 0.0f, 0.35f), 0, 0}, // left thigh
	{154, FootR, Vector(0.0f, 0.2f, 0.55f), 0, 0}, // right toes
	{154, FootL, Vector(0.0f, 0.2f, 0.55f), 0, 0}, // left toes
};

// The frame, which never comes off.
const sPiece s_Frame[] = {
	{65, Hips, Vector(0.0f, 0.0f, 0.0f), 1, 0},          // hip axle, 1 x 4
	{256, Waist, Vector(0.0f, 0.05f, -0.1f), 0, 0},      // spine
	{256, Waist, Vector(0.0f, 0.53f, -0.1f), 0, 0},
	{276, Chest, Vector(0.0f, -0.62f, 0.1f), 0, 0},      // cockpit tub, 4 x 6
	{45, ThighR, Vector(0.0f, 0.0f, 0.33f), 0, 0},
	{45, ThighL, Vector(0.0f, 0.0f, 0.33f), 0, 0},
	{55, ShinR, Vector(0.0f, -0.62f, 0.0f), 0, 90},
	{55, ShinL, Vector(0.0f, -0.62f, 0.0f), 0, 90},
	{55, AnkleR, Vector(0.0f, -0.38f, 0.41f), 0, 43},
	{55, AnkleL, Vector(0.0f, -0.38f, 0.41f), 0, 43},
	{122, FootR, Vector(0.0f, -0.12f, 0.15f), 0, 0},     // sole, 2 x 4 plate
	{122, FootL, Vector(0.0f, -0.12f, 0.15f), 0, 0},
};
