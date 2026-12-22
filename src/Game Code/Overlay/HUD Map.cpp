#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Overlay/HUD Map.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Lego Racer.h" // cLegoRacer
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Objects/CheckPoint.h"

#include <math.h>
#include <stdio.h>
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Control/Game Data.h"

// Static initialisers: 0x42d0b0/0x42d0c0 (2 pi, from maths.h), 0x42d0d0/0x42d0e0, 0x42d0f0/0x42d100,
// 0x42d120/0x42d130 (Game Statics.h), 0x42d150/0x42d160, 0x42d180/0x42d190 (the two values
// below), 0x42d1b0/0x42d1c0 (the factory).

// GLOBAL: LEGORACERS2 0x56bb08
cRegisterMapMarker RegisterMapMarker = cRegisterMapMarker("cMapMarker");

// GLOBAL: LEGORACERS2 0x53fb90
cObjectFactory* pRegisterMapMarker = &RegisterMapMarker;

// Distance between two points (the callers have already dropped the heights: ground-plane distance).
static inline float GroundDistance(const Vector& p_a, const Vector& p_b)
{
	Vector d = p_a;
	d -= p_b;
	float len = d.GetLength();
	return len;
}

// Whether all four marker slots are filled.
static inline int AllFound(cMapMarker** p_markers)
{
	for (int i = 0; i < 4; i++) {
		if (p_markers[i] == 0) {
			return 0;
		}
	}

	return 1;
}

// Builds the map projection of the HUD from the world bounds and the markers "cMapMarker1" ..
// "cMapMarker19" of the current map: marker 1 is the origin corner, marker 2 the corner along the
// first edge, marker 3 the opposite corner.
// FUNCTION: LEGORACERS2 0x42d270
void cHUDManager::CalcMapParameters()
{
	cMapMarker* markers[4] = { 0, 0, 0, 0 };
	int n = 0;
	do {
		char name[24] = "cMapMarker";
		n++;
		sprintf(name, "cMapMarker%d", n);
		cMapMarker* marker = (cMapMarker*) cObject::GetcObject(String24(name), 0, 0);
		if (marker && marker->m_TrackID == gpRaceData->TrackID) {
			markers[marker->m_Index - 1] = marker;
		}

	} while (n < 20 && !AllFound(markers));

	Vector a;
	Vector b;
	Vector c;
	a.x = 0.0f;
	b.x = 1.0f;
	a.z = 0.0f;
	b.z = 1.0f;
	c.x = 2.0f;
	c.z = 2.0f;
	cTerrain2* bounds = gpRaceData->m_pBaseTerrain;
	if (bounds) {
		a = bounds->GetPmin();
		c = bounds->GetPmax();
		b.x = a.x;
		b.z = c.z;
	}

	if (markers[0]) {
		a = markers[0]->m_Pos;
	}

	if (markers[1]) {
		b = markers[1]->m_Pos;
	}

	if (markers[2]) {
		c = markers[2]->m_Pos;
	}

	a.y = 0.0f;
	b.y = 0.0f;
	c.y = 0.0f;
	MapOrigin.m_X = a.x;
	MapOrigin.m_Y = a.z;
	float lenBC = GroundDistance(c, b);
	float lenAB = GroundDistance(a, b);
	float dx = c.x - a.x;
	float dz = c.z - a.z;
	float inv = 1.0f / (dz * dz + dx * dx);
	CosTheta = (dx * lenBC - dz * lenAB) * inv;
	SinTheta = (dx * lenAB + dz * lenBC) * inv;
	float ratio = lenAB / lenBC;

	sPoint* size;
	if (gTheGameManager.GetGameState() != tGSBattle) {
		size = HUDPositions.GetHUDPosition(0xf);
	}
	else {
		size = HUDPositions.GetHUDPosition(0x42);
	}

	MapSize = *size;

	float shape = MapSize.m_Y / MapSize.m_X;
	float aspect = 0.75f;
	if (gpRaceData->ViewportSetup == tViewportHorizontal) {
		aspect = 0.375f;
	}
	else if (gpRaceData->ViewportSetup == tViewportVertical) {
		aspect = 1.5f;
	}

	if (aspect * shape < ratio) {
		MapSize.m_X = (aspect * MapSize.m_Y) / ratio;
	}
	else {
		MapSize.m_Y = (ratio * MapSize.m_X) / aspect;
	}

	MapScaleX = MapSize.m_X / lenBC;
	MapScaleY = MapSize.m_Y / lenAB;
}

// FUNCTION: LEGORACERS2 0x42d5f0
void cHUDManager::CalcMapPosition(Vector& p_pos, sPoint& p_out)
{
	RotateToMap(p_pos.x, p_pos.y, p_pos.z, &p_out);
	p_out.m_X = MapScaleX * p_out.m_X;
	p_out.m_Y = MapScaleY * p_out.m_Y;

	if (p_out.m_X < 0.0f) {
		p_out.m_X = 0.0f;
	}
	else if (p_out.m_X > MapSize.m_X) {
		p_out.m_X = MapSize.m_X;
	}

	if (p_out.m_Y < 0.0f) {
		p_out.m_Y = 0.0f;
	}
	else if (p_out.m_Y > MapSize.m_Y) {
		p_out.m_Y = MapSize.m_Y;
	}

	p_out.m_X = p_out.m_X - MapSize.m_X * 0.5f;
	p_out.m_Y = p_out.m_Y - MapSize.m_Y * 0.5f;
}

// Four colour bytes built in the argument list of the sprite colour call.
struct sDotColour {
	sDotColour(unsigned char p_r, unsigned char p_g, unsigned char p_b, unsigned char p_a)
		: m_r(p_r), m_g(p_g), m_b(p_b), m_a(p_a)
	{
	}

	unsigned char m_r;
	unsigned char m_g;
	unsigned char m_b;
	unsigned char m_a;
};

// FUNCTION: LEGORACERS2 0x42d6e0
void cHUD::UpdateMap()
{
	if (gTheGameManager.GetGameState() != tGSBattle) {
		cCheckPointSupervisor* supervisor = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
		for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
			cOverlay* dot = pOverlays[0x12 + i];
			cRacerGhostCar* replay = ((cLegoRacer*) gpRaceData->m_pRacer[i])->m_pGhostCar;
			if ((replay && replay->m_GhostMode == tGhostModePlayback && replay->m_Playing == 0) ||
				gpRaceData->m_pRacer[i]->HasLeftRace()) { // PLUS
				dot->SetVisibility(0);
			}
			else {
				dot->SetVisibility(1);
				if (i >= 0 && i < supervisor->m_RacerCount && &supervisor->m_Racers[i] != 0) {
					cCheckPointObjectInfo* racer = &supervisor->m_Racers[i];
					Vector pos = *racer->pObject->GetPosition();
					sPoint screen;
					m_manager->CalcMapPosition(pos, screen);
					screen += *m_manager->GetHUDPosition(0xe);
					dot->SetPosition(screen);
					if (racer == pCPObjectInfo) {
						dot->SetColour(cBGRA(0, 0, 0xff, 0xff));
					}
					else {
						dot->SetColour(cBGRA(0xff, 0xff, 0xff, 0xff));
					}
				}
			}
		}
	}
	else {
		for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
			Vector pos = *((cLegoRacer*) gpRaceData->m_pRacer[i])->GetPosition();
			sPoint screen;
			m_manager->CalcMapPosition(pos, screen);
			screen += *m_manager->GetHUDPosition(0x3a);
			pOverlays[0x12 + i]->SetPosition(screen);
			if (pRacer == gpRaceData->m_pRacer[i]) {
				pOverlays[0x12 + i]->SetColour(cBGRA(0xff, 0, 0, 0xff));
			}
			else {
				pOverlays[0x12 + i]->SetColour(cBGRA(0xff, 0xff, 0xff, 0xff));
			}
		}
	}
}
