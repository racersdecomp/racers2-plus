// PLUS: the planes hidden in the free-roam worlds (Plus Plane.h).
//
// The flight is no simulation: the plane goes where its nose points at the speed that is asked for, it cannot stall, rights
// itself when nothing is pressed and pulls up before a slope unless it is told to dive. Rays (the collision system's, which has
// the ground, the buildings and the traffic) say how high it is and what is ahead: a graze costs a few bricks, a crash all of them,
// and they come together again above the place. The edges of a world turn it back; the sea is something to land on.
// It comes down on its wheels or floats whatever it is. Standing still, or with the talk button, the pilot is back in the car.

#include "Game Code/Game Objects/Plus Plane.h"

#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Water.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/Foyer/foyer.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Collision SFX Holder.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Chop.h"
#include "Game Code/Game Objects/Plus Maths.h"
#include "Game Code/Game Objects/Plus Special.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "port/input.h"

#include <math.h>
#include <string.h>

using namespace PlusMaths;

namespace
{
const float c_cruise = 34.0f, c_fast = 56.0f, c_slow = 19.0f; // m/s
const float c_liftOff = 15.0f;
const float c_nothing = -1000.0f; // no ground
const float c_fade = 0.35f;       // seconds
const int c_sheets = 12;

struct sSpot {
	int m_World, m_Explore, m_Plane; // of PlusChop's planes
	float m_X, m_Y, m_Z; // m_Y: a little over the ground there
	float m_Turn;        // which way it stands, radians from +z to +x
	float m_Rise;        // it goes straight up so far first
	float m_Sea;         // c_nothing: there is none
	float m_MiddleX, m_MiddleZ, m_Reach; // where it is turned back
	float m_Floor, m_Ceiling;
	float m_Nose, m_Wing; // from its middle
	const char* m_Engine;
};

#define LOOPED "Game Data\\sounds\\engines\\looped\\"

const sSpot s_Spots[] = {
	{tWorldSandyBay, 0, 0, -384.0f, 30.0f, 312.0f, -2.2f, 0.0f, 18.6f, 0.0f, 0.0f, 640.0f, c_nothing, 330.0f, 4.5f, 5.0f, LOOPED "planfly2.vag"},
	{tWorldArctic, 1, 1, -276.0f, 82.0f, 228.0f, 2.6f, 0.0f, 36.3f, 0.0f, 0.0f, 640.0f, c_nothing, 330.0f, 3.5f, 6.0f, LOOPED "planfly2.vag"},
	{tWorldDino, 1, 2, 32.0f, 12.0f, -452.0f, 3.14f, 0.0f, 6.3f, 0.0f, 0.0f, 640.0f, c_nothing, 300.0f, 4.5f, 6.0f, LOOPED "planfly1.vag"},
	{tWorldMars, 1, 3, -136.0f, 52.0f, -304.0f, 0.0f, 0.0f, c_nothing, 0.0f, 0.0f, 480.0f, c_nothing, 330.0f, 6.5f, 4.0f, LOOPED "rageloop.vag"},
	{tWorldXalax, 1, 4, 204.0f, 72.0f, 108.0f, -1.57f, 30.0f, c_nothing, 0.0f, 0.0f, 470.0f, 40.0f, 330.0f, 5.0f, 5.5f, "Game Data\\sounds\\mars\\ufo02.vag"},
};

enum eMode {
	HiddenMode, // at its spot; whoever comes near takes off
	RiseMode,   // straight up, off its spot or out of a hole
	AirMode,
	GroundMode,
	BurstMode,  // in pieces
	ReturnMode  // the picture is going dark
};

struct sPiece {
	int m_Off;
	float m_Time; // since it came off
	Vector m_Pos, m_Vel, m_Spin;
	Quaternion m_Rot;
};

struct sSurface {
	float m_Y;
	Vector m_Normal;
	int m_Water;
};

struct sSheet { // of water or lava
	float m_X, m_Y, m_Z, m_HalfX, m_HalfZ;
};

class cHiddenPlane : public cObject {
public:
	cHiddenPlane(const sSpot& p_spot, sInitCObject* p_desc);
	virtual ~cHiddenPlane();
	int ReInitialisable() { return 0; }
	int UpdateObject(float p_time);
	void Render();

	void Park();
	void Board();
	void Leave();
	void Steer(float p_time);
	void Fly(float p_time);
	void Roll(float p_time);
	void Burst(float p_time);
	void Crash(const Vector& p_normal);
	void Shake(int p_count, const Vector& p_way);
	void MovePieces(float p_time);
	void Turn(float p_part);
	void Sounds();
	void Place(int p_piece, Vector& p_pos, Quaternion& p_rot) const;
	int Ray(const Vector& p_from, const Vector& p_to, Vector& p_at, Vector& p_normal) const;
	sSurface Under(const Vector& p_pos, float p_from) const;
	int Ahead(float p_reach, float& p_part, Vector& p_normal) const;
	float Bound(float p_x, float p_z) const; // how far over the edge
	Vector Nose() const;
	cLegoNormalRacer* Racer() const { return (cLegoNormalRacer*) gpRaceData->m_pRacer[0]; }

	const sSpot& m_Spot;
	cModel* m_pModels[PlusChop::c_planeChunks];
	cRenderObject* m_pDrawn[PlusChop::c_planeChunks];
	cRenderObject* m_pShadow;
	cSoundVoice* m_pSound;
	int m_numPieces, m_numLoose;
	sPiece m_Pieces[PlusChop::c_planeChunks];
	Vector m_At[PlusChop::c_planeChunks], m_Seat; // from the ground under its middle
	Quaternion m_AtRot[PlusChop::c_planeChunks];
	sSheet m_Sheets[c_sheets];
	int m_numSheets;

	eMode m_Mode;
	int m_Armed;   // the car has been away since the last flight
	int m_Talked;
	float m_Time;  // in this mode
	float m_Auto;  // seconds that the start goes by itself
	float m_Still, m_Struck, m_Stuck;
	Vector m_Pos, m_Up, m_Goal;
	Quaternion m_Rot;
	float m_Away; // where it goes when it is whole again
	float m_Yaw, m_Pitch, m_Bank, m_Speed, m_Rotors, m_RotorSpeed, m_Ground;
	float m_Across, m_Climb, m_Faster; // what is asked for, -1 to 1
	float m_CamYaw, m_CamPitch, m_CamFar;
	int m_CamSnap, m_CamBack;
};

cHiddenPlane* s_pPlane;

cHiddenPlane::cHiddenPlane(const sSpot& p_spot, sInitCObject* p_desc) : cObject(eObjType(tGeneral), p_desc, 0), m_Spot(p_spot)
{
	int i;
	m_numPieces = PlusChop::HoldPlane(p_spot.m_Plane, m_pModels, m_numLoose);
	Vector origin(0.0f, 0.0f, 0.0f);
	Quaternion level(origin, 1.0f);
	for (i = 0; i < m_numPieces; i++) {
		m_pDrawn[i] = new cRenderObject(this, sFileName(""), &origin, &level, 0);
		m_pDrawn[i]->pModel = m_pModels[i];
	}
	m_pShadow = new cRenderObject(this, sFileName(""), &origin, &level, 1);
	cModel* nothing = m_pShadow->pModel = new cModel;
	nothing->pBoundingBox = new cBoundingBox;
	*nothing->pBoundingBox = *m_pModels[0]->pBoundingBox;
	nothing->Radius = 6.0f;
	m_pShadow->SetShadowable(1, (char*) "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
	nothing->pShadowFaceInfo->SetNoOffset();
	nothing->pShadowFaceInfo->Width = p_spot.m_Wing * 1.3f;
	nothing->pShadowFaceInfo->Length = p_spot.m_Nose * 1.8f;

	// The pilot has the sound: where he is, the plane is.
	cObject* body = (cObject*) Racer()->m_pMiniFig->m_pBody;
	String24 name("HiddenPlane");
	sInitSoundEffect sound(name, sFileName(p_spot.m_Engine), body->GetName());
	cPS2SoundInterface* sounds = cSoundInterface::GetSoundSystem(1);
	sounds->SfxAddSound(&sound, body, 0);
	m_pSound = sounds->SfxGetSound(body, &name);
	if (m_pSound) {
		m_pSound->SetVol(0.0f, 0.0f);
		m_pSound->SetFlags(0x5c0);
		m_pSound->StopSound();
	}

	m_numSheets = 0;
	for (i = 0; i < cObjectList::NumOfWorldObjects && m_numSheets < c_sheets; i++) {
		cObject* object = cObjectList::ppMainpObjectList[i];
		if (strncmp(object->Name.Name, "cWaterSheet", 11) == 0) {
			const sInitWaterSheet& sheet = ((cWaterSheet*) object)->m_Desc;
			if (fabsf(sheet.m_Rot.V.x) < 0.1f && fabsf(sheet.m_Rot.V.z) < 0.1f) {
				sSheet flat = {sheet.m_Pos.x, sheet.m_Pos.y, sheet.m_Pos.z, sheet.m_SizeX * 0.5f, sheet.m_SizeZ * 0.5f};
				m_Sheets[m_numSheets++] = flat;
			}
		}
	}
	m_Armed = 1;
	m_Rotors = 0.0f;
	m_Auto = 0.0f;
	m_CamSnap = 1;
	m_CamBack = 0;
	m_CamFar = 0.0f;
	Park();
}

cHiddenPlane::~cHiddenPlane()
{
	if (m_pSound) {
		cSoundInterface::GetSoundSystem(1)->SfxRemoveSound(m_pSound);
	}
	m_pShadow->SetShadowable(0, 0, 1);
	m_pShadow->ShutDown();
	delete m_pShadow;
	for (int i = 0; i < m_numPieces; i++) {
		m_pDrawn[i]->pModel = 0;
		delete m_pDrawn[i];
	}
	PlusChop::DropPlane(m_Spot.m_Plane, m_pModels);
}

// --- what is around it

int cHiddenPlane::Ray(const Vector& p_from, const Vector& p_to, Vector& p_at, Vector& p_normal) const
{
	Vector to = p_to;
	to.x += 0.02f; // the collision grid is walked along a line, not a point
	to.z += 0.01f;
	cCollisionInfo hit;
	if (!pCollisionSystem->RayIntersect(p_from, to, hit)) {
		return 0;
	}
	p_at = Mix(p_from, to, hit.m_Depth);
	p_normal = hit.m_Normal;
	Vector way = to;
	way -= p_from;
	if (p_normal.Dot(way) > 0.0f) {
		p_normal *= -1.0f;
	}
	return 1;
}

// The highest ground or water under p_pos, looked for from p_from over it.
sSurface cHiddenPlane::Under(const Vector& p_pos, float p_from) const
{
	sSurface surface = {c_nothing, Vector(0.0f, 1.0f, 0.0f), 0};
	Vector from = p_pos, to = p_pos, at;
	from.y += p_from;
	to.y -= 420.0f;
	if (Ray(from, to, at, surface.m_Normal)) {
		surface.m_Y = at.y;
	}
	float water = m_Spot.m_Sea;
	for (int i = 0; i < m_numSheets; i++) {
		const sSheet& sheet = m_Sheets[i];
		if (sheet.m_Y > water && sheet.m_Y < from.y && fabsf(p_pos.x - sheet.m_X) < sheet.m_HalfX && fabsf(p_pos.z - sheet.m_Z) < sheet.m_HalfZ) {
			water = sheet.m_Y;
		}
	}
	if (water > surface.m_Y) {
		surface.m_Y = water;
		surface.m_Normal = Vector(0.0f, 1.0f, 0.0f);
		surface.m_Water = 1;
	}
	return surface;
}

Vector cHiddenPlane::Nose() const
{
	float flat = cosf(m_Pitch);
	return Vector(sinf(m_Yaw) * flat, sinf(m_Pitch), cosf(m_Yaw) * flat);
}

// Whether something is in the way of its nose or a wing tip: how far (a part of p_reach) and which way it faces.
int cHiddenPlane::Ahead(float p_reach, float& p_part, Vector& p_normal) const
{
	Vector nose = Nose(), side(cosf(m_Yaw), 0.0f, -sinf(m_Yaw));
	p_part = 2.0f;
	for (int i = -1; i <= 1; i++) {
		Vector from = m_Pos, to, at, normal;
		from.y += 1.2f - m_Bank * (float) i * m_Spot.m_Wing * 0.6f;
		from.AddScaled(side, (float) i * m_Spot.m_Wing * 0.75f);
		to = from;
		to.AddScaled(nose, p_reach);
		if (Ray(from, to, at, normal)) {
			at -= from;
			float part = at.GetLength() / p_reach;
			if (part < p_part) {
				p_part = part;
				p_normal = normal;
			}
		}
	}
	return p_part <= 1.0f;
}

float cHiddenPlane::Bound(float p_x, float p_z) const
{
	float x = p_x - m_Spot.m_MiddleX, z = p_z - m_Spot.m_MiddleZ;
	return sqrtf(x * x + z * z) - m_Spot.m_Reach;
}

// --- coming and going

void cHiddenPlane::Park()
{
	m_Mode = HiddenMode;
	m_Pos = Vector(m_Spot.m_X, m_Spot.m_Y, m_Spot.m_Z);
	sSurface ground = Under(m_Pos, 3.0f);
	m_Pos.y = ground.m_Y > c_nothing ? ground.m_Y : m_Spot.m_Y;
	m_Up = ground.m_Normal;
	m_Yaw = m_Spot.m_Turn;
	m_Pitch = m_Bank = m_Speed = m_RotorSpeed = m_Time = 0.0f;
	m_Still = m_Struck = m_Stuck = 0.0f;
	m_Across = m_Climb = m_Faster = 0.0f;
	m_Ground = m_Pos.y;
	m_Rot = Upright(m_Up, Nose());
	memset((void*) m_Pieces, 0, sizeof(m_Pieces));
	PlusChop::PosePlane(m_Spot.m_Plane, m_Rotors, m_At, m_AtRot, m_Seat);
	if (m_pSound) {
		m_pSound->StopSound();
	}
}

void cHiddenPlane::Board()
{
	gTheGameManager.pFoyerManager->FreezePlayers(1);
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(2, c_fade);
	Racer()->m_pMiniFig->m_pBody->GetControl().SetNoRenderInterp(1);
	m_Mode = m_Spot.m_Rise > 0.0f ? RiseMode : GroundMode;
	m_Goal = m_Pos;
	m_Goal.y += m_Spot.m_Rise;
	m_Time = 0.0f;
	m_Auto = 3.2f;
	m_Armed = 0;
	m_Talked = 1;
	m_CamSnap = 1;
	if (m_pSound) {
		m_pSound->StartSound();
	}
}

void cHiddenPlane::Leave()
{
	m_Mode = ReturnMode;
	m_Time = 0.0f;
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(3, c_fade);
}

// --- pieces

void cHiddenPlane::Place(int p_piece, Vector& p_pos, Quaternion& p_rot) const
{
	p_pos = m_At[p_piece];
	PlusMaths::Turn(p_pos, m_Rot);
	p_pos += m_Pos;
	p_rot = m_Rot;
	p_rot *= m_AtRot[p_piece];
}

// The next p_count pieces come off and fly the way p_way.
void cHiddenPlane::Shake(int p_count, const Vector& p_way)
{
	for (int i = 0, most = p_count >= m_numPieces ? m_numPieces : m_numLoose; i < most && p_count; i++) {
		// Not neighbours: over the list in steps of 7, which goes round 30 once.
		int k = most == m_numLoose ? i * 7 % m_numLoose : i;
		sPiece& piece = m_Pieces[k];
		if (piece.m_Off) {
			continue;
		}
		p_count--;
		piece.m_Off = 1;
		piece.m_Time = 0.0f;
		Place(k, piece.m_Pos, piece.m_Rot);
		float a = (float) (k * 5 % 13) * 0.4833f, b = (float) (k * 7 % 11) * 0.1f;
		piece.m_Vel = p_way;
		piece.m_Vel += Vector(sinf(a) * (4.0f + b * 9.0f), 5.0f + b * 11.0f, cosf(a) * (4.0f + b * 9.0f));
		piece.m_Spin = Vector(sinf(a) * 5.0f, b * 6.0f, cosf(a) * 5.0f);
	}
}

void cHiddenPlane::MovePieces(float p_time)
{
	for (int i = 0; i < m_numPieces; i++) {
		sPiece& piece = m_Pieces[i];
		if (!piece.m_Off) {
			continue;
		}
		SubFrame::Track(&piece.m_Pos.x, 3, 8.0f);
		SubFrame::TrackRotation(&piece.m_Rot.V.x);
		piece.m_Time += p_time;
		piece.m_Vel.y -= 22.0f * p_time;
		piece.m_Pos.AddScaled(piece.m_Vel, p_time);
		if (piece.m_Pos.y < m_Ground + 0.3f && piece.m_Vel.y < 0.0f) {
			piece.m_Pos.y = m_Ground + 0.3f;
			piece.m_Vel *= 0.45f;
			piece.m_Vel.y *= -1.0f;
			piece.m_Spin *= 0.5f;
		}
		float angle = piece.m_Spin.GetLength();
		if (angle > 0.01f) {
			Vector axis = piece.m_Spin;
			axis *= sinf(angle * p_time * 0.5f) / angle;
			Quaternion turn(axis, cosf(angle * p_time * 0.5f));
			turn *= piece.m_Rot;
			piece.m_Rot = turn;
		}
		if (m_Mode != BurstMode && piece.m_Time > 5.0f + (float) i * 0.1f) {
			piece.m_Off = 0; // a new one
		}
	}
}

// --- the flight

void cHiddenPlane::Steer(float p_time)
{
	cLegoRacer* racer = Racer();
	const cControlData& data = *racer->GetControlData(1);
	Input::sFlight flight;
	Input::Flight(data, flight);
	int buttons = data.m_Buttons[1], listening = gTheGameManager.pFoyerManager->m_State == tFoyerStateIdle && !cEventList::m_bAnyScriptActive;
	m_Across = m_Climb = m_Faster = 0.0f;
	if (listening) {
		m_Across = flight.m_Across;
		m_Climb = flight.m_Climb;
		m_Faster = flight.m_Faster;
	}
	m_CamBack = listening && buttons & 0x40;
	int talk = buttons & 0x20;
	if (talk && !m_Talked && listening) {
		Leave();
	}
	m_Talked = talk;
	if (m_Auto > 0.0f) {
		m_Auto -= p_time;
		m_Climb = m_Climb < 0.0f ? m_Climb : 1.0f;
	}
}

void cHiddenPlane::Crash(const Vector& p_normal)
{
	float speed = m_Speed;
	Vector way = Nose();
	way *= speed * 0.35f;
	way.AddScaled(p_normal, -way.Dot(p_normal) * 1.5f);
	m_Ground = Under(m_Pos, 2.0f).m_Y;
	Shake(m_numPieces, way);
	m_Mode = BurstMode;
	m_Time = 0.0f;
	gTheGameManager.pCollSFXManager->StartCollSFX(6, &m_Pos, speed, 0);
	gTheGameManager.pCollSFXManager->StartCollSFX(3, &m_Pos, speed, 0);
	// Where it is whole again: over whatever is highest a little before that place, or nearer to the middle at an edge.
	m_Goal = m_Pos;
	m_Goal.AddScaled(Vector(p_normal.x, 0.0f, p_normal.z), 14.0f);
	m_Goal.AddScaled(Nose(), -10.0f);
	m_Goal.y = m_Spot.m_Ceiling + 60.0f;
	float top = Under(m_Goal, 0.0f).m_Y;
	m_Goal.y = top > m_Spot.m_Floor ? top + 26.0f : m_Spot.m_Floor + 26.0f;
	m_Goal.y = m_Goal.y < m_Pos.y + 8.0f ? m_Pos.y + 8.0f : m_Goal.y;
	m_Speed = 0.0f;
	// And it goes on where there is room, rather to the middle than away from it.
	float most = -10.0f, middle = atan2f(m_Spot.m_MiddleX - m_Goal.x, m_Spot.m_MiddleZ - m_Goal.z);
	for (int i = 0; i < 16; i++) {
		float yaw = middle + (float) i * 0.39269908f;
		Vector to = m_Goal, at, normal;
		to.AddScaled(Vector(sinf(yaw), 0.1f, cosf(yaw)), 160.0f);
		float room = 1.0f;
		if (Ray(m_Goal, to, at, normal)) {
			at -= m_Goal;
			room = at.GetLength() / 160.0f;
		}
		room += cosf(yaw - middle) * 0.25f;
		if (room > most) {
			most = room;
			m_Away = yaw;
		}
	}
}

void cHiddenPlane::Burst(float p_time)
{
	const float c_apart = 1.5f, c_together = 0.9f;
	if (m_Time < c_apart) {
		return;
	}
	float part = Clamp((m_Time - c_apart) / c_together, 0.0f, 1.0f);
	float left = c_together - (m_Time - c_apart) + p_time;
	m_Pos = Mix(m_Pos, m_Goal, Clamp(p_time * 2.5f / (left > p_time ? left : p_time), 0.0f, 1.0f));
	m_Pitch = 0.15f;
	m_Bank = 0.0f;
	m_Yaw = m_Away;
	m_Up = Vector(0.0f, 1.0f, 0.0f);
	Turn(0.3f);
	for (int i = 0; i < m_numPieces; i++) {
		sPiece& piece = m_Pieces[i];
		Vector pos;
		Quaternion rot;
		Place(i, pos, rot);
		piece.m_Pos = Mix(piece.m_Pos, pos, part * part);
		piece.m_Vel = Vector(0.0f, 0.0f, 0.0f);
		piece.m_Rot.LinearInterpolatation(piece.m_Rot, rot, 1.0f - part * part);
		piece.m_Off = part < 1.0f;
	}
	if (part >= 1.0f) {
		m_Mode = AirMode;
		m_Time = 0.0f;
		m_Speed = c_cruise;
		m_Struck = 1.0f;
	}
}

void cHiddenPlane::Fly(float p_time)
{
	float dive = m_Climb < 0.0f ? -m_Climb : 0.0f;
	float climb = m_Climb > 0.0f ? m_Climb * 0.62f : dive * -0.72f, across = m_Across;
	float speed = m_Faster > 0.0f ? Mix(Vector(c_cruise, 0.0f, 0.0f), Vector(c_fast, 0.0f, 0.0f), m_Faster).x
								  : c_cruise + (c_cruise - c_slow) * m_Faster;
	speed -= sinf(m_Pitch) * 9.0f;

	// The edges: over them it is turned to the middle, and comes down from the ceiling.
	float over = Bound(m_Pos.x, m_Pos.z);
	if (over > 0.0f) {
		float x = m_Spot.m_MiddleX - m_Pos.x, z = m_Spot.m_MiddleZ - m_Pos.z, distance = sqrtf(x * x + z * z) + 0.01f;
		float ahead = (sinf(m_Yaw) * x + cosf(m_Yaw) * z) / distance, side = (cosf(m_Yaw) * x - sinf(m_Yaw) * z) / distance;
		float back = ahead < 0.3f ? (side < 0.0f ? -1.0f : 1.0f) : Clamp(side * 2.0f, -1.0f, 1.0f);
		across = Towards(across, back, over / 25.0f);
	}
	float room = (m_Spot.m_Ceiling - m_Pos.y) / 40.0f;
	if (climb > 0.0f) {
		climb *= Clamp(room, 0.0f, 1.0f);
	}
	if (room < 0.0f) {
		climb = climb < -0.2f ? climb : -0.2f;
	}
	if (m_Pos.y < m_Spot.m_Floor + 30.0f) { // nothing to land on
		float up = Clamp((m_Spot.m_Floor + 30.0f - m_Pos.y) / 30.0f, 0.0f, 1.0f);
		climb = Towards(climb, 0.6f, up * 1.5f);
	}

	// It pulls up by itself.
	float part;
	Vector normal;
	float reach = m_Spot.m_Nose + m_Speed * 1.7f;
	sSurface under = Under(m_Pos, 1.5f);
	float high = m_Pos.y - under.m_Y;
	if (dive < 0.3f && Ahead(reach, part, normal)) {
		float up = 0.25f + (1.0f - part) * 0.75f;
		climb = climb > up ? climb : up;
	}
	else if (dive < 0.3f && m_Climb == 0.0f && high < 7.0f && m_Faster > -0.5f) {
		climb = 0.12f;
	}
	else if (dive > 0.0f && high < 14.0f) { // a landing is made flat, except from too fast a dive
		float flat = -0.09f - 0.63f * Clamp((high - 2.0f) / 14.0f, 0.0f, 1.0f);
		climb = climb > flat ? climb : flat;
	}

	m_Pitch += (climb - m_Pitch) * Clamp(p_time * 2.6f, 0.0f, 1.0f);
	m_Bank += (across * 0.95f - m_Bank) * Clamp(p_time * 3.6f, 0.0f, 1.0f);
	m_Yaw += m_Bank * 1.25f * p_time;
	m_Speed += Clamp(speed - m_Speed, -16.0f * p_time, 14.0f * p_time);
	m_Up = Vector(0.0f, 1.0f, 0.0f);
	m_Struck -= p_time;

	float step = m_Speed * p_time;
	Vector nose = Nose();
	if (Ahead(m_Spot.m_Nose + step, part, normal)) {
		float into = -nose.Dot(normal);
		if (normal.y > 0.7f && into < 0.55f) { // ground that rises
			m_Pitch += into * 0.6f + 0.02f;
		}
		else if (into > 0.62f && m_Speed > c_slow + 3.0f && m_Struck <= 0.0f) {
			Crash(normal);
			return;
		}
		else {
			Vector way = nose;
			way.AddScaled(normal, into * 1.5f);
			way.Normalise();
			m_Yaw = atan2f(way.x, way.z);
			m_Pitch = Clamp(way.y, -0.5f, 0.7f);
			m_Pos.AddScaled(normal, 1.2f);
			if (m_Struck <= 0.0f) {
				Vector off = way;
				off *= m_Speed * 0.6f;
				Shake(3, off);
				gTheGameManager.pCollSFXManager->StartCollSFX(2, &m_Pos, m_Speed * 0.6f, 0);
				m_Struck = 0.4f;
			}
			m_Speed = m_Speed * 0.85f > c_slow ? m_Speed * 0.85f : c_slow;
		}
		nose = Nose();
	}
	m_Pos.AddScaled(nose, step);
	m_Ground = under.m_Y;
	under = Under(m_Pos, 2.5f);
	if (m_Pos.y <= under.m_Y) {
		float sink = -m_Speed * nose.Dot(under.m_Normal);
		if (sink > 17.0f || (under.m_Normal.y < 0.6f && m_Struck <= 0.0f)) {
			m_Pos.y = under.m_Y + 0.5f;
			Crash(under.m_Normal);
			return;
		}
		m_Pos.y = under.m_Y;
		if (m_Climb >= 0.0f && m_Faster > -0.5f) { // nobody asked for the ground: along it and off
			Vector along = Across(nose, under.m_Normal, nose);
			m_Pitch = Clamp(along.y + 0.12f, 0.12f, 0.75f);
			m_Pos.y += 0.3f;
			return;
		}
		m_Mode = GroundMode;
		m_Time = 0.0f;
		m_Bank = 0.0f;
		if (sink > 4.0f) {
			gTheGameManager.pCollSFXManager->StartCollSFX(1, &m_Pos, sink * 1.5f, 0);
		}
	}
}

// On the ground or the water.
void cHiddenPlane::Roll(float p_time)
{
	int go = m_Climb > 0.2f || m_Faster > 0.2f, stop = m_Climb < -0.2f || m_Faster < -0.2f;
	m_Speed += go ? 15.0f * p_time : -(stop ? 24.0f : 9.0f) * p_time;
	m_Speed = Clamp(m_Speed, 0.0f, c_cruise);
	m_Yaw += m_Across * Clamp(m_Speed / 8.0f, go ? 0.3f : 0.0f, 1.0f) * 1.5f * p_time;
	m_Pitch = 0.0f;
	m_Bank = 0.0f;
	m_Struck -= p_time;
	float part;
	Vector normal, nose = Nose(), ahead = Across(nose, m_Up, nose);
	m_Pitch = Clamp(ahead.y, -0.9f, 0.9f);
	int wall = Ahead(m_Spot.m_Nose + m_Speed * p_time, part, normal) && normal.y < 0.6f;
	m_Pitch = 0.0f;
	if (wall) {
		if (m_Speed > 8.0f) {
			gTheGameManager.pCollSFXManager->StartCollSFX(2, &m_Pos, m_Speed, 0);
			Shake(2, normal);
		}
		m_Speed = 0.0f;
	}
	if (go && m_Speed < 3.0f) { // up and out of wherever it is
		m_Stuck += p_time;
	}
	else {
		m_Stuck = 0.0f;
	}
	if (m_Stuck > 1.0f) {
		m_Mode = RiseMode;
		m_Time = m_Stuck = 0.0f;
		m_Goal = m_Pos;
		m_Goal.y += 14.0f;
		return;
	}
	m_Pos.AddScaled(ahead, m_Speed * p_time);
	sSurface under = Under(m_Pos, 2.5f);
	if (under.m_Y <= c_nothing) {
		under.m_Y = m_Pos.y - 10.0f;
	}
	m_Ground = under.m_Y;
	if ((m_Speed > c_liftOff && go) || m_Pos.y > under.m_Y + 1.5f) {
		m_Mode = AirMode;
		m_Time = 0.0f;
		m_Pitch = ahead.y > 0.0f ? ahead.y : 0.0f;
		m_Speed = m_Speed > c_liftOff ? m_Speed : c_liftOff;
		m_Pos.y += 0.3f;
		return;
	}
	m_Pos.y = under.m_Y;
	m_Up = Mix(m_Up, under.m_Normal, Clamp(p_time * 8.0f, 0.0f, 1.0f));
	m_Up.Normalise();

	// Down for good? Beside the car soon, elsewhere after a while.
	float x = m_Pos.x - m_Spot.m_X, z = m_Pos.z - m_Spot.m_Z;
	int still = m_Speed < 0.5f && !go && m_Across == 0.0f && m_Auto <= 0.0f;
	m_Still = still ? m_Still + p_time : 0.0f;
	if (m_Still > (x * x + z * z < 50.0f * 50.0f ? 1.0f : 5.0f)) {
		Leave();
	}
}

void cHiddenPlane::Turn(float p_part)
{
	Quaternion rot;
	if (m_Mode == GroundMode || m_Mode == HiddenMode) {
		rot = Upright(m_Up, Nose());
	}
	else {
		Vector nose = Nose(), up = Across(Vector(0.0f, 1.0f, 0.0f), nose, Vector(0.0f, 1.0f, 0.0f)), side;
		side.Cross(up, nose);
		Vector tilted = up;
		tilted *= cosf(m_Bank);
		tilted.AddScaled(side, sinf(m_Bank));
		rot = Upright(tilted, nose);
	}
	if (p_part >= 1.0f) {
		m_Rot = rot;
	}
	else {
		m_Rot.LinearInterpolatation(m_Rot, rot, 1.0f - p_part);
	}
}

void cHiddenPlane::Sounds()
{
	if (m_pSound) {
		float volume = m_Mode == BurstMode ? 0.0f : 0.55f + 0.25f * Clamp(m_Speed / c_fast, 0.0f, 1.0f);
		m_pSound->SetVol(volume, volume);
		m_pSound->SetPitch(0.7f + 0.45f * Clamp(m_RotorSpeed, 0.0f, 1.0f) * Clamp(m_Speed / c_cruise, 0.4f, 1.6f) + (m_Climb > 0.0f ? 0.06f : 0.0f));
	}
}

int cHiddenPlane::UpdateObject(float p_time)
{
	cLegoNormalRacer* racer = Racer();
	if (m_Mode == HiddenMode) {
		Vector away = *racer->GetPosition();
		away -= m_Pos;
		float nearby = m_Spot.m_Wing + 3.0f, distance = sqrtf(away.x * away.x + away.z * away.z);
		if (distance > nearby + 5.0f || fabsf(away.y) > 12.0f) {
			m_Armed = 1;
		}
		else if (m_Armed && distance < nearby && fabsf(away.y) < 6.0f && racer->m_Mode == tRacerModeDriving
			&& gTheGameManager.pFoyerManager->m_State == tFoyerStateIdle && !cEventList::m_bAnyScriptActive) {
			Board();
		}
		return 1;
	}
	SubFrame::Track(&m_Pos.x, 3, 8.0f);
	SubFrame::TrackRotation(&m_Rot.V.x);
	SubFrame::Track(&m_Rotors, 1, 3.0f);
	m_Time += p_time;
	if (m_Mode == ReturnMode) {
		if (m_Time < c_fade + 0.1f || gTheGameManager.pFoyerManager->m_State != tFoyerStateIdle) {
			return 1;
		}
		Park();
		racer->m_pMiniFig->m_pBody->GetControl().SetNoRenderInterp(1);
		gTheGameManager.pFoyerManager->FreezePlayers(0);
		gTheGameManager.pSecondaryEffectsManager->FadeScreen(2, c_fade);
		racer->m_SnapCamera = 1;
		return 1;
	}
	Steer(p_time);
	switch (m_Mode) {
	case RiseMode: {
		m_Speed = 0.0f;
		m_Pos.y += Clamp(m_Time * 14.0f, 0.0f, 14.0f) * p_time;
		m_Pitch += (0.12f - m_Pitch) * Clamp(p_time * 2.0f, 0.0f, 1.0f);
		m_Yaw += m_Across * p_time;
		Vector top, normal, over = m_Pos;
		over.y += 6.0f;
		int covered = Ray(m_Pos, over, top, normal);
		if (m_Pos.y > m_Goal.y || covered) {
			m_Mode = AirMode;
			m_Time = 0.0f;
			m_Speed = c_liftOff;
		}
		break;
	}
	case AirMode:
		Fly(p_time);
		break;
	case GroundMode:
		Roll(p_time);
		break;
	case BurstMode:
		Burst(p_time);
		break;
	default:
		break;
	}
	MovePieces(p_time);
	if (m_Mode != BurstMode) {
		Turn(Clamp(p_time * 9.0f, 0.0f, 1.0f));
	}
	m_RotorSpeed = Towards(m_RotorSpeed, m_Mode == GroundMode && m_Speed < 1.0f ? 0.35f : 1.0f, p_time * 1.5f);
	m_Rotors += m_RotorSpeed * 28.0f * p_time;
	if (m_Rotors > 628.318531f) {
		m_Rotors -= 628.318531f;
	}
	Sounds();
	cLegoMiniFig* pilot = racer->m_pMiniFig;
	pilot->DoSeatPositionThing(0);
	pilot->PositionFigHead();
	return 1;
}

void cHiddenPlane::Render()
{
	PlusChop::PosePlane(m_Spot.m_Plane, m_Rotors, m_At, m_AtRot, m_Seat);
	if (m_Mode != BurstMode) {
		Vector at = m_Pos;
		at.y = (m_Mode == HiddenMode || m_Mode == GroundMode ? m_Pos.y : m_Ground) + 1.0f;
		if (at.y > c_nothing + 10.0f) {
			m_pShadow->Pos = at;
			m_pShadow->Rot = Upright(m_Up, Vector(sinf(m_Yaw), 0.0f, cosf(m_Yaw)));
			m_pShadow->Dist = gpCurrentCamera->GetZOrder(&m_pShadow->Pos);
			m_pShadow->RenderShadow();
		}
	}
	for (int i = 0; i < m_numPieces; i++) {
		const sPiece& loose = m_Pieces[i];
		cRenderObject* piece = m_pDrawn[i];
		float fade = 0.0f;
		if (loose.m_Off) {
			piece->Pos = loose.m_Pos;
			piece->Rot = loose.m_Rot;
			fade = m_Mode == BurstMode ? 0.0f : Clamp(loose.m_Time - 3.0f, 0.0f, 1.0f);
		}
		else {
			Place(i, piece->Pos, piece->Rot);
		}
		// As cObject::IsVisible does it.
		float radius = piece->pModel->Radius, dist = gpCurrentCamera->GetZOrder(&piece->Pos), front = dist - radius;
		if (fade >= 1.0f || dist + radius <= 0.1f || !(front < piece->GetFadeBack()) || !gpCurrentCamera->IsSphereVisible(&piece->Pos, radius)) {
			continue;
		}
		piece->Dist = dist;
		float distance = front > piece->GetFadeFront() ? (front - piece->Near) * piece->GetFadeScalar() : 0.0f;
		piece->SetFade(fade > distance ? fade : distance);
		piece->Render();
	}
}
} // namespace

void PlusPlane::Load(int p_explore)
{
	Unload();
	if (!PlusSpecial::Kinds() || !gpRaceData->m_pRacer[0]) {
		return;
	}
	for (int i = 0; i < (int) (sizeof(s_Spots) / sizeof(s_Spots[0])); i++) {
		if (s_Spots[i].m_World == gpRaceData->WorldID && s_Spots[i].m_Explore == (p_explore != 0)) {
			static sInitCObject s_desc(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Hidden Plane"), &String24(""));
			s_pPlane = new cHiddenPlane(s_Spots[i], &s_desc);
			s_pPlane->InitialiseObject();
			s_pPlane->GetControl().SetNoAutoDelete(1);
		}
	}
}

void PlusPlane::Unload()
{
	if (s_pPlane) {
		s_pPlane->ShutDownObject();
		delete s_pPlane;
		s_pPlane = 0;
	}
}

int PlusPlane::Flying()
{
	return s_pPlane && s_pPlane->m_Mode != HiddenMode;
}

float PlusPlane::Speed()
{
	return s_pPlane->m_Speed;
}

int PlusPlane::State(float* p_state)
{
	if (!s_pPlane) {
		return -1;
	}
	const cHiddenPlane& plane = *s_pPlane;
	int off = 0;
	for (int i = 0; i < plane.m_numPieces; i++) {
		off += plane.m_Pieces[i].m_Off;
	}
	float state[8] = {plane.m_Pos.x, plane.m_Pos.y, plane.m_Pos.z, plane.m_Yaw, plane.m_Pitch, plane.m_Bank, plane.m_Speed, (float) off};
	memcpy(p_state, state, sizeof(state));
	return plane.m_Mode;
}

int PlusPlane::Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_rot)
{
	if (!Flying() || p_racer != gpRaceData->m_pRacer[0]) {
		return 0;
	}
	p_pos = s_pPlane->m_Seat;
	Turn(p_pos, s_pPlane->m_Rot);
	p_pos += s_pPlane->m_Pos;
	p_rot = s_pPlane->m_Rot;
	return 1;
}

int PlusPlane::Camera(cLegoRacer* p_racer, cCamera* p_camera)
{
	if (!Flying() || p_racer != gpRaceData->m_pRacer[0]) {
		return 0;
	}
	cHiddenPlane& plane = *s_pPlane;
	float size = plane.m_Spot.m_Nose > plane.m_Spot.m_Wing ? plane.m_Spot.m_Nose : plane.m_Spot.m_Wing;
	float distance = size * 2.1f + 5.0f + plane.m_Speed * 0.1f;
	if (plane.m_CamSnap) {
		plane.m_CamYaw = plane.m_Yaw;
		plane.m_CamPitch = 0.0f;
		plane.m_CamFar = distance;
		plane.m_CamSnap = 0;
	}
	float turn = plane.m_Yaw - plane.m_CamYaw;
	while (turn > 3.14159265f) {
		turn -= 6.2831853f;
	}
	while (turn < -3.14159265f) {
		turn += 6.2831853f;
	}
	plane.m_CamYaw += turn * 0.11f;
	plane.m_CamPitch += (plane.m_Pitch * 0.65f - plane.m_CamPitch) * 0.09f;
	plane.m_CamFar += (distance - plane.m_CamFar) * 0.08f;
	float yaw = plane.m_CamYaw + (plane.m_CamBack ? 3.14159265f : 0.0f), flat = cosf(plane.m_CamPitch);
	Vector way(sinf(yaw) * flat, sinf(plane.m_CamPitch), cosf(yaw) * flat);
	Vector look = plane.m_Pos, eye, at, normal;
	look.y += 2.0f;
	eye = look;
	eye.AddScaled(way, -plane.m_CamFar);
	eye.y += 1.0f + size * 0.45f;
	if (plane.Ray(look, eye, at, normal)) { // not into a hill
		eye = Mix(look, at, 0.85f);
		eye.y += 0.8f;
	}
	float low = plane.Under(eye, 3.0f).m_Y + 1.2f;
	eye.y = eye.y < low ? low : eye.y;
	look.AddScaled(way, 7.0f);
	p_camera->Zoom = 90.0f;
	p_camera->PointAtThereFromHere(eye, look, Vector(0.0f, 1.0f, 0.0f));
	return 1;
}
