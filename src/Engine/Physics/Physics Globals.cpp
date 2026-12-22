#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"

// link order: unit starts at 0x4f8e00
// Compilation unit 0x4f8e00 - 0x4f90c0. It holds no functions, only compiler-generated dynamic
// initialisers (not annotated; each is a 5-byte jmp thunk followed by the body):
//   0x4f8e00 / 0x4f8e10  this unit's copy of TWOPI (0x6f0940), from maths.h
//   0x4f8e20 - 0x4f8f10  eight globals whose constructors do nothing (bodies are a single ret)
//   0x4f8f20 / 0x4f8f30  g_cubeCorners, the eight corners of a cube of half-size 1
//   0x4f9040             g_physicsZeroVector = (0, 0, 0)
//   0x4f9070             g_physicsIdentityQuaternion = (0, 0, 0, 1)

// Object with a constructor that does nothing, so that its global gets a dynamic initialiser. A class with a
// constructor is 8-aligned here, so each 0x9004 hole is 4 bytes of padding plus a 3072 x 12 object.
// The eight arrays reproduce the original .bss (0x6e4ed0..0x6f9964) and the eight ret-only initialisers. How the
// bytes split over them is UNVERIFIED, and the names here are NAME-FIT: chosen for the original order only.
struct sPhysicsStorageVector { // UNSURE-NAME
	sPhysicsStorageVector() {}
	float m_x, m_y, m_z;
};

// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsMediumArray[256];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsMediumBlock[256];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsLargeArray[3072];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsSmallStore0[128];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsSmallStore1[128];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsSmallStore2[128];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsLargePool[3072];
// UNSURE-NAME (NAME-FIT)
sPhysicsStorageVector g_physicsUnusedVector[1];

// SIZE 0x60
struct sCubeCorners { // UNSURE-NAME
	sCubeCorners()
	{
		m_corners[0][0] = -1.0f; m_corners[0][1] = -1.0f; m_corners[0][2] = -1.0f;
		m_corners[1][0] = 1.0f; m_corners[1][1] = -1.0f; m_corners[1][2] = -1.0f;
		m_corners[2][0] = 1.0f; m_corners[2][1] = -1.0f; m_corners[2][2] = 1.0f;
		m_corners[3][0] = -1.0f; m_corners[3][1] = -1.0f; m_corners[3][2] = 1.0f;
		m_corners[4][0] = -1.0f; m_corners[4][1] = 1.0f; m_corners[4][2] = -1.0f;
		m_corners[5][0] = 1.0f; m_corners[5][1] = 1.0f; m_corners[5][2] = -1.0f;
		m_corners[6][0] = 1.0f; m_corners[6][1] = 1.0f; m_corners[6][2] = 1.0f;
		m_corners[7][0] = -1.0f; m_corners[7][1] = 1.0f; m_corners[7][2] = 1.0f;
	}

	float m_corners[8][3]; // 0x00
};

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x6ef6e0
sCubeCorners g_cubeCorners;



struct sVec4Init {
	sVec4Init(const Vector& p_v, float p_w)
	{
		m_v = p_v;
		m_w = p_w;
	}

	Vector m_v; // 0x00
	float m_w; // 0x0c
};

// The twelve edges of g_cubeCorners as corner pairs, for drawing it as lines.
// STAND-IN: read by nothing; the code that did was discarded. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53716c
extern const int g_unitCubeEdges[24] = {
	0, 1, 1, 2, 2, 3, 3, 0,
	4, 5, 5, 6, 6, 7, 7, 4,
	4, 0, 5, 1, 7, 3, 6, 2
};

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x6e66d0
Vector g_physicsZeroVector(0.0f, 0.0f, 0.0f);

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x6f9948
sVec4Init g_physicsIdentityQuaternion = sVec4Init(Vector(0.0f, 0.0f, 0.0f), 1.0f);
