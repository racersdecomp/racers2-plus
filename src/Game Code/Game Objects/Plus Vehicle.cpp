// PLUS: Berg, the blimp and the shuttle as cars (Plus Vehicle.h).

#include "Game Code/Game Objects/Plus Vehicle.h"

#include "Engine/Animation/Anim Master.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Lego Berg Racer.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Maths.h"
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Weapons/Weapons Manager.h"

#include <math.h>
#include <string.h>

using namespace PlusMaths;

int PlusVehicle::Count = 0;

namespace
{
using namespace PlusVehicle;

const int c_vehicles = 8;
const int c_parts = 3;
const float c_groundY = -0.45f; // the road, from the car's body

struct sPart {
	const char* m_Model;
	Vector m_At;  // on the first part, in that model's units
	float m_Spin; // radians a second about its own Z axis
};

struct sBrick {
	short m_Brick, m_Quarter;
	Vector m_At;
};

struct sInfo {
	const char* m_Name; // /playas
	const char* m_Title;
	int m_Chassis;      // its index; the brick is never seen, but the engine's sound goes with it
	int m_ChassisBrick;
	const sBrick* m_pBricks; // what flies off
	int m_numBricks;
	float m_CamLength;  // of a car for which the camera would stand right
	float m_Length;     // of the drawn model, in the race and in the menus' picture
	float m_MenuLength;
	float m_Height;     // its lowest point over the road
	int m_numParts;
	sPart m_Parts[c_parts];
};

#include "Game Code/Game Objects/Plus Vehicle Table.h"

// Berg. At his smallest he is c_smallest of his full size; then the next hit pops him.
const float c_smallest = 0.4f;
const Vector c_bergBox(1.35f, 1.5f, 1.2f); // half of his collision box at full size: within what a car's may be
const float c_strideSpeed = 18.0f; // how fast he goes at full size when the run is played at its own pace
const float c_step = 5.0f;         // frames of the run from one foot to the other
const float c_hips = 1.85f;        // the figure's origin over its soles

enum eSound { StepSound, HurtSound, PopSound, c_sounds };
const char* const c_soundNames[c_sounds] = {"BergStep", "BergHurt", "BergPop"};
const char* const c_soundFiles[c_sounds] = {"game data\\sounds\\footstep\\grass07.vag",
	"game data\\sounds\\voices\\ingame char spots\\berg\\berg_ow.vag",
	"game data\\sounds\\voices\\ingame char spots\\berg\\bergwoah.vag"};

struct sBerg {
	cSkeleton* m_pFigure;
	int m_Idle, m_Run;   // clips
	float m_Width, m_Length; // his shadow at full size
	cSoundVoice* m_pSounds[c_sounds];
	float m_Size, m_Boxed; // now, and when the box was made
	float m_Running;  // 0 standing to 1 running
	float m_Frame;    // of the run, a tick ago
	float m_Lean, m_Roll;
	float m_HurtWait;
	float m_Speed, m_Air; // m_Air: seconds off the ground
	Quaternion m_Turn; // from the car's
	float m_IceWait;
};

struct sVehicle {
	cLegoCar* m_pCar;
	int m_Kind;
	cRenderObject* m_pParts[c_parts];
	float m_Scale;
	Vector m_Offset; // of the first part, from the car's body
	sBerg m_Berg;
};

sVehicle s_Vehicles[c_vehicles];
sBrickCreationWrapper s_Sets[c_kinds];
int s_IsBerg[c_vehicles]; // by racer: known before the car is made and until the last of it is gone

struct sPicture {
	cSkeleton* m_pFigure;
	int m_Posed;
	cRenderObject* m_pParts[c_parts];
	Vector m_At[c_parts];
};
sPicture s_Pictures[c_kinds];
int s_Holders = 0;

const Quaternion c_level(Vector(0.0f, 0.0f, 0.0f), 1.0f);

sVehicle* Find(const cLegoCar* p_car)
{
	for (int i = 0; PlusVehicle::Count && i < c_vehicles; i++) {
		if (p_car && s_Vehicles[i].m_pCar == p_car) {
			return &s_Vehicles[i];
		}
	}
	return 0;
}

// Scales this instance's own copy of the model: positions only, so normals and lighting stay as they are.
void ScaleModel(cModel* p_model, float p_scale)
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

// The parts at p_length, and where the first belongs for the lowest point to be at p_bottom over the middle of the car.
void LoadParts(const sInfo& p_info, cObject* p_owner, float p_length, float p_bottom, cRenderObject** p_parts, float& p_scale,
	Vector& p_offset)
{
	Vector origin(0.0f, 0.0f, 0.0f);
	int i;
	for (i = 0; i < p_info.m_numParts; i++) {
		// An own copy of the model (the last argument): it is scaled, and a track may use the same one.
		p_parts[i] = new cRenderObject(p_owner, sFileName(p_info.m_Parts[i].m_Model), &origin, &c_level, 1);
		p_parts[i]->Initialise();
	}
	Vector min, max;
	p_parts[0]->pModel->pBoundingBox->GetExtents(min, max);
	p_scale = p_length / (max.z - min.z);
	p_offset = Vector(-0.5f * (min.x + max.x) * p_scale, p_bottom - min.y * p_scale, -0.5f * (min.z + max.z) * p_scale);
	for (i = 0; i < p_info.m_numParts; i++) {
		ScaleModel(p_parts[i]->pModel, p_scale);
	}
}

void FreeParts(const sInfo& p_info, cRenderObject** p_parts)
{
	for (int i = p_info.m_numParts - 1; i >= 0; i--) {
		p_parts[i]->ShutDown();
		delete p_parts[i];
		p_parts[i] = 0;
	}
}

// Berg's figure: bones and skin. It moves nothing and touches nothing, and is drawn only by Draw.
cSkeleton* LoadFigure(int& p_idle, int& p_run)
{
	cSkeleton* figure = new cSkeleton(BergInitSkel);
	figure->Name = String24("PlusBerg");
	figure->InitialiseObject();
	figure->GetControl().SetNoAutoDelete(1);
	figure->GetControl().SetPhysicsSleep(1);
	figure->GetControl().SetRenderSleep(1);
	cCollisionSystem::DisableCollisions(figure->GetCollisionObject());
	cAnimMaster* anim = figure->m_pAnimMaster;
	anim->m_Mode = 1;
	p_idle = anim->FindAnimationID((char*) "IDLE_LOOP", 1);
	p_run = anim->FindAnimationID((char*) "RUN_LOOP", 1);
	anim->InitAnimIDIntoSlot(p_idle, 0);
	anim->InitAnimIDIntoSlot(p_run, 1);
	anim->SetManualParameters(0, 1.0f, 1.0f, 0);
	anim->SetManualParameters(1, 1.0f, 0.0f, 0);
	figure->pRenderObject->SetFading(0);
	return figure;
}

void FreeFigure(cSkeleton* p_figure)
{
	p_figure->ShutDownObject();
	delete p_figure;
}

// His size goes with his health.
float SizeFor(const cLegoCar* p_car)
{
	return c_smallest + (1.0f - c_smallest) * Clamp(p_car->m_Health / p_car->m_maxHealth, 0.0f, 1.0f);
}

void MakeBox(cLegoCar* p_car, sBerg& p_berg)
{
	cCarShellManager* shell = p_car->m_pShellManager;
	scOBox box = *shell->m_pBoundsShell->m_Shape.m_pBoxes;
	box.m_Half = c_bergBox;
	box.m_Half *= p_berg.m_Size;
	box.m_Centre = Vector(0.0f, box.m_Half.y, 0.0f);
	shell->m_pBoundsShell->ResetBoundingBox(box);
	shell->SetShellSize();
	p_berg.m_Boxed = p_berg.m_Size;
	if (p_car->m_pRacer->m_Mode != tRacerModeOnFoot && !p_car->m_pRacer->HasLeftRace()) {
		cCollisionSystem::DisableCollisions(shell->m_pCarCollObject); // as the shell manager does for a brick
		cCollisionSystem::EnableCollisions(shell->m_pCarCollObject);
	}
}

void ResetBerg(cLegoCar* p_car, sBerg& p_berg)
{
	p_berg.m_Size = SizeFor(p_car);
	p_berg.m_Running = p_berg.m_Frame = p_berg.m_Lean = p_berg.m_Roll = 0.0f;
	p_berg.m_HurtWait = p_berg.m_Speed = p_berg.m_Air = p_berg.m_IceWait = 0.0f;
	p_berg.m_Turn = c_level;
	cAnimMaster* anim = p_berg.m_pFigure->m_pAnimMaster;
	anim->ResetAnimations();
	anim->SetManualParameters(0, 1.0f, 1.0f, 0);
	anim->SetManualParameters(1, 1.0f, 0.0f, 0);
	MakeBox(p_car, p_berg);
}

void Sound(sBerg& p_berg, int p_which, float p_volume)
{
	cSoundVoice* sound = p_berg.m_pSounds[p_which];
	sound->SetVol(p_volume, p_volume);
	sound->SetPitch(1.0f + (1.0f - p_berg.m_Size) * 0.9f); // the smaller, the higher
	sound->StartSound();
}

void Dust(const Vector& p_at, float p_strength)
{
	gpLegoCollisionEffects->SpawnSparks(&p_at, p_strength, cBGRA(0xffffffff), 0.5f);
}

void LoadBerg(cLegoCar* p_car, sBerg& p_berg)
{
	p_berg.m_pFigure = LoadFigure(p_berg.m_Idle, p_berg.m_Run);
	cRenderObject* body = p_berg.m_pFigure->pRenderObject;
	body->SetShadowable(1, (char*) "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
	sShadowInfo* shadow = body->pModel->pShadowFaceInfo;
	shadow->SetDimensions(*body->pModel->pBoundingBox, 0.8f, 1.25f);
	shadow->SetNoOffset();
	p_berg.m_Width = shadow->Width;
	p_berg.m_Length = shadow->Length;
	gTheGameManager.AddToShieldAnimator(body, 0);
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = 0; i < c_sounds; i++) {
		String24 name(c_soundNames[i]);
		sInitSoundEffect desc(name, sFileName(c_soundFiles[i]), p_car->GetName());
		sound->SfxAddSound(&desc, p_car, 0);
		p_berg.m_pSounds[i] = sound->SfxGetSound(p_car, &name);
		p_berg.m_pSounds[i]->SetVol(0.5f, 0.5f);
		p_berg.m_pSounds[i]->SetPitch(1.0f);
		p_berg.m_pSounds[i]->SetFlags(0x180);
		p_berg.m_pSounds[i]->StopSound();
	}
	ResetBerg(p_car, p_berg);
}

void UnloadBerg(sBerg& p_berg)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = c_sounds - 1; i >= 0; i--) {
		sound->SfxRemoveSound(p_berg.m_pSounds[i]);
	}
	cRenderObject* body = p_berg.m_pFigure->pRenderObject;
	gTheGameManager.RemoveFromShieldAnimator(body);
	body->SetShadowable(0, 0, 1);
	FreeFigure(p_berg.m_pFigure);
}

void UpdateBerg(cLegoCar* p_car, sBerg& p_berg, float p_time)
{
	cLegoRacer* racer = p_car->m_pRacer;
	const Matrix& m = *p_car->GetRotationMat();
	Vector up, ahead, vel = p_car->GetVel();
	m.Column(1, up);
	m.Column(2, ahead);
	if (p_berg.m_IceWait > 0.0f) {
		p_berg.m_IceWait -= p_time;
	}

	// His size follows his health within a few ticks.
	SubFrame::Track(&p_berg.m_Size, 1);
	float goal = SizeFor(p_car);
	if (goal < p_berg.m_Size - 0.01f && p_berg.m_HurtWait <= 0.0f) {
		p_berg.m_HurtWait = 0.5f;
		Sound(p_berg, HurtSound, 0.8f);
	}
	p_berg.m_HurtWait -= p_time;
	p_berg.m_Size = Towards(p_berg.m_Size, goal, p_time * 8.0f);
	if (fabsf(p_berg.m_Size - goal) < 0.002f) {
		p_berg.m_Size = goal;
	}
	if (fabsf(p_berg.m_Size - p_berg.m_Boxed) > 0.01f || (p_berg.m_Size == goal && p_berg.m_Boxed != goal)) {
		MakeBox(p_car, p_berg);
	}

	// Stand or run, the feet as fast as the ground goes by.
	p_berg.m_Air = p_car->m_WheelsOnGround > 0 ? 0.0f : p_berg.m_Air + p_time;
	int ground = p_berg.m_Air < 0.15f;
	Vector flat = vel;
	flat.AddScaled(up, -vel.Dot(up));
	float speed = flat.GetLength(), forward = vel.Dot(ahead);
	p_berg.m_Running = Clamp(p_berg.m_Running + (speed > 1.5f ? p_time * 5.0f : p_time * -3.0f), 0.0f, 1.0f);
	float pace = Clamp(speed / (c_strideSpeed * p_berg.m_Size), 0.4f, 4.0f);
	if (!ground) {
		pace = 0.5f;
	}
	cAnimMaster* anim = p_berg.m_pFigure->m_pAnimMaster;
	anim->SetManualParameters(0, 1.0f, 1.0f - p_berg.m_Running, 0);
	anim->SetManualParameters(1, forward < -1.0f ? -pace : pace, p_berg.m_Running, 0);
	float frame = anim->m_Tracks[1]->m_Pose.m_Frame;
	if (p_berg.m_Running > 0.5f && ground
		&& (frame < c_step) != (p_berg.m_Frame < c_step)) {
		Sound(p_berg, StepSound, Clamp(0.2f + speed * 0.008f, 0.0f, 0.5f) * (0.4f + 0.6f * p_berg.m_Size));
		Vector at = *p_car->GetPosition();
		at.AddScaled(up, c_groundY);
		const sPhysicalSurfaceProps& surface = racer->m_Surface;
		if (surface.m_EffectScale >= 0.1f) {
			gpLegoCollisionEffects->SpawnSparks(&at, speed * 0.7f * p_berg.m_Size, surface.m_Colour, surface.m_EffectScale);
		}
	}
	p_berg.m_Frame = frame;

	// Halfway between the road's upright and the world's, leaning into speed and turns.
	float gain = (speed - p_berg.m_Speed) / (p_time > 0.001f ? p_time : 1.0f / 30.0f);
	p_berg.m_Speed = speed;
	p_berg.m_Lean = Towards(p_berg.m_Lean, Clamp(forward * 0.004f, -0.08f, 0.2f) + Clamp(gain * 0.004f, -0.16f, 0.12f), p_time * 5.0f);
	p_berg.m_Roll = Towards(p_berg.m_Roll, Clamp(p_car->GetMobilePhysics()->w.Dot(up) * forward * 0.004f, -0.22f, 0.22f), p_time * 5.0f);
	Vector base(m.m[1][0], m.m[1][1], m.m[1][2]);
	base = base.y > 0.3f ? Mix(Vector(0.0f, 1.0f, 0.0f), base, 0.5f) : Vector(0.0f, 1.0f, 0.0f);
	base.x += p_berg.m_Roll;
	base.z += p_berg.m_Lean;
	base *= 1.0f / base.GetLength();
	SubFrame::TrackRotation(&p_berg.m_Turn.V.x);
	p_berg.m_Turn = Upright(base, Vector(0.0f, 0.0f, 1.0f));
}

// Drawn as the car's own instance would be: the shield, the tornado and stealth act on that.
void DrawPiece(cLegoCar* p_car, cRenderObject* p_piece)
{
	cRenderObject* car = p_car->pRenderObject;
	p_piece->MaterialIndex = car->MaterialIndex;
	p_piece->TextureBlend = car->TextureBlend;
	p_piece->RenderProperties = car->RenderProperties;
	p_piece->OverrideType = car->OverrideType;
	p_piece->Dist = car->Dist;
	p_piece->SetFade(p_car->m_FadeValue > 0.0f ? p_car->m_FadeValue : 0.0f);
	if (p_car->m_FadeValue < 1.0f) {
		p_piece->Render();
	}
}

// The models are bigger than the chassis whose bounds say whether the car is in view.
int InView(cLegoCar* p_car, const cRenderObject* p_piece, const Vector& p_at)
{
	return p_car->IsVisible() == 1 || gpCurrentCamera->IsSphereVisible(&p_at, p_piece->pModel->Radius);
}

void DrawVehicle(sVehicle& p_vehicle)
{
	cLegoCar* car = p_vehicle.m_pCar;
	cRenderObject* instance = car->pRenderObject;
	Matrix turn;
	turn = instance->Rot;
	// instance->Pos is where the bricks are drawn: the body plus the chassis's render offset.
	Vector drawn = car->m_RenderOffset;
	drawn *= turn;
	Vector body = instance->Pos;
	body -= drawn;
	if (!InView(car, p_vehicle.m_Kind == Berg ? p_vehicle.m_Berg.m_pFigure->pRenderObject : p_vehicle.m_pParts[0], body)) {
		return;
	}
	if (p_vehicle.m_Kind == Berg) {
		sBerg& berg = p_vehicle.m_Berg;
		cRenderObject* figure = berg.m_pFigure->pRenderObject;
		Vector foot(0.0f, c_groundY + c_hips * berg.m_Size, 0.0f);
		foot *= turn;
		foot += body;
		Quaternion rot = instance->Rot;
		rot *= berg.m_Turn;
		figure->SetOrientation(rot);
		figure->SetPosition(foot);
		sShadowInfo* shadow = figure->pModel->pShadowFaceInfo;
		shadow->Width = berg.m_Width * berg.m_Size;
		shadow->Length = berg.m_Length * berg.m_Size;
		DrawPiece(car, figure);
		return;
	}
	const sInfo& info = s_Infos[p_vehicle.m_Kind];
	float time = ((float) GetLoopTimeController()->m_Ticks - SubFrame::Back()) * cAtomPhysics::PhysicsDeltaTime;
	for (int i = 0; i < info.m_numParts; i++) {
		const sPart& part = info.m_Parts[i];
		Vector place = part.m_At;
		place *= p_vehicle.m_Scale;
		place += p_vehicle.m_Offset;
		place *= turn;
		place += body;
		Quaternion rot = instance->Rot;
		if (part.m_Spin != 0.0f) {
			float half = fmodf(time * part.m_Spin, 2.0f * g_pi) * 0.5f;
			rot *= Quaternion(Vector(0.0f, 0.0f, sinf(half)), cosf(half));
			rot.Normalise();
		}
		p_vehicle.m_pParts[i]->SetOrientation(rot);
		p_vehicle.m_pParts[i]->SetPosition(place);
		DrawPiece(car, p_vehicle.m_pParts[i]);
	}
}
} // namespace

const char* PlusVehicle::Name(int p_kind)
{
	return s_Infos[p_kind].m_Name;
}

const char* PlusVehicle::Title(int p_kind)
{
	return s_Infos[p_kind].m_Title;
}

sBrickCreationWrapper* PlusVehicle::Set(int p_kind)
{
	const sInfo& info = s_Infos[p_kind];
	sBrickCreationWrapper* set = &s_Sets[p_kind];
	if (set->ActiveBricks) {
		return set;
	}
	memset((void*) set, 0, sizeof(*set));
	set->ActiveBricks = info.m_numBricks + 1;
	set->VersionNumber = 0x13;
	set->ChassisIndex = info.m_Chassis;
	set->CarMinBound = Vector(-1.6f, 0.0f, info.m_CamLength * -0.5f);
	set->CarMaxBound = Vector(1.6f, 3.0f, info.m_CamLength * 0.5f);
	for (int i = 0; i < info.m_numBricks; i++) {
		set->BrickData[i].UniqueID = info.m_pBricks[i].m_Brick;
		set->BrickData[i].UniqueRotation = info.m_pBricks[i].m_Quarter;
		set->BrickData[i].Position = info.m_pBricks[i].m_At;
	}
	// The mark: no builder puts the chassis off its place.
	set->BrickData[info.m_numBricks].UniqueID = info.m_ChassisBrick;
	set->BrickData[info.m_numBricks].Position = Vector(0.125f, 0.375f, 0.125f * (float) p_kind);
	return set;
}

int PlusVehicle::KindOf(const sBrickCreationWrapper& p_set)
{
	for (int k = 0; k < c_kinds; k++) {
		const sBrickCreationWrapper* set = Set(k);
		if (p_set.ActiveBricks == set->ActiveBricks && p_set.ChassisIndex == set->ChassisIndex
			&& memcmp((const void*) p_set.BrickData, (const void*) set->BrickData, set->ActiveBricks * sizeof(sBrickCreationInfo)) == 0) {
			return k;
		}
	}
	return -1;
}

int PlusVehicle::Picture(int p_kind, int p_index, cModel*& p_model, Vector& p_pos, Quaternion& p_rot)
{
	sPicture& picture = s_Pictures[p_kind];
	p_rot = c_level;
	if (p_kind == Berg) {
		if (p_index || !picture.m_pFigure) {
			return 0;
		}
		if (!picture.m_Posed) {
			picture.m_Posed = 1;
			picture.m_pFigure->PreRenderFunc(); // "drawn": the next lines work the bones out
			picture.m_pFigure->m_pAnimMaster->UpdateObject(1.0f / 30.0f);
			picture.m_pFigure->UpdateObject(1.0f / 30.0f);
			picture.m_pFigure->PreRenderFunc(); // the skin; it stays as it is
		}
		p_model = picture.m_pFigure->pRenderObject->pModel;
		p_pos = Vector(0.0f, c_hips + 0.3f, 0.0f);
		return 1;
	}
	if (p_index >= s_Infos[p_kind].m_numParts || !picture.m_pParts[0]) {
		return 0;
	}
	p_model = picture.m_pParts[p_index]->pModel;
	p_pos = picture.m_At[p_index];
	return 1;
}

// With the front end's bricks, since the renderer makes the vertex buffers at the end of the loading.
void PlusVehicle::HoldPictures()
{
	if (s_Holders++) {
		return;
	}
	for (int k = 0; k < c_kinds; k++) {
		const sInfo& info = s_Infos[k];
		sPicture& picture = s_Pictures[k];
		if (k == Berg) {
			int idle, run;
			picture.m_pFigure = LoadFigure(idle, run);
			picture.m_pFigure->GetControl().SetUpdateSleep(1);
			picture.m_pFigure->m_pAnimMaster->GetControl().SetUpdateSleep(1);
			picture.m_Posed = 0;
			continue;
		}
		float scale;
		Vector offset;
		LoadParts(info, 0, info.m_MenuLength, 0.3f, picture.m_pParts, scale, offset);
		for (int i = 0; i < info.m_numParts; i++) {
			picture.m_At[i] = info.m_Parts[i].m_At;
			picture.m_At[i] *= scale;
			picture.m_At[i] += offset;
		}
	}
}

void PlusVehicle::ReleasePictures()
{
	if (--s_Holders) {
		return;
	}
	for (int k = c_kinds - 1; k >= 0; k--) {
		sPicture& picture = s_Pictures[k];
		if (picture.m_pFigure) {
			FreeFigure(picture.m_pFigure);
			picture.m_pFigure = 0;
		}
		if (picture.m_pParts[0]) {
			FreeParts(s_Infos[k], picture.m_pParts);
		}
	}
}

void PlusVehicle::NewRacer(int p_racer)
{
	if (p_racer >= 0 && p_racer < c_vehicles) {
		s_IsBerg[p_racer] = KindOf(gpRaceData->RacerData[p_racer].Bricks) == Berg;
	}
}

int PlusVehicle::IsBerg(const cLegoRacer* p_racer)
{
	return p_racer->m_RacerID >= 0 && p_racer->m_RacerID < c_vehicles && s_IsBerg[p_racer->m_RacerID];
}

void PlusVehicle::Load(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle) {
		if (vehicle->m_Kind == Berg) {
			ResetBerg(p_car, vehicle->m_Berg); // the race starts again
		}
		return;
	}
	int kind = KindOf(*p_car->m_pBricks);
	for (int i = 0; kind >= 0 && i < c_vehicles && !vehicle; i++) {
		if (!s_Vehicles[i].m_pCar) {
			vehicle = &s_Vehicles[i];
		}
	}
	if (!vehicle) {
		return;
	}
	const sInfo& info = s_Infos[kind];
	vehicle->m_pCar = p_car;
	vehicle->m_Kind = kind;
	Count++;
	if (kind == Berg) {
		LoadBerg(p_car, vehicle->m_Berg);
		return;
	}
	LoadParts(info, p_car, info.m_Length, info.m_Height + c_groundY, vehicle->m_pParts, vehicle->m_Scale, vehicle->m_Offset);
	cRenderObject* first = vehicle->m_pParts[0];
	first->SetShadowable(1, (char*) "game data\\common\\effects\\shadow\\fly_shadow.tga", 0);
	first->pModel->pShadowFaceInfo->SetDimensions(*first->pModel->pBoundingBox, 1.0f, 1.0f);
}

void PlusVehicle::Unload(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return;
	}
	if (vehicle->m_Kind == Berg) {
		UnloadBerg(vehicle->m_Berg);
	}
	else {
		vehicle->m_pParts[0]->SetShadowable(0, 0, 1);
		FreeParts(s_Infos[vehicle->m_Kind], vehicle->m_pParts);
	}
	memset((void*) vehicle, 0, sizeof(*vehicle));
	Count--;
}

int PlusVehicle::KindOf(const cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	return vehicle ? vehicle->m_Kind : -1;
}

void PlusVehicle::Update(cLegoCar* p_car, float p_time)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle && vehicle->m_Kind == Berg) {
		UpdateBerg(p_car, vehicle->m_Berg, p_time);
	}
}

float PlusVehicle::SkinSize(const cSkeleton* p_skeleton)
{
	for (int i = 0; Count && i < c_vehicles; i++) {
		if (s_Vehicles[i].m_pCar && s_Vehicles[i].m_Kind == Berg && s_Vehicles[i].m_Berg.m_pFigure == p_skeleton) {
			return s_Vehicles[i].m_Berg.m_Size;
		}
	}
	return 1.0f;
}

int PlusVehicle::BlockHit(cLegoRacer* p_racer, int p_weapon)
{
	if (!Count || !IsBerg(p_racer) || p_racer->m_Mode == tRacerModeOnFoot) {
		return 0;
	}
	if (p_racer->m_ShieldTime > 0.0f) {
		return 1;
	}
	if (p_weapon != tWeaponTornado) { // it throws him about for a while and takes nothing off him
		p_racer->RaiseShield();
	}
	return 0;
}

void PlusVehicle::Fire(cLegoRacer* p_racer)
{
	sVehicle* vehicle = Count && IsBerg(p_racer) ? Find(((cLegoNormalRacer*) p_racer)->m_pCar) : 0;
	cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
	if (!vehicle || vehicle->m_Berg.m_IceWait > 0.0f || p_racer->m_ControlType != tRacerControlHuman
		|| vehicle->m_pCar->m_WheelsOnGround == 0 || weapons->DoesRacerHaveAWeapon(p_racer)) {
		return;
	}
	sAIEventData data;
	data.m_pRacer = p_racer;
	data.m_WeaponType = tWeaponIceCrystal;
	weapons->ProcessMessage(LRMSG_PlayerDemandsWeapon, &data);
	weapons->ProcessMessage(LRMSG_PlayerFiresWeapon, p_racer);
	int humans = 0;
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		humans += gpRaceData->RacerData[i].ControlType == tRacerControlHuman;
	}
	vehicle->m_Berg.m_IceWait = humans > 1 ? 4.0f : 1.0f;
}

void PlusVehicle::Wrecked(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle || vehicle->m_Kind != Berg) {
		return;
	}
	Sound(vehicle->m_Berg, PopSound, 0.9f);
	for (int i = 0; i < 12; i++) {
		float angle = (float) i * (2.0f * g_pi / 12.0f);
		Vector at = *p_car->GetPosition();
		at.x += cosf(angle) * 0.9f;
		at.y += (float) (i % 3) * 0.6f;
		at.z += sinf(angle) * 0.9f;
		Dust(at, 30.0f);
	}
}

int PlusVehicle::Draw(cObject* p_object)
{
	for (int v = 0; v < c_vehicles; v++) {
		sVehicle& vehicle = s_Vehicles[v];
		cLegoCar* car = vehicle.m_pCar;
		if (!car) {
			continue;
		}
		if (p_object == (cObject*) car) {
			DrawVehicle(vehicle);
			return 1;
		}
		for (int i = 0; i < 4; i++) {
			if (p_object == (cObject*) car->m_Wheels[i]) {
				return 1;
			}
		}
		// The bricks on the car (each is an object of its own); the ones knocked off are drawn as they fly.
		cCarBrickManager* bricks = car->m_pBrickManager;
		for (int b = 0; b < bricks->m_numBricks; b++) {
			if (p_object == (cObject*) bricks->m_ppBricks[b]) {
				return bricks->m_ppBricks[b]->m_State & 1;
			}
		}
		// The driver, while in the car; on foot (the car is wrecked) the figure shows as usual.
		cLegoNormalRacer* racer = (cLegoNormalRacer*) car->m_pRacer;
		cLegoMiniFig* figure = racer->m_pMiniFig;
		if (figure && figure->m_State == tMiniFigModeDriving
			&& (p_object == (cObject*) figure->m_pBody || p_object == (cObject*) figure->m_pHead)) {
			return 1;
		}
	}
	return 0;
}
