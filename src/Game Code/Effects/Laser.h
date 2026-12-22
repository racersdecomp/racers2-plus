#ifndef LASER_H
#define LASER_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/maths.h"
#include "Game Code/Effects/Waveforms.h"
#include "Game Code/Weather/Clouds.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x4780f0 - 0x478bc0: cLaserEffect, a beam drawn as a chain of 8-sided tubes ("bolts") between
// two points, its factory and a few helpers.

// Eight points around a circle (a ring of the tube).
// SIZE 0x60
struct cVectorRing {
	void Build(const Vector& p_centre, const Vector& p_axis, float p_radius);

	Vector m_Pts[8]; // 0x00
};

// The 8 quads that wrap one segment of the beam, plus one spare dword.
// SIZE 0x384
struct cQuadRing {
	cQuadRing() {}

	void SetAlpha(unsigned char p_alpha);
	void Build(const cVectorRing& p_ringA, const cVectorRing& p_ringB, const cBGRA& p_color);
	void Render();

	cPolygon m_Quads[8]; // 0x00
	unsigned char m_Alpha; // 0x380
};

void PerpendicularVector(Vector& p_out, const Vector& p_axis);

// The animation curve object made by CreateWave (unit 0x47ad60): cWave / sWaveDesc (Waveforms.h).
typedef sWaveDesc sLaserCurve;
typedef cWave cLaserCurveObj;

// Description of a cLaserEffect (PS2 sInitLaser): the common head, then the laser's own fields - it is not a
// placement, so it derives from sInitCObject and not from sObjectDesc. Field names are UNSURE-NAME.
struct sInitLaser : public sInitCObject {
	Vector m_Start;          // 0x34
	Vector m_End;            // 0x40
	int m_CurveType;         // 0x4c sWaveDesc::m_type; the same dword is copied to cLaserEffect::m_CurveType UNSURE-NAME
	unsigned char m_Rgba[4]; // 0x50
	float m_Offset;          // 0x54
	float m_Amplitude;       // 0x58
	float m_Phase;           // 0x5c
	float m_Frequency;       // 0x60
	float m_TailFraction;    // 0x64 UNSURE-NAME
	int m_SegmentCount;      // 0x68 UNSURE-NAME
	float m_TubeRadius;      // 0x6c UNSURE-NAME
	float m_SpiralRadius;    // 0x70 UNSURE-NAME
	float m_SpiralTurns;     // 0x74 UNSURE-NAME
};

// SIZE 0xc8
// VTABLE: LEGORACERS2 0x532fa8
class cLaserEffect : public cObject {
public:
	cLaserEffect(sInitLaser* p_desc);
	~cLaserEffect();

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	void Render();

	char m_pad0x58[0x10];     // 0x58
	Vector m_Start;            // 0x68
	Vector m_End;              // 0x74
	Vector m_Dir;              // 0x80
	int m_CurveType;            // 0x8c UNSURE-NAME
	cBGRA m_Color;            // 0x90
	sLaserCurve m_Curve;      // 0x94
	cLaserCurveObj* m_pCurveObj; // 0xa8
	int m_TailAlphaStep;      // 0xac alpha drop per bolt behind the head; 0 = whole beam fades together. UNSURE-NAME
	int m_Count;              // 0xb0
	float m_TubeRadius;       // 0xb4 UNSURE-NAME
	float m_SpiralRadius;     // 0xb8 distance of the bolt from the beam axis. UNSURE-NAME
	float m_SpiralTurns;      // 0xbc turns about the axis over the whole beam. UNSURE-NAME
	cQuadRing* m_pBolts;      // 0xc0
	float m_Time;             // 0xc4
};

// VTABLE: LEGORACERS2 0x532ff8
class cRegisterLaser : public cObjectFactory {
public:
	cRegisterLaser(const char* p_name) : cObjectFactory(p_name) {}

	cObject* MakeGameObj(int p_unused, void* p_desc);
};

extern cObjectFactory* pRegisterLaser;

#endif // LASER_H
