// PLUS: Berg, the dinosaurs and the blimp as cars (Plus Vehicle.h).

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
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Maths.h"

#include <math.h>
#include <string.h>

using namespace PlusMaths;

int PlusVehicle::Count = 0;
int PlusVehicle::Figures = 0;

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

enum eSound { StepSound, HurtSound, PopSound, CallSound, c_sounds };

// A figure of bones and skin whose size is its health: Berg and the dinosaurs. Lengths are the model's own, at the size
// 1; the race draws it at m_Scale.
struct sBeast {
	const char* m_File;  // in game data\\animation, without its ending
	const char* m_Idle;  // clip; 0: it stands on straight legs in m_Run
	const char* m_Run;
	float m_Scale, m_MenuScale;
	float m_Hips;        // the figure's origin over its soles; of one that flies, over the road
	float m_Ahead;       // the figure's origin ahead of the car's middle
	Vector m_Box;        // half of the collision box at full size, in the race: within what a car's may be (2, 1.5, 2)
	float m_StrideSpeed; // how fast it goes at full size in the race when m_Run is played at its own pace
	float m_Slowest, m_Fastest; // m_Run's pace
	float m_Step1, m_Step2; // the frames of m_Run at which a foot comes down
	int m_LegBones;      // so many from m_FirstLeg on are legs, whose swing grows with the speed, up to
	float m_Swing;       // this many times the clip's
	float m_Bound;       // how high it bounds at speed
	int m_Flies;
	float m_LookUp, m_EyeUp; // the camera, higher than a car's: it sees the road over its back
	float m_Voice;       // pitch of its calls at full size
	unsigned int m_Puff; // the colour of what is left when it pops
	const char* m_Sounds[c_sounds]; // 0: none
	int m_FirstLeg;      // 0: bone 1
};

int FirstLeg(const sBeast& p_beast)
{
	return p_beast.m_FirstLeg ? p_beast.m_FirstLeg : 1;
}

struct sInfo {
	const char* m_Name; // /playas
	const char* m_Title;
	const sBeast* m_pBeast; // 0: the parts below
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

// At its smallest a beast is c_smallest of its full size; then the next hit pops it.
const float c_smallest = 0.4f;
const int c_legBones = 12;
const char* const c_soundNames[c_sounds] = {"BeastStep", "BeastHurt", "BeastPop", "BeastCall"};

struct sFigure {
	const sBeast* m_pBeast;
	cSkeleton* m_pSkeleton;
	float m_Swing; // of the legs: 1 as in the clip
	Quaternion m_Straight[c_legBones]; // the leg bones' mean turns in the clip
};

struct sCreature {
	sFigure m_Figure;
	float m_Width, m_Length; // the shadow, at the model's size
	cSoundVoice* m_pSounds[c_sounds];
	float m_Size, m_Boxed; // now, and when the box was made
	float m_Running;  // 0 standing to 1 running
	float m_Frame;    // of the run, a tick ago
	float m_Lean, m_Roll, m_Lift;
	float m_HurtWait;
	float m_Speed, m_Air; // m_Air: seconds off the ground
	int m_Boosting;
	Quaternion m_Turn; // from the car's
};

struct sVehicle {
	cLegoCar* m_pCar;
	int m_Kind;
	cRenderObject* m_pParts[c_parts];
	float m_Scale;
	Vector m_Offset; // of the first part, from the car's body
	sCreature m_Creature;
};

sVehicle s_Vehicles[c_vehicles];
sBrickCreationWrapper s_Sets[c_kinds];

struct sPicture {
	sFigure m_Figure;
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

// The mean turns of the clip's leg bones: legs that hang straight.
void Straighten(const sAnimLoaderEntry& p_clip, sFigure& p_figure)
{
	for (int b = 0; b < p_figure.m_pBeast->m_LegBones; b++) {
		Quaternion sum(Vector(0.0f, 0.0f, 0.0f), 0.0f), first;
		for (int f = 0; f < p_clip.m_numFrames; f++) {
			const char* frame = (const char*) p_clip.m_pData + f * p_clip.m_FrameSize; // two vectors, then the turns
			Quaternion turn = ((const Quaternion*) (frame + 2 * sizeof(Vector)))[b + FirstLeg(*p_figure.m_pBeast)];
			if (!f) {
				first = turn;
			}
			float sign = turn.V.Dot(first.V) + turn.R * first.R < 0.0f ? -1.0f : 1.0f;
			sum.V.AddScaled(turn.V, sign);
			sum.R += turn.R * sign;
		}
		sum.Normalise();
		p_figure.m_Straight[b] = sum;
	}
}

// Bones and skin. It moves nothing and touches nothing, and is drawn only by Draw. Its clips: in slot 0 standing (if it has
// one), in 1 running.
void LoadFigure(const sBeast& p_beast, sFigure& p_figure)
{
	char files[2][128];
	for (int i = 0; i < 2; i++) {
		strcpy(files[i], "game data\\animation\\");
		strcat(files[i], p_beast.m_File);
		strcat(files[i], i ? ".bsb" : ".md2");
	}
	sInitSkeleton desc(sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("BEAST"), &String24("")),
						   sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.8f, 0.1f, 0),
							   1000.0f, MatDiag(0.005f, 0.005f, 0.005f)),
						   files[0], 1),
		files[1], "");
	cSkeleton* figure = new cSkeleton(desc);
	figure->Name = String24("PlusBeast");
	p_figure.m_pBeast = &p_beast;
	p_figure.m_pSkeleton = figure;
	p_figure.m_Swing = 1.0f;
	figure->InitialiseObject();
	figure->GetControl().SetNoAutoDelete(1);
	figure->GetControl().SetPhysicsSleep(1);
	figure->GetControl().SetRenderSleep(1);
	cCollisionSystem::DisableCollisions(figure->GetCollisionObject());
	cAnimMaster* anim = figure->m_pAnimMaster;
	anim->m_Mode = 1;
	if (p_beast.m_Idle) {
		anim->InitAnimIDIntoSlot(anim->FindAnimationID((char*) p_beast.m_Idle, 1), 0);
	}
	anim->InitAnimIDIntoSlot(anim->FindAnimationID((char*) p_beast.m_Run, 1), 1);
	if (p_beast.m_LegBones) {
		Straighten(*anim->m_Tracks[1]->m_pEntry, p_figure);
		p_figure.m_Swing = 0.0f;
	}
	figure->pRenderObject->SetFading(0);
	PlusVehicle::Figures++;
}

void FreeFigure(sFigure& p_figure)
{
	p_figure.m_pSkeleton->ShutDownObject();
	delete p_figure.m_pSkeleton;
	memset((void*) &p_figure, 0, sizeof(p_figure));
	PlusVehicle::Figures--;
}

// Standing 0 to running 1.
void Play(sFigure& p_figure, float p_running, float p_pace)
{
	cAnimMaster* anim = p_figure.m_pSkeleton->m_pAnimMaster;
	if (p_figure.m_pBeast->m_Idle) {
		anim->SetManualParameters(0, 1.0f, 1.0f - p_running, 0);
		anim->SetManualParameters(1, p_pace, p_running, 0);
	}
	else {
		anim->SetManualParameters(1, p_pace, 1.0f, 0);
	}
}

// Whose skeleton it is, and the size at which it is drawn; 1: the model's own.
const sFigure* FigureOf(const cSkeleton* p_skeleton, float& p_size)
{
	p_size = 1.0f;
	int i;
	for (i = 0; PlusVehicle::Count && i < c_vehicles; i++) {
		if (s_Vehicles[i].m_pCar && s_Vehicles[i].m_Creature.m_Figure.m_pSkeleton == p_skeleton) {
			p_size = s_Vehicles[i].m_Creature.m_Size * s_Vehicles[i].m_Creature.m_Figure.m_pBeast->m_Scale;
			return &s_Vehicles[i].m_Creature.m_Figure;
		}
	}
	for (i = 0; s_Holders && i < c_kinds; i++) {
		if (s_Pictures[i].m_Figure.m_pSkeleton == p_skeleton) {
			p_size = s_Pictures[i].m_Figure.m_pBeast->m_MenuScale;
			return &s_Pictures[i].m_Figure;
		}
	}
	return 0;
}

// Its size goes with its health.
float SizeFor(const cLegoCar* p_car)
{
	return c_smallest + (1.0f - c_smallest) * Clamp(p_car->m_Health / p_car->m_maxHealth, 0.0f, 1.0f);
}

void MakeBox(cLegoCar* p_car, sCreature& p_creature)
{
	cCarShellManager* shell = p_car->m_pShellManager;
	scOBox box = *shell->m_pBoundsShell->m_Shape.m_pBoxes;
	box.m_Half = p_creature.m_Figure.m_pBeast->m_Box;
	box.m_Half *= p_creature.m_Size;
	box.m_Centre = Vector(0.0f, box.m_Half.y, 0.0f);
	shell->m_pBoundsShell->ResetBoundingBox(box);
	shell->SetShellSize();
	p_creature.m_Boxed = p_creature.m_Size;
	if (p_car->m_pRacer->m_Mode != tRacerModeOnFoot && !p_car->m_pRacer->HasLeftRace()) {
		cCollisionSystem::DisableCollisions(shell->m_pCarCollObject); // as the shell manager does for a brick
		cCollisionSystem::EnableCollisions(shell->m_pCarCollObject);
	}
}

void ResetCreature(cLegoCar* p_car, sCreature& p_creature)
{
	sFigure& figure = p_creature.m_Figure;
	p_creature.m_Size = SizeFor(p_car);
	p_creature.m_Running = p_creature.m_Frame = p_creature.m_Lean = p_creature.m_Roll = p_creature.m_Lift = 0.0f;
	p_creature.m_HurtWait = p_creature.m_Speed = p_creature.m_Air = 0.0f;
	p_creature.m_Boosting = 0;
	p_creature.m_Turn = c_level;
	figure.m_Swing = figure.m_pBeast->m_LegBones ? 0.0f : 1.0f;
	figure.m_pSkeleton->m_pAnimMaster->ResetAnimations();
	Play(figure, 0.0f, 1.0f);
	MakeBox(p_car, p_creature);
}

void Sound(sCreature& p_creature, int p_which, float p_volume)
{
	cSoundVoice* sound = p_creature.m_pSounds[p_which];
	if (!sound) {
		return;
	}
	float pitch = 1.0f + (1.0f - p_creature.m_Size) * 0.9f; // the smaller, the higher
	sound->SetVol(p_volume, p_volume);
	sound->SetPitch(p_which == StepSound ? pitch : pitch * p_creature.m_Figure.m_pBeast->m_Voice);
	sound->StartSound();
}

void LoadCreature(const sBeast& p_beast, cLegoCar* p_car, sCreature& p_creature)
{
	LoadFigure(p_beast, p_creature.m_Figure);
	cRenderObject* body = p_creature.m_Figure.m_pSkeleton->pRenderObject;
	body->SetShadowable(1, (char*) (p_beast.m_Flies ? "game data\\common\\effects\\shadow\\fly_shadow.tga" :
		"game data\\common\\effects\\shadow\\mini_shadow.tga"), 0);
	sShadowInfo* shadow = body->pModel->pShadowFaceInfo;
	shadow->SetDimensions(*body->pModel->pBoundingBox, 0.8f, 1.25f);
	shadow->SetNoOffset();
	p_creature.m_Width = shadow->Width;
	p_creature.m_Length = shadow->Length;
	gTheGameManager.AddToShieldAnimator(body, 0);
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = 0; i < c_sounds; i++) {
		if (!p_beast.m_Sounds[i]) {
			continue;
		}
		String24 name(c_soundNames[i]);
		sInitSoundEffect desc(name, sFileName(p_beast.m_Sounds[i]), p_car->GetName());
		sound->SfxAddSound(&desc, p_car, 0);
		p_creature.m_pSounds[i] = sound->SfxGetSound(p_car, &name);
		p_creature.m_pSounds[i]->SetVol(0.5f, 0.5f);
		p_creature.m_pSounds[i]->SetPitch(1.0f);
		p_creature.m_pSounds[i]->SetFlags(0x180);
		p_creature.m_pSounds[i]->StopSound();
	}
	ResetCreature(p_car, p_creature);
}

void UnloadCreature(sCreature& p_creature)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = c_sounds - 1; i >= 0; i--) {
		if (p_creature.m_pSounds[i]) {
			sound->SfxRemoveSound(p_creature.m_pSounds[i]);
		}
	}
	cRenderObject* body = p_creature.m_Figure.m_pSkeleton->pRenderObject;
	gTheGameManager.RemoveFromShieldAnimator(body);
	body->SetShadowable(0, 0, 1);
	FreeFigure(p_creature.m_Figure);
}

void UpdateCreature(cLegoCar* p_car, sCreature& p_creature, float p_time)
{
	const sBeast& beast = *p_creature.m_Figure.m_pBeast;
	cLegoRacer* racer = p_car->m_pRacer;
	const Matrix& m = *p_car->GetRotationMat();
	Vector up, ahead, vel = p_car->GetVel();
	m.Column(1, up);
	m.Column(2, ahead);

	// The size follows the health within a few ticks.
	SubFrame::Track(&p_creature.m_Size, 1);
	float goal = SizeFor(p_car);
	if (goal < p_creature.m_Size - 0.01f && p_creature.m_HurtWait <= 0.0f) {
		p_creature.m_HurtWait = 0.5f;
		Sound(p_creature, HurtSound, 0.8f);
	}
	p_creature.m_HurtWait -= p_time;
	p_creature.m_Size = Towards(p_creature.m_Size, goal, p_time * 8.0f);
	if (fabsf(p_creature.m_Size - goal) < 0.002f) {
		p_creature.m_Size = goal;
	}
	if (fabsf(p_creature.m_Size - p_creature.m_Boxed) > 0.01f || (p_creature.m_Size == goal && p_creature.m_Boxed != goal)) {
		MakeBox(p_car, p_creature);
	}

	int boosting = racer->GetRageBoost() > 0.25f && racer->m_Mode != tRacerModeOnFoot;
	if (boosting && !p_creature.m_Boosting) {
		Sound(p_creature, CallSound, 0.8f);
	}
	p_creature.m_Boosting = boosting;

	// Stand or run, the feet as fast as the ground goes by.
	p_creature.m_Air = p_car->m_WheelsOnGround > 0 ? 0.0f : p_creature.m_Air + p_time;
	int ground = p_creature.m_Air < 0.15f;
	Vector flat = vel;
	flat.AddScaled(up, -vel.Dot(up));
	float speed = flat.GetLength(), forward = vel.Dot(ahead);
	p_creature.m_Running = Clamp(p_creature.m_Running + (speed > 1.5f ? p_time * 5.0f : p_time * -3.0f), 0.0f, 1.0f);
	float pace = Clamp(speed / (beast.m_StrideSpeed * p_creature.m_Size), beast.m_Slowest, beast.m_Fastest);
	if (!ground && !beast.m_Flies) {
		pace = 0.5f;
	}
	const sAnimLoaderEntry& clip = *p_creature.m_Figure.m_pSkeleton->m_pAnimMaster->m_Tracks[1]->m_pEntry;
	Play(p_creature.m_Figure, p_creature.m_Running, forward < -1.0f && !beast.m_Flies ? -pace : pace);
	float fast = Clamp(speed / 30.0f, 0.0f, 1.0f);
	if (beast.m_LegBones) {
		p_creature.m_Figure.m_Swing = p_creature.m_Running * (1.0f + (beast.m_Swing - 1.0f) * fast);
	}
	float frame = p_creature.m_Figure.m_pSkeleton->m_pAnimMaster->m_Tracks[1]->m_Pose.m_Frame;
	int stepped = (frame >= beast.m_Step1 && frame < beast.m_Step2)
		!= (p_creature.m_Frame >= beast.m_Step1 && p_creature.m_Frame < beast.m_Step2);
	if (p_creature.m_Running > 0.5f && ground && !beast.m_Flies && stepped) {
		Sound(p_creature, StepSound, Clamp(0.2f + speed * 0.008f, 0.0f, 0.5f) * (0.4f + 0.6f * p_creature.m_Size));
		Vector at = *p_car->GetPosition();
		at.AddScaled(up, c_groundY);
		const sPhysicalSurfaceProps& surface = racer->m_Surface;
		if (surface.m_EffectScale >= 0.1f) {
			gpLegoCollisionEffects->SpawnSparks(&at, speed * 0.7f * p_creature.m_Size, surface.m_Colour, surface.m_EffectScale);
		}
	}
	p_creature.m_Frame = frame;

	// Fore and hind legs in turn, at speed.
	float bound = beast.m_Bound * fast * (ground ? 1.0f : 0.0f), stride = frame * 4.0f * g_pi / clip.m_Length;
	SubFrame::Track(&p_creature.m_Lift, 1);
	p_creature.m_Lift = Towards(p_creature.m_Lift, (0.5f - 0.5f * cosf(stride)) * bound * p_creature.m_Size, 0.7f);

	// Halfway between the road's upright and the world's, leaning into speed and turns.
	float gain = (speed - p_creature.m_Speed) / (p_time > 0.001f ? p_time : 1.0f / 30.0f);
	p_creature.m_Speed = speed;
	float lean = Clamp(forward * 0.004f, -0.08f, 0.2f) + Clamp(gain * 0.004f, -0.16f, 0.12f), roll = 0.22f;
	if (beast.m_LegBones) {
		lean = Clamp(gain * 0.003f, -0.1f, 0.08f); // on four legs it stays level
		roll = 0.12f;
	}
	p_creature.m_Lean = Towards(p_creature.m_Lean, lean, p_time * 5.0f);
	p_creature.m_Roll = Towards(p_creature.m_Roll,
		Clamp(p_car->GetMobilePhysics()->w.Dot(up) * forward * (beast.m_Flies ? 0.008f : 0.004f), beast.m_Flies ? -0.5f : -roll,
			beast.m_Flies ? 0.5f : roll), p_time * 5.0f);
	Vector base(m.m[1][0], m.m[1][1], m.m[1][2]);
	float upright = beast.m_LegBones ? 0.9f : 0.5f; // four legs: with the road
	base = base.y > 0.3f ? Mix(Vector(0.0f, 1.0f, 0.0f), base, 1.0f - upright) : Vector(0.0f, 1.0f, 0.0f);
	base.x += p_creature.m_Roll;
	base.z += p_creature.m_Lean + sinf(stride) * bound * 0.15f;
	base *= 1.0f / base.GetLength();
	SubFrame::TrackRotation(&p_creature.m_Turn.V.x);
	p_creature.m_Turn = Upright(base, Vector(0.0f, 0.0f, 1.0f));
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
	const sBeast* beast = s_Infos[p_vehicle.m_Kind].m_pBeast;
	cRenderObject* instance = car->pRenderObject;
	Matrix turn;
	turn = instance->Rot;
	// instance->Pos is where the bricks are drawn: the body plus the chassis's render offset.
	Vector drawn = car->m_RenderOffset;
	drawn *= turn;
	Vector body = instance->Pos;
	body -= drawn;
	if (!InView(car, beast ? p_vehicle.m_Creature.m_Figure.m_pSkeleton->pRenderObject : p_vehicle.m_pParts[0], body)) {
		return;
	}
	if (beast) {
		sCreature& creature = p_vehicle.m_Creature;
		cRenderObject* figure = creature.m_Figure.m_pSkeleton->pRenderObject;
		float size = creature.m_Size * beast->m_Scale;
		Vector at(0.0f, c_groundY + beast->m_Hips * size + creature.m_Lift, beast->m_Ahead * size);
		at *= turn;
		at += body;
		Quaternion rot = instance->Rot;
		rot *= creature.m_Turn;
		figure->SetOrientation(rot);
		figure->SetPosition(at);
		sShadowInfo* shadow = figure->pModel->pShadowFaceInfo;
		shadow->Width = creature.m_Width * size;
		shadow->Length = creature.m_Length * size;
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
	const sBeast* beast = s_Infos[p_kind].m_pBeast;
	if (beast) {
		cSkeleton* figure = picture.m_Figure.m_pSkeleton;
		if (p_index || !figure) {
			return 0;
		}
		if (!picture.m_Posed) {
			picture.m_Posed = 1;
			figure->PreRenderFunc(); // "drawn": the next lines work the bones out
			figure->m_pAnimMaster->UpdateObject(1.0f / 30.0f);
			figure->UpdateObject(1.0f / 30.0f);
			figure->PreRenderFunc(); // the skin; it stays as it is
		}
		p_model = figure->pRenderObject->pModel;
		p_pos = Vector(0.0f, beast->m_Hips * beast->m_MenuScale + 0.3f, beast->m_Ahead * beast->m_MenuScale);
		return 1;
	}
	if (p_index >= s_Infos[p_kind].m_numParts || !picture.m_pParts[0]) {
		return 0;
	}
	p_model = picture.m_pParts[p_index]->pModel;
	p_pos = picture.m_At[p_index];
	return 1;
}

float PlusVehicle::PictureSize(int p_kind, float& p_hips)
{
	const sBeast* beast = s_Infos[p_kind].m_pBeast;
	p_hips = beast ? beast->m_Hips * beast->m_MenuScale : 0.0f;
	return beast ? beast->m_MenuScale : 1.0f;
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
		if (info.m_pBeast) {
			LoadFigure(*info.m_pBeast, picture.m_Figure);
			picture.m_Figure.m_pSkeleton->GetControl().SetUpdateSleep(1);
			picture.m_Figure.m_pSkeleton->m_pAnimMaster->GetControl().SetUpdateSleep(1);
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
		if (picture.m_Figure.m_pSkeleton) {
			FreeFigure(picture.m_Figure);
		}
		if (picture.m_pParts[0]) {
			FreeParts(s_Infos[k], picture.m_pParts);
		}
	}
}

void PlusVehicle::Load(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle) {
		if (s_Infos[vehicle->m_Kind].m_pBeast) {
			ResetCreature(p_car, vehicle->m_Creature); // the race starts again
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
	if (info.m_pBeast) {
		LoadCreature(*info.m_pBeast, p_car, vehicle->m_Creature);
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
	if (s_Infos[vehicle->m_Kind].m_pBeast) {
		UnloadCreature(vehicle->m_Creature);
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
	if (vehicle && s_Infos[vehicle->m_Kind].m_pBeast) {
		UpdateCreature(p_car, vehicle->m_Creature, p_time);
	}
}

int PlusVehicle::IsBeast(const cLegoCar* p_car)
{
	int kind = KindOf(p_car);
	return kind >= 0 && s_Infos[kind].m_pBeast != 0;
}

void PlusVehicle::Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp)
{
	int kind = KindOf(p_car);
	const sBeast* beast = kind < 0 ? 0 : s_Infos[kind].m_pBeast;
	if (beast) {
		p_lookUp = beast->m_LookUp;
		p_eyeUp = beast->m_EyeUp;
	}
}

float PlusVehicle::SkinSize(const cSkeleton* p_skeleton)
{
	float size;
	FigureOf(p_skeleton, size);
	return size;
}

void PlusVehicle::Swing(const cSkeleton* p_skeleton, int p_bone, Quaternion& p_turn)
{
	float size;
	const sFigure* figure = FigureOf(p_skeleton, size);
	if (!figure || p_bone < FirstLeg(*figure->m_pBeast) || p_bone >= FirstLeg(*figure->m_pBeast) + figure->m_pBeast->m_LegBones || figure->m_Swing == 1.0f) {
		return;
	}
	// What the clip turns it by from its mean turn, m_Swing times.
	Quaternion swing;
	swing.SetConjugate(figure->m_Straight[p_bone - FirstLeg(*figure->m_pBeast)]);
	swing *= p_turn;
	if (swing.R < 0.0f) {
		swing.V *= -1.0f;
		swing.R = -swing.R;
	}
	swing.V *= figure->m_Swing;
	Quaternion turn = figure->m_Straight[p_bone - FirstLeg(*figure->m_pBeast)];
	turn *= swing;
	turn.Normalise();
	p_turn = turn;
}

void PlusVehicle::Wrecked(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle || !s_Infos[vehicle->m_Kind].m_pBeast) {
		return;
	}
	const sBeast& beast = *s_Infos[vehicle->m_Kind].m_pBeast;
	Sound(vehicle->m_Creature, PopSound, 0.9f);
	for (int i = 0; i < 12; i++) {
		float angle = (float) i * (2.0f * g_pi / 12.0f);
		Vector at = *p_car->GetPosition();
		at.x += cosf(angle) * 0.9f;
		at.y += (float) (i % 3) * 0.6f;
		at.z += sinf(angle) * 0.9f;
		gpLegoCollisionEffects->SpawnSparks(&at, 30.0f, cBGRA(beast.m_Puff), 0.5f);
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
