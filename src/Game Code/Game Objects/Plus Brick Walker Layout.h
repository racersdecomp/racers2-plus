// The brick walkers (included by Plus Brick Walker.cpp only). Another walker is another table here and a line in s_Layouts.
//
// Brick numbers are the game's own, as in a saved car; places are ours. A stud is 0.4, a brick 0.48 high, a plate 0.16.
// A place is the piece's middle, from its joint, with the walker in the pose of its joints below; +z ahead, +x left, y up.
// Most pieces' long side lies along z, some along x: the comments give the size along x * z in studs before the turn.
//
// At most 35 pieces can come off (a set holds 36 with the chassis; it is also the saved and the network format) and 24
// are the frame. Pieces of a limb hold each other: only those of the highest tier still on can come off.

enum eJoint {
	Hips,
	Body,
	ArmR, // x < 0
	ArmL,
	Leg // four for each leg: thigh, shin, ankle, foot
};
enum eLegJoint { Thigh, Shin, Ankle, Foot };
enum { c_legs = 4, c_joints = Leg + 4 * c_legs, c_pieces = 35, c_frame = 24, c_sounds = 4 };

enum eLimb { LimbTop, LimbNose, LimbSide, LimbHips, LimbArmR, LimbArmL, LimbLegR, LimbLegL };

struct sPiece {
	short m_Brick;
	short m_Joint;
	Vector m_At;
	short m_Quarter; // quarter turns about the vertical, as a car's bricks
	short m_Pitch;   // then degrees about x: the shins lean
	short m_Limb;
	short m_Tier;
};

struct sLeg {
	Vector m_Hip;     // from the hips
	float m_Phase;    // when it steps, 0 to 1 of a stride
	float m_NeutralZ; // where it stands, ahead of its hip
};

struct sLayout {
	const char* m_Name;  // /playas
	const char* m_Title; // the menus'
	const sPiece* m_pPieces;
	int m_numPieces;
	const sPiece* m_pFrame;
	int m_numFrame;
	Vector m_Body, m_ArmR, m_ArmL; // from the hips
	const sLeg* m_pLegs;
	int m_numLegs;
	Vector m_Knee, m_Ankle, m_Foot; // from the hip, in the pose that the pieces' places are for
	float m_FootHeight;  // the foot's joint over the ground
	float m_StandHeight; // the hips over the foot's joint
	float m_Reach;       // how far the ground passes under a foot that is down, at most
	float m_BobsPerStride;
	Vector m_Seat;       // the driver, from the body's joint
	float m_CamLength;   // of a car for which the camera would stand right
	const char* m_Sounds[c_sounds]; // a foot comes down (two, in turn), one is lifted, it starts to walk
};

#define RLEG(p_part) (Leg + p_part)
#define LLEG(p_part) (Leg + 4 + p_part)

// --- The red mech, two legs, after the one that walks on Mars.

const sPiece s_RedMechPieces[] = {
	{319, Body, Vector(-0.6f, 3.19f, -0.9f), 0, 0, LimbTop, 6},     // aerial
	{282, ArmR, Vector(-0.35f, 0.0f, 2.1f), 0, 0, LimbArmR, 3},     // right gun
	{225, Body, Vector(0.0f, 2.99f, 0.0f), 0, 0, LimbTop, 6},       // beacon on the roof
	{144, ArmL, Vector(0.35f, 0.4f, 0.8f), 0, 0, LimbArmL, 3},      // left arm, top
	{231, Body, Vector(0.0f, 2.59f, -0.1f), 0, 0, LimbTop, 5},      // roof, 4 x 4
	{282, ArmL, Vector(0.35f, 0.0f, 2.1f), 0, 0, LimbArmL, 3},      // left gun
	{300, Body, Vector(0.0f, 1.74f, 0.95f), 0, 0, LimbNose, 2},     // windscreen
	{144, ArmR, Vector(-0.35f, 0.4f, 0.8f), 0, 0, LimbArmR, 3},     // right arm, top
	{119, Body, Vector(0.02f, 2.30f, -0.95f), 0, 0, LimbTop, 4},     // back, four beige bricks; a hair aside: no two faces in one plane
	{120, ArmR, Vector(-0.35f, 0.0f, 0.8f), 1, 0, LimbArmR, 2},     // right arm, 4 x 1
	{164, Body, Vector(1.0f, 1.54f, 0.3f), 0, 0, LimbSide, 2},      // left side, top
	{144, RLEG(Foot), Vector(0.0f, 0.2f, -0.05f), 2, 0, LimbLegR, 1}, // right heel
	{119, Body, Vector(0.02f, 1.82f, -0.95f), 0, 0, LimbTop, 3},
	{120, ArmL, Vector(0.35f, 0.0f, 0.8f), 1, 0, LimbArmL, 2},      // left arm, 4 x 1
	{164, Body, Vector(-1.0f, 1.54f, 0.3f), 0, 0, LimbSide, 2},     // right side, top
	{265, LLEG(Shin), Vector(0.0f, 0.05f, 0.1f), 0, 0, LimbLegL, 2}, // left knee
	{184, Body, Vector(0.0f, 1.30f, 1.5f), 0, 0, LimbNose, 1},      // nose, 4 x 3 slope
	{265, ArmR, Vector(-0.35f, 0.44f, 0.0f), 0, 0, LimbArmR, 1},    // right shoulder
	{144, LLEG(Foot), Vector(0.0f, 0.2f, -0.05f), 2, 0, LimbLegL, 1}, // left heel
	{119, Body, Vector(0.02f, 1.34f, -0.95f), 0, 0, LimbTop, 2},
	{265, RLEG(Shin), Vector(0.0f, 0.05f, 0.1f), 0, 0, LimbLegR, 2}, // right knee
	{265, ArmL, Vector(0.35f, 0.44f, 0.0f), 0, 0, LimbArmL, 1},     // left shoulder
	{47, LLEG(Ankle), Vector(0.02f, -0.03f, 0.74f), 0, 43, LimbLegL, 1}, // left instep
	{119, Body, Vector(0.02f, 0.86f, -0.95f), 0, 0, LimbTop, 1},
	{47, RLEG(Ankle), Vector(-0.02f, -0.03f, 0.74f), 0, 43, LimbLegR, 1}, // right instep
	{67, Body, Vector(-1.0f, 1.06f, 0.1f), 0, 0, LimbSide, 1},      // right side, 1 x 4
	{47, LLEG(Shin), Vector(0.02f, -0.62f, 0.44f), 0, 90, LimbLegL, 1}, // left shin
	{67, Body, Vector(1.0f, 1.06f, 0.1f), 0, 0, LimbSide, 1},       // left side, 1 x 4
	{47, RLEG(Shin), Vector(-0.02f, -0.62f, 0.44f), 0, 90, LimbLegR, 1}, // right shin
	{154, Hips, Vector(0.0f, 0.0f, 0.6f), 0, 0, LimbHips, 1},       // loin, front
	{47, RLEG(Thigh), Vector(-0.4f, 0.0f, 0.35f), 0, 0, LimbLegR, 1}, // right thigh
	{154, Hips, Vector(0.0f, 0.0f, -0.6f), 2, 0, LimbHips, 1},      // loin, back
	{47, LLEG(Thigh), Vector(0.4f, 0.0f, 0.35f), 0, 0, LimbLegL, 1}, // left thigh
	{154, RLEG(Foot), Vector(0.0f, 0.2f, 0.55f), 0, 0, LimbLegR, 1}, // right toes
	{154, LLEG(Foot), Vector(0.0f, 0.2f, 0.55f), 0, 0, LimbLegL, 1}, // left toes
};

const sPiece s_RedMechFrame[] = {
	{65, Hips, Vector(0.0f, 0.0f, 0.0f), 1, 0},     // hip axle, 1 x 4
	{256, Body, Vector(0.0f, 0.05f, -0.1f), 0, 0},  // spine
	{256, Body, Vector(0.0f, 0.53f, -0.1f), 0, 0},
	{276, Body, Vector(0.0f, 0.82f, 0.1f), 0, 0},   // cockpit tub, 4 x 6
	{45, RLEG(Thigh), Vector(0.0f, 0.0f, 0.33f), 0, 0},
	{45, LLEG(Thigh), Vector(0.0f, 0.0f, 0.33f), 0, 0},
	{40, RLEG(Shin), Vector(0.0f, 0.0f, 0.0f), 0, 45},  // the knees, whatever they bend
	{40, LLEG(Shin), Vector(0.0f, 0.0f, 0.0f), 0, 45},
	{55, RLEG(Shin), Vector(0.0f, -0.62f, 0.0f), 0, 90},
	{55, LLEG(Shin), Vector(0.0f, -0.62f, 0.0f), 0, 90},
	{40, RLEG(Ankle), Vector(0.0f, 0.0f, 0.0f), 0, 0},
	{40, LLEG(Ankle), Vector(0.0f, 0.0f, 0.0f), 0, 0},
	{55, RLEG(Ankle), Vector(0.0f, -0.38f, 0.41f), 0, 43},
	{55, LLEG(Ankle), Vector(0.0f, -0.38f, 0.41f), 0, 43},
	{122, RLEG(Foot), Vector(0.0f, -0.12f, 0.15f), 0, 0}, // sole, 2 x 4 plate
	{122, LLEG(Foot), Vector(0.0f, -0.12f, 0.15f), 0, 0},
};

const sLeg s_RedMechLegs[] = {
	{Vector(-0.53f, 0.0f, 0.0f), 0.0f, 0.55f},
	{Vector(0.53f, 0.0f, 0.0f), 0.5f, 0.55f},
};

#define MARS "game data\\sounds\\mars\\bluemech\\"

const sLayout s_Layouts[] = {
	{"bricks", "RED MECH", s_RedMechPieces, sizeof(s_RedMechPieces) / sizeof(sPiece), s_RedMechFrame,
		sizeof(s_RedMechFrame) / sizeof(sPiece), Vector(0.0f, 0.41f, 0.18f), Vector(-0.9f, 1.11f, 0.12f),
		Vector(0.9f, 1.11f, 0.12f), s_RedMechLegs, 2, Vector(0.0f, -0.05f, 0.67f), Vector(0.0f, -1.29f, 0.67f),
		Vector(0.0f, -2.06f, 1.5f), 0.2f, 2.0f, 2.3f, 2.0f, Vector(0.0f, 1.02f, -0.1f), 9.0f,
		{MARS "foot.vag", MARS "foot.vag", MARS "pressure.vag", MARS "turner.vag"}},
};
