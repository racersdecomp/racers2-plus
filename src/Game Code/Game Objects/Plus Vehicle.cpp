// PLUS: the blimp and the shuttle as the player's car (Plus Vehicle.h).

#include "Game Code/Game Objects/Plus Vehicle.h"

#include "Engine/Core/Text Case.h"
#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Render/Visualization Objects.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Minifigs.h"

cLegoCar* PlusVehicle::Car = 0;

namespace
{
const int MaxParts = 3;

struct sPartInfo {
	const char* m_Model;
	float m_X; // where it hangs on the first part, in that model's units
	float m_Y;
	float m_Z;
	float m_Spin; // radians a second about its own Z axis
};

struct sVehicleInfo {
	const char* m_Name;
	float m_Length; // the model's length, in car lengths
	float m_Width;  // and at most this many car widths
	float m_Height; // bottom of the model above the ground
	int m_Parts;
	sPartInfo m_Part[MaxParts];
};

// The blimp is Sandy Bay's (its two propellers as SANDY.WRL places and turns them); the shuttle is the Mars shuttle.
const sVehicleInfo s_Vehicles[] = {
	{"blimp", 1.7f, 2.4f, 0.35f, 3,
		{{"game data\\sandy island\\objects\\models\\air_ship.md2", 0.0f, 0.0f, 0.0f, 0.0f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", -2.416f, -3.012f, -7.005f, 13.09f},
			{"game data\\sandy island\\objects\\models\\air_ship_prop.md2", 2.296f, -3.005f, -7.006f, 13.09f}}},
	{"shuttle", 1.35f, 2.4f, 0.6f, 1, {{"game data\\lom\\objects\\models\\shuttle.md2", 0.0f, 0.0f, 0.0f, 0.0f}}},
};

const sVehicleInfo* s_Info;
cRenderObject* s_Parts[MaxParts];
float s_Scale;
float s_OffsetX; // from the car's physics body to the first part's origin, in the car's frame
float s_OffsetY;
float s_OffsetZ;

// The car's physics body rides about this far above the road.
const float GroundBelowBody = 0.45f;

const sVehicleInfo* Chosen()
{
	char name[16];
	if (!HasCommandLineSwitch("/playas") || !GetCommandLineSwitchString("/playas", name, sizeof(name))) {
		return 0;
	}
	for (unsigned int i = 0; i < sizeof(s_Vehicles) / sizeof(s_Vehicles[0]); i++) {
		if (StrCompareNoCase(name, s_Vehicles[i].m_Name) == 0) {
			return &s_Vehicles[i];
		}
	}
	return 0;
}

// Scales this instance's own copy of the model: positions only, so normals and lighting stay as they are.
void Scale(cModel* p_model, float p_scale)
{
	sModelGroup* groups = p_model->GetGroups();
	for (int i = 0; i < p_model->NumDetailLevels; i++) {
		for (int j = 0; j < groups[i].NumRenderGroups; j++) {
			cVertexBuffer* buffer = groups[i].pRenderGroups[j].pVertexBuffer;
			if (groups[i].pPositions) {
				groups[i].pPositions[j] *= p_scale;
			}
			if (buffer && buffer->Open(0, buffer->GetNumVertices(), 0, 0) == 1) {
				buffer->SetVertex(0);
				for (int v = 0; v < buffer->GetNumVertices(); v++) {
					*buffer->GetVector() *= p_scale;
					buffer->SetNextVertex();
				}
				buffer->Close(1);
			}
		}
	}
	p_model->Radius *= p_scale;
	cBoundingBox* box = p_model->pBoundingBox;
	if (box) {
		for (int i = 0; i < 8; i++) {
			box->Corners[i] *= p_scale;
		}
		box->Centre *= p_scale;
		box->Radius *= p_scale;
	}
}

void DrawParts(cLegoCar* p_car)
{
	cRenderObject* car = p_car->pRenderObject;
	Matrix turn;
	turn = car->Rot;
	// car->Pos is where the bricks are drawn: the body plus the chassis's render offset.
	Vector drawn = p_car->m_RenderOffset;
	drawn *= turn;
	Vector body = car->Pos;
	body -= drawn;
	float time = (float) GetLoopTimeController()->m_Ticks * cAtomPhysics::PhysicsDeltaTime;
	for (int i = 0; i < s_Info->m_Parts; i++) {
		const sPartInfo& info = s_Info->m_Part[i];
		cRenderObject* part = s_Parts[i];
		Vector place(s_OffsetX + info.m_X * s_Scale, s_OffsetY + info.m_Y * s_Scale, s_OffsetZ + info.m_Z * s_Scale);
		place *= turn;
		place += body;
		Quaternion rot = car->Rot;
		if (info.m_Spin != 0.0f) {
			float half = fmodf(time * info.m_Spin, 2.0f * g_pi) * 0.5f;
			rot *= Quaternion(Vector(0.0f, 0.0f, sinf(half)), cosf(half));
			rot.Normalise();
		}
		part->SetOrientation(rot);
		part->SetPosition(place);
		// The shield, the tornado and stealth act on the car's own instance: the parts follow it.
		part->MaterialIndex = car->MaterialIndex;
		part->TextureBlend = car->TextureBlend;
		part->RenderProperties = car->RenderProperties;
		part->OverrideType = car->OverrideType;
		part->Dist = car->Dist;
		if (p_car->m_FadeValue > 0.0f) {
			part->SetFade(p_car->m_FadeValue);
		}
		else {
			part->SetFade(0.0f);
		}
		if (p_car->m_FadeValue < 1.0f) {
			part->Render();
		}
	}
}
} // namespace

void PlusVehicle::Load(cLegoCar* p_car)
{
	cLegoRacer* racer = p_car->m_pRacer;
	if (Car || racer->m_ControlType != tRacerControlHuman || racer->m_RacerType != tRacerTypeNormal
		|| gpRaceData->GameType != tGameTypeOnePlayer
		|| (gpRaceData->RaceType != tRaceTypeArcade && gpRaceData->RaceType != tRaceTypeQuickRace
			&& gpRaceData->RaceType != tRaceTypeLeague)) {
		return;
	}
	s_Info = Chosen();
	if (!s_Info) {
		return;
	}

	Vector origin(0.0f, 0.0f, 0.0f);
	Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	for (int i = 0; i < s_Info->m_Parts; i++) {
		// An own copy of the model (the last argument): it is scaled, and a track may use the same one.
		s_Parts[i] = new cRenderObject(p_car, sFileName(s_Info->m_Part[i].m_Model), &origin, &identity, 1);
		s_Parts[i]->Initialise();
	}

	Vector min;
	Vector max;
	s_Parts[0]->pModel->pBoundingBox->GetExtents(min, max);
	const sBrickCreationWrapper* bricks = p_car->m_pBricks;
	float length = bricks->CarMaxBound.z - bricks->CarMinBound.z;
	float width = bricks->CarMaxBound.x - bricks->CarMinBound.x;
	s_Scale = s_Info->m_Length * length / (max.z - min.z);
	float widest = s_Info->m_Width * width / (max.x - min.x);
	if (widest < s_Scale) {
		s_Scale = widest;
	}
	s_OffsetX = -0.5f * (min.x + max.x) * s_Scale;
	s_OffsetY = s_Info->m_Height - GroundBelowBody - min.y * s_Scale;
	s_OffsetZ = -0.5f * (min.z + max.z) * s_Scale;
	for (int j = 0; j < s_Info->m_Parts; j++) {
		Scale(s_Parts[j]->pModel, s_Scale);
	}
	Car = p_car;
}

void PlusVehicle::Unload(cLegoCar* p_car)
{
	if (p_car != Car) {
		return;
	}
	for (int i = 0; i < s_Info->m_Parts; i++) {
		s_Parts[i]->ShutDown();
		delete s_Parts[i];
		s_Parts[i] = 0;
	}
	Car = 0;
}

int PlusVehicle::Draw(cObject* p_object)
{
	cLegoCar* car = Car;
	if (p_object == (cObject*) car) {
		if (car->IsVisible() != 1) {
			return 0; // as a car: its shadow only
		}
		DrawParts(car);
		return 1;
	}
	for (int i = 0; i < 4; i++) {
		if (p_object == (cObject*) car->m_Wheels[i]) {
			return 1;
		}
	}
	// The bricks on the car (each is an object of its own); the ones knocked off are drawn as they fly.
	cCarBrickManager* bricks = car->m_pBrickManager;
	for (int b = 0; b < bricks->m_pLayout->ActiveBricks; b++) {
		if (&bricks->m_pLayout->BrickData[b] != bricks->m_pLayout->GetLastBrick()
			&& p_object == (cObject*) bricks->m_ppBricks[b]) {
			return (bricks->m_ppBricks[b]->m_State & 3) != 0;
		}
	}
	// The driver, while in the car; on foot (the car is wrecked) the figure shows as usual.
	cLegoNormalRacer* racer = (cLegoNormalRacer*) car->m_pRacer;
	cLegoMiniFig* figure = racer->m_pMiniFig;
	if (figure && racer->m_Mode != tRacerModeOnFoot
		&& (p_object == (cObject*) figure->m_pBody || p_object == (cObject*) figure->m_pHead)) {
		return 1;
	}
	return 0;
}
