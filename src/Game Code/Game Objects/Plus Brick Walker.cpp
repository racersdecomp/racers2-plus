// PLUS: walkers built of bricks (Plus Brick Walker.h; the walkers themselves: Plus Brick Walker Layout.h).
//
// A tick (Update): how fast the stride goes, which feet are down and where (in the world), how the body leans, and from
// that the joints in the car's frame. The bricks ask for their places after it (Place), the frame's are made here.
// Only + - * / sqrtf, sinf and cosf on floats: every build must come to the same bits (netplay).

#include "Game Code/Game Objects/Plus Brick Walker.h"

#include "Engine/Core/Text Case.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Maths.h"

#include <math.h>
#include <string.h>

using namespace PlusMaths;

int PlusBrickWalker::Count = 0;

namespace
{
#include "Game Code/Game Objects/Plus Brick Walker Layout.h"

const int c_kinds = sizeof(s_Layouts) / sizeof(s_Layouts[0]);
const int c_walkers = 8;
const int c_chassisBrick = 24; // of a set: never seen, but its seat and its wheels' places are used
const float c_groundY = -0.45f; // the road, from the car's body
const float c_tick = 1.0f / 30.0f;

struct sPlace {
	Vector m_Pos;
	Quaternion m_Rot;
};

struct sStep {
	int m_Down;
	float m_At;     // the leg's part of the stride, 0 to 1: down first, then in the air
	float m_Lifted; // m_At when it was lifted
	Vector m_From;  // the world: where it stands, or where it was lifted
	Vector m_Up;    // the ground's normal there
};

struct sWalker {
	cLegoCar* m_pCar;
	const sLayout* m_pLayout;
	sPlace m_Pieces[c_pieces]; // from the joint
	sPlace m_FramePieces[c_frame];
	Quaternion m_Rest[c_joints]; // conjugates of the leg joints' turns in the pose the layout is for
	sPlace m_Joints[c_joints];   // in the car's frame, this tick
	sPlace m_FramePlaces[c_frame]; // in the world
	cRenderObject* m_pFrame[c_frame];
	cSoundVoice* m_pSounds[c_sounds];
	sStep m_Steps[c_legs];
	Vector m_Pos, m_Vel; // the car's, a tick ago
	float m_Phase, m_Lean, m_Roll, m_Crouch, m_Air, m_Time;
	int m_Still;
	float m_Rocket; // how loud its engine is
	Vector m_Hit;   // in the car's frame, from the body's middle towards the last hit
	float m_HitAge;
};

sWalker s_Walkers[c_walkers];
sBrickCreationWrapper s_Sets[c_kinds];

Quaternion Pitch(float p_angle)
{
	return Quaternion(Vector(sinf(p_angle * 0.5f), 0.0f, 0.0f), cosf(p_angle * 0.5f));
}

Quaternion Roll(float p_angle)
{
	return Quaternion(Vector(0.0f, 0.0f, sinf(p_angle * 0.5f)), cosf(p_angle * 0.5f));
}

sPlace OnJoint(const sPlace& p_joint, const sPlace& p_at)
{
	sPlace place = p_at;
	Turn(place.m_Pos, p_joint.m_Rot);
	place.m_Pos += p_joint.m_Pos;
	place.m_Rot = p_joint.m_Rot;
	place.m_Rot *= p_at.m_Rot;
	return place;
}

sPlace FromJoint(const sPiece& p_piece, cLegoUniqueBlocks* p_bricks)
{
	sPlace place;
	place.m_Rot = Roll(p_piece.m_Roll * g_pi / 180.0f);
	place.m_Rot *= Pitch(p_piece.m_Pitch * g_pi / 180.0f);
	float yaw = p_piece.m_Quarter * g_pi / 4.0f;
	place.m_Rot *= Quaternion(Vector(0.0f, sinf(yaw), 0.0f), cosf(yaw));
	// Some models have their origin in the middle, some at the top.
	Vector min, max;
	p_bricks->GetUniqueModel(p_piece.m_Brick, 0)->pBoundingBox->GetExtents(min, max);
	place.m_Pos = min;
	place.m_Pos += max;
	place.m_Pos *= -0.5f;
	Turn(place.m_Pos, place.m_Rot);
	place.m_Pos += p_piece.m_At;
	return place;
}

// The turn of a leg's part that points along p_way, the leg bending in the plane across p_side.
Quaternion Along(Vector p_way, const Vector& p_side)
{
	float length = p_way.GetLength();
	p_way *= 1.0f / (length > 0.0001f ? length : 1.0f);
	return Axes(Across(p_side, p_way, Vector(1.0f, 0.0f, 0.0f)), p_way);
}

void Rest(const sLayout& p_layout, Quaternion* p_rest)
{
	Vector x(1.0f, 0.0f, 0.0f);
	Vector shin = p_layout.m_Ankle, ankle = p_layout.m_Foot;
	shin -= p_layout.m_Knee;
	ankle -= p_layout.m_Ankle;
	for (int i = 0; i < p_layout.m_numLegs; i++) {
		Quaternion* rest = &p_rest[Leg + 4 * i];
		rest[Thigh].SetConjugate(Along(p_layout.m_Knee, x));
		rest[Shin].SetConjugate(Along(shin, x));
		rest[Ankle].SetConjugate(Along(ankle, x));
	}
}

// One leg from its hip to where the foot is wanted, both in the car's frame. The hip's turn says where ahead is: the knee
// goes that way, the ankle the other. Out of reach, the foot comes along.
void Bend(const sLayout& p_layout, const Quaternion* p_rest, const sPlace& p_hip, const sPlace& p_foot, sPlace* p_leg)
{
	Vector shin = p_layout.m_Ankle, ankle = p_layout.m_Foot;
	shin -= p_layout.m_Knee;
	ankle -= p_layout.m_Ankle;
	float a = p_layout.m_Knee.GetLength(), b = shin.GetLength(), c = ankle.GetLength();
	Vector side(1.0f, 0.0f, 0.0f);
	Turn(side, p_hip.m_Rot);

	Vector way = p_foot.m_Pos;
	way -= p_hip.m_Pos;
	float distance = way.GetLength();
	if (distance < 0.001f) {
		way = Vector(0.0f, -1.0f, 0.0f);
		distance = 0.001f;
	}
	way *= 1.0f / (way.GetLength());
	distance = Clamp(distance, (a + b + c) * 0.35f, (a + b + c) * 0.985f);
	Vector foot = p_hip.m_Pos;
	foot.AddScaled(way, distance);

	// All joints open together as the leg gets longer.
	float open = (distance / (a + b + c) - 0.35f) / 0.65f;
	float r = Towards((b > a ? b - a : a - b) * 1.25f, (a + b) * 0.99f, open);
	r = Clamp(r, c > distance ? c - distance : distance - c, a + b);
	Vector up = way;
	up *= -1.0f;
	Vector x = Across(side, way, Vector(1.0f, 0.0f, 0.0f));
	Vector ahead;
	ahead.Cross(x, up);
	float along = (c * c + distance * distance - r * r) / (2.0f * distance);
	float off = c * c - along * along;
	Vector heel = foot;
	heel.AddScaled(up, along);
	heel.AddScaled(ahead, -(off > 0.0f ? sqrtf(off) : 0.0f));

	Vector upper = heel;
	upper -= p_hip.m_Pos;
	r = upper.GetLength();
	upper *= 1.0f / r;
	Vector upperUp = upper;
	upperUp *= -1.0f;
	ahead.Cross(Across(side, upper, x), upperUp);
	along = (a * a + r * r - b * b) / (2.0f * r);
	off = a * a - along * along;
	Vector knee = p_hip.m_Pos;
	knee.AddScaled(upper, along);
	knee.AddScaled(ahead, off > 0.0f ? sqrtf(off) : 0.0f);

	p_leg[Thigh].m_Pos = p_hip.m_Pos;
	p_leg[Shin].m_Pos = knee;
	p_leg[Ankle].m_Pos = heel;
	p_leg[Foot].m_Pos = foot;
	const Vector* ends[4] = {&p_hip.m_Pos, &knee, &heel, &foot};
	for (int i = 0; i < 3; i++) {
		way = *ends[i + 1];
		way -= *ends[i];
		p_leg[i].m_Rot = Along(way, side);
		p_leg[i].m_Rot *= p_rest[i];
	}
	p_leg[Foot].m_Rot = p_foot.m_Rot;
}

// The upper part: from the hips.
void Upper(const sLayout& p_layout, sPlace* p_joints, const Quaternion& p_body, const Quaternion* p_arms)
{
	sPlace at;
	at.m_Pos = p_layout.m_Body;
	at.m_Rot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	p_joints[Body] = OnJoint(p_joints[Hips], at);
	p_joints[Body].m_Rot = p_body;
	for (int i = 0; i < 2; i++) {
		at.m_Pos = i ? p_layout.m_ArmL : p_layout.m_ArmR;
		at.m_Pos -= p_layout.m_Body;
		p_joints[ArmR + i] = OnJoint(p_joints[Body], at);
		p_joints[ArmR + i].m_Rot = p_arms[i];
	}
}

// Standing on level ground, in the car's frame.
void Stand(const sLayout& p_layout, const Quaternion* p_rest, sPlace* p_joints)
{
	Quaternion level(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	Quaternion arms[2] = {level, level};
	p_joints[Hips].m_Pos = Vector(0.0f, c_groundY + p_layout.m_FootHeight + p_layout.m_StandHeight, 0.0f);
	p_joints[Hips].m_Rot = level;
	Upper(p_layout, p_joints, level, arms);
	for (int i = 0; i < p_layout.m_numLegs; i++) {
		const sLeg& leg = p_layout.m_pLegs[i];
		sPlace hip = p_joints[Hips], foot = hip;
		hip.m_Pos += leg.m_Hip;
		foot.m_Pos = Vector(hip.m_Pos.x, c_groundY + p_layout.m_FootHeight, hip.m_Pos.z + leg.m_NeutralZ);
		Bend(p_layout, &p_rest[Leg + 4 * i], hip, foot, &p_joints[Leg + 4 * i]);
	}
}

void InWorld(const cLegoCar* p_car, sPlace& p_place)
{
	cLegoRacer* racer = p_car->m_pRacer;
	Quaternion rot = *((cLegoCar*) p_car)->GetQuaternion();
	rot *= racer->GetTilt();
	Turn(p_place.m_Pos, rot);
	p_place.m_Pos += *((cLegoCar*) p_car)->GetPosition();
	p_place.m_Pos += racer->m_PositionOffset;
	rot *= p_place.m_Rot;
	p_place.m_Rot = rot;
}

sWalker* Find(const cLegoCar* p_car)
{
	for (int i = 0; PlusBrickWalker::Count && i < c_walkers; i++) {
		if (p_car && s_Walkers[i].m_pCar == p_car) {
			return &s_Walkers[i];
		}
	}
	return 0;
}

int Offered()
{
	static int s_offered = -1;
	if (s_offered < 0) {
		s_offered = !HasCommandLineSwitch("/stretch");
	}
	return s_offered;
}

// The ground under p_pos: the terrain's surface, or, on a bridge or a ramp, the plane that the car stands on.
void Ground(const Vector& p_body, const Vector& p_up, Vector& p_pos, Vector& p_normal)
{
	Vector from = p_pos;
	from -= p_body;
	p_pos.AddScaled(p_up, c_groundY - from.Dot(p_up));
	p_normal = p_up;
	if (!gpRaceData->m_pBaseTerrain) {
		return;
	}
	Vector hit, normal;
	if (gpRaceData->m_pBaseTerrain->GetSupportPoint(p_pos, hit, normal) && normal.y > 0.3f) {
		Vector off = hit;
		off -= p_pos;
		if (fabsf(off.Dot(p_up)) < 0.8f) {
			p_pos = hit;
			p_normal = normal;
		}
	}
}

void Sound(sWalker& p_walker, int p_which, float p_volume)
{
	cSoundVoice* sound = p_walker.m_pSounds[p_which];
	sound->SetVol(p_volume, p_volume);
	sound->StartSound();
}

void SetDown(sWalker& p_walker, int p_leg, const Vector& p_pos, const Vector& p_normal, float p_speed)
{
	sStep& step = p_walker.m_Steps[p_leg];
	step.m_Down = 1;
	step.m_From = p_pos;
	step.m_Up = p_normal;
	Sound(p_walker, p_leg & 1, Clamp(0.35f + p_speed * 0.009f, 0.0f, 0.6f));
	const sPhysicalSurfaceProps& surface = p_walker.m_pCar->m_pRacer->m_Surface;
	if (surface.m_EffectScale >= 0.1f) {
		gpLegoCollisionEffects->SpawnSparks(&step.m_From, p_speed * 0.7f, surface.m_Colour, surface.m_EffectScale);
	}
}

void Reset(sWalker& p_walker)
{
	cLegoCar* car = p_walker.m_pCar;
	const sLayout& layout = *p_walker.m_pLayout;
	Stand(layout, p_walker.m_Rest, p_walker.m_Joints);
	p_walker.m_Pos = *car->GetPosition();
	p_walker.m_Vel = Vector(0.0f, 0.0f, 0.0f);
	p_walker.m_Phase = p_walker.m_Lean = p_walker.m_Roll = p_walker.m_Crouch = p_walker.m_Air = 0.0f;
	p_walker.m_Time = 0.0f;
	p_walker.m_Still = 1;
	p_walker.m_Rocket = 0.0f;
	p_walker.m_HitAge = 10.0f;
	p_walker.m_Hit = Vector(0.0f, 0.0f, 0.0f);
	Matrix* m = car->GetRotationMat();
	Vector up;
	m->Column(1, up);
	for (int i = 0; i < layout.m_numLegs; i++) {
		sStep& step = p_walker.m_Steps[i];
		step.m_Down = 1;
		step.m_At = layout.m_pLegs[i].m_Phase;
		step.m_Lifted = 0.0f;
		step.m_From = p_walker.m_Joints[Leg + 4 * i + Foot].m_Pos;
		step.m_From.y = c_groundY;
		step.m_From *= *m;
		step.m_From += p_walker.m_Pos;
		step.m_Up = up;
	}
}

// The shuttle and the plane: over the road at their height, nose up as it gains speed, over to the side in turns.
void Hover(sWalker& p_walker, float p_time, float p_forward, float p_gain, float p_turn)
{
	const sLayout& layout = *p_walker.m_pLayout;
	Quaternion level(Vector(0.0f, 0.0f, 0.0f), 1.0f), arms[2] = {level, level};
	p_walker.m_Lean = Towards(p_walker.m_Lean, Clamp(p_gain * 0.006f, -0.1f, 0.14f), p_time * 4.0f);
	p_walker.m_Roll = Towards(p_walker.m_Roll, Clamp(p_turn * p_forward * 0.006f, -0.35f, 0.35f), p_time * 4.0f);
	sPlace& hips = p_walker.m_Joints[Hips];
	hips.m_Pos = Vector(0.0f, c_groundY + layout.m_FootHeight + layout.m_StandHeight + sinf(p_walker.m_Time * 2.5f) * 0.05f, 0.0f);
	hips.m_Rot = Roll(-p_walker.m_Roll);
	hips.m_Rot *= Pitch(-p_walker.m_Lean);
	if (layout.m_Props > 0.0f) {
		p_walker.m_Phase += p_time * layout.m_Props * Clamp(0.35f + p_forward * 0.02f, 0.2f, 1.0f);
		if (p_walker.m_Phase >= 1.0f) {
			p_walker.m_Phase -= 1.0f;
		}
		arms[0] = hips.m_Rot;
		arms[0] *= Roll(2.0f * g_pi * p_walker.m_Phase);
		arms[1] = hips.m_Rot;
		arms[1] *= Roll(-2.0f * g_pi * p_walker.m_Phase);
	}
	Upper(layout, p_walker.m_Joints, hips.m_Rot, arms);
}

void Pose(sWalker& p_walker, float p_time)
{
	cLegoCar* car = p_walker.m_pCar;
	const sLayout& layout = *p_walker.m_pLayout;
	const Matrix& m = *car->GetRotationMat();
	Vector body = *car->GetPosition(), vel = car->GetVel(), up, ahead;
	m.Column(1, up);
	m.Column(2, ahead);

	Vector moved = body;
	moved -= p_walker.m_Pos;
	if (moved.GetLengthSquared() > 25.0f) {
		Reset(p_walker); // put somewhere else
		vel = Vector(0.0f, 0.0f, 0.0f);
	}
	p_walker.m_Pos = body;
	p_walker.m_Time = p_walker.m_Time + p_time;
	if (p_walker.m_Time > 1000.0f) {
		p_walker.m_Time = 0.0f;
	}
	p_walker.m_HitAge += p_time;

	int ground = car->m_WheelsOnGround > 0;
	Vector flat = vel;
	flat.AddScaled(up, -vel.Dot(up));
	float speed = flat.GetLength();
	float forward = vel.Dot(ahead);
	float gain = (forward - p_walker.m_Vel.Dot(ahead)) / (p_time > 0.001f ? p_time : c_tick);
	float fell = -p_walker.m_Vel.Dot(up);
	p_walker.m_Vel = vel;
	if (!layout.m_numLegs) {
		Hover(p_walker, p_time, forward, gain, car->GetMobilePhysics()->w.Dot(up));
		return;
	}

	// The stride: a foot is down for the part `down` of it, while at most m_Reach of ground passes; so it need not slide.
	float down = speed < 4.0f ? 0.62f - speed * 0.005f : speed < 12.0f ? 0.6f - (speed - 4.0f) * 0.03125f :
		speed < 30.0f ? 0.35f - (speed - 12.0f) * 0.0072f : 0.22f - (speed - 30.0f) * 0.002f;
	if (down < 0.16f) {
		down = 0.16f;
	}
	float rate = speed * down / layout.m_Reach;
	if (rate < 0.9f) {
		rate = 0.9f;
	}
	if (rate > 5.0f) {
		rate = 5.0f;
	}
	float run = Clamp((speed - 4.0f) / 16.0f, 0.0f, 1.0f);

	// In the air the legs hang; coming down the knees give.
	if (ground && p_walker.m_Air > 0.6f) {
		p_walker.m_Crouch = Clamp(fell * 0.035f, 0.0f, 0.6f);
	}
	p_walker.m_Air = ground ? Towards(p_walker.m_Air, 0.0f, 0.45f) : Clamp(p_walker.m_Air + p_time * 6.0f, 0.0f, 1.0f);
	p_walker.m_Crouch = Towards(p_walker.m_Crouch, 0.0f, p_time * 6.0f);
	float air = p_walker.m_Air;

	// Standing: until every foot is under its hip it steps on the spot.
	Vector feet[c_legs], normals[c_legs]; // where each would stand now
	int home = 1;
	int i;
	for (i = 0; i < layout.m_numLegs; i++) {
		const sLeg& leg = layout.m_pLegs[i];
		feet[i] = Vector(leg.m_Hip.x, c_groundY, leg.m_Hip.z + leg.m_NeutralZ);
		feet[i] *= m;
		feet[i] += body;
		Ground(body, up, feet[i], normals[i]);
		if (!p_walker.m_Steps[i].m_Down || feet[i].DistanceSquared(p_walker.m_Steps[i].m_From) > 0.09f) {
			home = 0;
		}
	}
	int still = speed < 0.7f && ground && home;
	if (p_walker.m_Still && !still && speed >= 0.7f) {
		Sound(p_walker, 3, 0.6f);
	}
	p_walker.m_Still = still;
	if (!still) {
		p_walker.m_Phase += p_time * rate * (ground ? 1.0f : 0.35f);
		if (p_walker.m_Phase >= 1.0f) {
			p_walker.m_Phase -= 1.0f;
		}
	}

	// The body: halfway between the road's upright and the world's, leaning into speed and turns.
	Vector base(m.m[1][0], m.m[1][1], m.m[1][2]);
	base = base.y > 0.3f ? Mix(Vector(0.0f, 1.0f, 0.0f), base, 0.5f) : Vector(0.0f, 1.0f, 0.0f);
	base *= 1.0f / base.GetLength();
	float lean = Clamp(forward * 0.004f, -0.08f, 0.2f) + Clamp(gain * 0.004f, -0.16f, 0.12f);
	float roll = Clamp(car->GetMobilePhysics()->w.Dot(up) * forward * 0.004f, -0.2f, 0.2f);
	p_walker.m_Lean = Towards(p_walker.m_Lean, lean, p_time * 5.0f);
	p_walker.m_Roll = Towards(p_walker.m_Roll, roll, p_time * 5.0f);
	float turn = 2.0f * g_pi * p_walker.m_Phase;
	float stride = still ? 0.0f : 1.0f - air;
	float bob = -cosf(layout.m_BobsPerStride * (turn - g_pi * down)) * (0.05f + 0.08f * run) * stride;
	float sway = layout.m_numLegs == 2 ? -cosf(turn - g_pi * down) * 0.09f * (1.0f - run) * stride : 0.0f;
	float idle = sinf(p_walker.m_Time * 2.0f) * 0.012f;

	Vector z(0.0f, 0.0f, 1.0f), tilted = base;
	tilted.x += p_walker.m_Roll * 0.4f;
	tilted.z += p_walker.m_Lean * 0.3f;
	tilted *= 1.0f / tilted.GetLength();
	sPlace* joints = p_walker.m_Joints;
	joints[Hips].m_Rot = Upright(tilted, z);
	joints[Hips].m_Pos = Vector(sway, c_groundY, 0.0f);
	joints[Hips].m_Pos.AddScaled(tilted,
		layout.m_FootHeight + layout.m_StandHeight * (1.0f - 0.06f * run) + bob - p_walker.m_Crouch);
	tilted = base;
	tilted.x += p_walker.m_Roll - sway * 0.25f;
	tilted.z += p_walker.m_Lean + p_walker.m_Crouch * 0.25f + idle;
	tilted *= 1.0f / tilted.GetLength();
	Quaternion upper = Upright(tilted, z), arms[2];
	for (i = 0; i < 2; i++) {
		// The arms keep half of the lean out of the guns, and swing against the legs.
		float swing = sinf(turn) * (0.05f + 0.07f * run) * stride;
		arms[i] = upper;
		arms[i] *= Pitch(-p_walker.m_Lean * 0.5f + (i ? -swing : swing) + idle);
	}
	Upper(layout, joints, upper, arms);

	for (i = 0; i < layout.m_numLegs; i++) {
		const sLeg& leg = layout.m_pLegs[i];
		sStep& step = p_walker.m_Steps[i];
		float at = p_walker.m_Phase + leg.m_Phase;
		if (at >= 1.0f) {
			at -= 1.0f;
		}
		int over = at < step.m_At; // a new stride
		step.m_At = at;
		Vector ahead2 = flat; // where it comes down: half of the ground it will stand on ahead of its place under the hip
		ahead2 *= (1.0f - at + down * 0.5f) / rate;
		if (!ground) {
			step.m_Down = 0;
			step.m_From = joints[Leg + 4 * i + Foot].m_Pos;
			step.m_From *= m;
			step.m_From += body;
			step.m_From.AddScaled(up, -layout.m_FootHeight);
			step.m_Lifted = at < 0.98f ? at : 0.98f;
		}
		else if (step.m_Down) {
			if (!still && at >= down) {
				step.m_Down = 0;
				step.m_Lifted = at < 0.98f ? at : 0.98f;
				if (speed < 14.0f) {
					Sound(p_walker, 2, 0.35f);
				}
			}
		}
		else if (over || (at < down && step.m_Lifted <= at)) {
			ahead2 = flat;
			ahead2 *= (down * 0.5f - (at < down ? at : down)) / rate;
			ahead2 += feet[i];
			Vector normal;
			Ground(body, up, ahead2, normal);
			SetDown(p_walker, i, ahead2, normal, speed);
		}

		Vector pos = step.m_From, normal = step.m_Up;
		float lift = 0.0f, toes = 0.0f;
		if (!step.m_Down) {
			float s = Clamp((at - step.m_Lifted) / (1.0f - step.m_Lifted), 0.0f, 1.0f);
			float smooth = s * s * (3.0f - 2.0f * s);
			Vector to = feet[i], toNormal;
			to += ahead2;
			Ground(body, up, to, toNormal);
			pos = Mix(step.m_From, to, smooth);
			normal = Mix(step.m_Up, toNormal, smooth);
			lift = 4.0f * s * (1.0f - s) * (0.45f + 0.4f * run);
			toes = 4.0f * s * (1.0f - s) * (1.0f - s) * (0.5f + 0.5f * run) - 0.35f * s * s * (1.0f - s) * 4.0f;
		}
		// Into the car's frame.
		pos -= body;
		pos.TransposedMatMul(m);
		normal.TransposedMatMul(m);
		sPlace hip, foot;
		hip.m_Pos = leg.m_Hip;
		hip.m_Rot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
		hip = OnJoint(joints[Hips], hip);
		if (air > 0.0f) {
			Vector hang(hip.m_Pos.x, c_groundY - 0.1f, hip.m_Pos.z + leg.m_NeutralZ + (i & 1 ? -0.45f : 0.45f));
			pos = Mix(pos, hang, air);
			normal = Mix(normal, Vector(0.0f, 1.0f, 0.0f), air);
			lift *= 1.0f - air;
			toes = Towards(toes, 0.35f, air);
		}
		normal.z += toes;
		normal *= 1.0f / normal.GetLength();
		foot.m_Rot = Upright(normal, z);
		foot.m_Pos = pos;
		foot.m_Pos.y += lift;
		foot.m_Pos.AddScaled(normal, layout.m_FootHeight);
		Bend(layout, &p_walker.m_Rest[Leg + 4 * i], hip, foot, &joints[Leg + 4 * i]);
	}
}

const char* const c_soundNames[c_sounds] = {"MechStep", "MechStep2", "MechLift", "MechStart"};
const char* const c_rocketNames[c_sounds] = {"Rocket", "RocketStart", "", ""};
} // namespace

int PlusBrickWalker::Kinds()
{
	return Offered() ? c_kinds : 0;
}

const char* PlusBrickWalker::Title(int p_kind)
{
	return s_Layouts[p_kind].m_Title;
}

const char* PlusBrickWalker::Name(int p_kind)
{
	return s_Layouts[p_kind].m_Name;
}

sBrickCreationWrapper* PlusBrickWalker::Set(int p_kind)
{
	const sLayout& layout = s_Layouts[p_kind];
	sBrickCreationWrapper* set = &s_Sets[p_kind];
	if (set->ActiveBricks) {
		return set;
	}
	memset((void*) set, 0, sizeof(*set));
	set->ActiveBricks = layout.m_numPieces + 1;
	set->VersionNumber = 0x13;
	set->ChassisIndex = layout.m_Chassis;
	set->CarMinBound = Vector(-1.6f, 0.0f, layout.m_CamLength * -0.5f);
	set->CarMaxBound = Vector(1.6f, 4.0f, layout.m_CamLength * 0.5f);
	for (int i = 0; i < layout.m_numPieces; i++) {
		set->BrickData[i].UniqueID = layout.m_pPieces[i].m_Brick;
		set->BrickData[i].Position = Vector(0.0f, 1.0f, 0.0f); // Load works it out
	}
	set->BrickData[layout.m_numPieces].UniqueID = c_chassisBrick;
	return set;
}

int PlusBrickWalker::KindOf(const sBrickCreationWrapper& p_set)
{
	for (int k = 0; k < c_kinds; k++) {
		const sLayout& layout = s_Layouts[k];
		if (p_set.ActiveBricks != layout.m_numPieces + 1 || p_set.ChassisIndex != layout.m_Chassis
			|| p_set.BrickData[layout.m_numPieces].UniqueID != c_chassisBrick) {
			continue;
		}
		int same = 0;
		while (same < layout.m_numPieces && p_set.BrickData[same].UniqueID == layout.m_pPieces[same].m_Brick
			&& p_set.BrickData[same].UniqueRotation == 0) {
			same++;
		}
		if (same == layout.m_numPieces) {
			return k;
		}
	}
	return -1;
}

void PlusBrickWalker::MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all)
{
	for (int k = 0; k < c_kinds; k++) {
		int wanted = p_all && Offered();
		for (int i = 0; i < p_numSets && !wanted; i++) {
			wanted = KindOf(*p_sets[i]) == k;
		}
		const sLayout& layout = s_Layouts[k];
		for (int j = 0; wanted && j < layout.m_numPieces + layout.m_numFrame; j++) {
			int brick = j < layout.m_numPieces ? layout.m_pPieces[j].m_Brick : layout.m_pFrame[j - layout.m_numPieces].m_Brick;
			if (brick < p_count) {
				p_mask[brick] |= 1;
			}
		}
		if (wanted && c_chassisBrick < p_count) {
			p_mask[c_chassisBrick] |= 1;
		}
	}
}

int PlusBrickWalker::Standing(int p_kind, int p_index, cLegoUniqueBlocks* p_bricks, int& p_brick, Vector& p_pos,
	Quaternion& p_rot)
{
	const sLayout& layout = s_Layouts[p_kind];
	if (p_index >= layout.m_numPieces + layout.m_numFrame) {
		return 0;
	}
	const sPiece& piece = p_index < layout.m_numPieces ? layout.m_pPieces[p_index] : layout.m_pFrame[p_index - layout.m_numPieces];
	Quaternion rest[c_joints];
	sPlace joints[c_joints];
	Rest(layout, rest);
	Stand(layout, rest, joints);
	sPlace place = OnJoint(joints[piece.m_Joint], FromJoint(piece, p_bricks));
	p_brick = piece.m_Brick;
	p_pos = place.m_Pos;
	p_pos.y -= c_groundY;
	p_rot = place.m_Rot;
	return 1;
}

void PlusBrickWalker::Load(cLegoCar* p_car)
{
	sWalker* walker = Find(p_car);
	if (walker) {
		Reset(*walker); // the race starts again
		return;
	}
	int kind = KindOf(*p_car->m_pBricks);
	for (int i = 0; kind >= 0 && i < c_walkers && !walker; i++) {
		if (!s_Walkers[i].m_pCar) {
			walker = &s_Walkers[i];
		}
	}
	if (!walker) {
		return;
	}
	const sLayout& layout = s_Layouts[kind];
	cLegoUniqueBlocks* bricks = gTheGameManager.pUniqueBlocksManager;
	walker->m_pCar = p_car;
	walker->m_pLayout = &layout;
	Count++;
	Rest(layout, walker->m_Rest);
	int j;
	for (j = 0; j < layout.m_numPieces; j++) {
		walker->m_Pieces[j] = FromJoint(layout.m_pPieces[j], bricks);
	}
	Vector origin(0.0f, 0.0f, 0.0f);
	Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	for (j = 0; j < layout.m_numFrame; j++) {
		walker->m_FramePieces[j] = FromJoint(layout.m_pFrame[j], bricks);
		walker->m_pFrame[j] = new cRenderObject(p_car, sFileName(""), &origin, &identity, 0);
		walker->m_pFrame[j]->pModel = bricks->GetUniqueModel(layout.m_pFrame[j].m_Brick, 0);
	}
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (j = 0; j < c_sounds && layout.m_Sounds[j]; j++) {
		int loop = !layout.m_numLegs && j == 0;
		String24 name(layout.m_numLegs ? c_soundNames[j] : c_rocketNames[j]);
		sInitSoundEffect desc(name, sFileName(layout.m_Sounds[j]), p_car->GetName());
		sound->SfxAddSound(&desc, p_car, 0);
		walker->m_pSounds[j] = sound->SfxGetSound(p_car, &name);
		walker->m_pSounds[j]->SetVol(0.5f, 0.5f);
		walker->m_pSounds[j]->SetPitch(1.0f);
		walker->m_pSounds[j]->SetFlags(loop ? 0x5c0 : 0x180);
		walker->m_pSounds[j]->StopSound();
	}
	Reset(*walker);
	for (j = 0; j < layout.m_numFrame; j++) {
		walker->m_FramePlaces[j] = OnJoint(walker->m_Joints[layout.m_pFrame[j].m_Joint], walker->m_FramePieces[j]);
		InWorld(p_car, walker->m_FramePlaces[j]);
	}
	// The set's own places are where the collision box looks for the bricks.
	for (j = 0; j < layout.m_numPieces; j++) {
		p_car->m_pBricks->BrickData[j].Position =
			OnJoint(walker->m_Joints[layout.m_pPieces[j].m_Joint], walker->m_Pieces[j]).m_Pos;
	}
}

void PlusBrickWalker::Unload(cLegoCar* p_car)
{
	sWalker* walker = Find(p_car);
	if (!walker) {
		return;
	}
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	int i;
	for (i = c_sounds - 1; i >= 0; i--) {
		if (walker->m_pSounds[i]) {
			sound->SfxRemoveSound(walker->m_pSounds[i]);
		}
	}
	for (i = 0; i < walker->m_pLayout->m_numFrame; i++) {
		walker->m_pFrame[i]->pModel = 0; // the brick list's
		delete walker->m_pFrame[i];
	}
	memset((void*) walker, 0, sizeof(*walker));
	Count--;
}

int PlusBrickWalker::Is(const cLegoCar* p_car)
{
	return Count && Find(p_car) != 0;
}

void PlusBrickWalker::Update(cLegoCar* p_car, float p_time)
{
	sWalker* walker = Find(p_car);
	if (!walker) {
		return;
	}
	Pose(*walker, p_time);
	for (int i = 0; i < walker->m_pLayout->m_numFrame; i++) {
		sPlace& place = walker->m_FramePlaces[i];
		SubFrame::Track(&place.m_Pos.x, 3, 5.0f);
		SubFrame::TrackRotation(&place.m_Rot.V.x);
		place = OnJoint(walker->m_Joints[walker->m_pLayout->m_pFrame[i].m_Joint], walker->m_FramePieces[i]);
		InWorld(p_car, place);
	}
}

// In place of the engine's sounds; from cLegoCar::ProcessSounds, so silent when a car would be.
void PlusBrickWalker::EngineSounds(cLegoCar* p_car, float p_speed)
{
	sWalker* walker = Find(p_car);
	if (!walker || walker->m_pLayout->m_numLegs) {
		return; // its steps are its own
	}
	float speed = p_speed < 0.0f ? -p_speed : p_speed;
	if (walker->m_Still && speed > 6.0f) {
		walker->m_Still = 0;
		if (walker->m_pSounds[1]) {
			Sound(*walker, 1, 0.5f);
		}
	}
	else if (speed < 0.5f) {
		walker->m_Still = 1;
	}
	walker->m_Rocket = Towards(walker->m_Rocket, Clamp(0.15f + speed * 0.006f, 0.0f, 0.5f), 0.1f);
	walker->m_pSounds[0]->SetPitch(0.7f + Clamp(speed * 0.006f, 0.0f, 0.5f));
	Sound(*walker, 0, walker->m_Rocket * walker->m_pLayout->m_Loudness);
}

void PlusBrickWalker::StopSounds(cLegoCar* p_car)
{
	sWalker* walker = Find(p_car);
	if (walker && !walker->m_pLayout->m_numLegs) {
		walker->m_pSounds[0]->StopSound();
		walker->m_Rocket = 0.0f;
	}
}

void PlusBrickWalker::Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp)
{
	sWalker* walker = Find(p_car);
	if (walker) {
		p_lookUp = walker->m_pLayout->m_LookUp;
		p_eyeUp = walker->m_pLayout->m_EyeUp;
	}
}

int PlusBrickWalker::Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot)
{
	cLegoCar* car = p_brick->m_pManager->m_pCar;
	sWalker* walker = Find(car);
	int index = (int) (p_brick->m_pInitPosition - car->m_pBricks->BrickData);
	if (!walker || index < 0 || index >= walker->m_pLayout->m_numPieces) {
		return 0;
	}
	sPlace place = OnJoint(walker->m_Joints[walker->m_pLayout->m_pPieces[index].m_Joint], walker->m_Pieces[index]);
	InWorld(car, place);
	p_pos = place.m_Pos;
	p_rot = place.m_Rot;
	return 1;
}

int PlusBrickWalker::Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn)
{
	for (int i = 0; Count && i < c_walkers; i++) {
		const sWalker& walker = s_Walkers[i];
		if (walker.m_pCar && walker.m_pCar->m_pRacer == p_racer) {
			p_pos = walker.m_pLayout->m_Seat;
			Turn(p_pos, walker.m_Joints[Body].m_Rot);
			p_pos += walker.m_Joints[Body].m_Pos;
			p_turn = walker.m_Joints[Body].m_Rot;
			return 1;
		}
	}
	return 0;
}

void PlusBrickWalker::HitFrom(cLegoCar* p_car, const Vector& p_direction)
{
	sWalker* walker = Find(p_car);
	if (walker) {
		walker->m_Hit = p_direction;
		walker->m_Hit.TransposedMatMul(*p_car->GetRotationMat());
		walker->m_HitAge = 0.0f;
	}
}

void PlusBrickWalker::HitAt(const Vector& p_pos)
{
	for (int i = 0; Count && i < c_walkers; i++) {
		sWalker& walker = s_Walkers[i];
		if (!walker.m_pCar) {
			continue;
		}
		Vector from = p_pos;
		from -= *walker.m_pCar->GetPosition();
		if (from.GetLengthSquared() < 400.0f) {
			HitFrom(walker.m_pCar, from);
		}
	}
}

int PlusBrickWalker::NextOff(const cLegoCar* p_car)
{
	sWalker* walker = Find(p_car);
	if (!walker) {
		return -1;
	}
	const sLayout& layout = *walker->m_pLayout;
	cLegoCarBrick** bricks = p_car->m_pBrickManager->m_ppBricks;
	Vector hit = walker->m_Hit;
	float length = hit.GetLength();
	int known = walker->m_HitAge < 1.0f && length > 0.01f;
	hit.y -= 1.5f;
	hit *= known ? 1.0f / hit.GetLength() : 0.0f;
	int best = -1;
	float most = 0.0f;
	for (int i = 0; i < layout.m_numPieces; i++) {
		const sPiece& piece = layout.m_pPieces[i];
		if (!(bricks[i]->m_State & 1)) {
			continue;
		}
		int held = 0;
		for (int k = 0; k < layout.m_numPieces && !held; k++) {
			held = layout.m_pPieces[k].m_Limb == piece.m_Limb && layout.m_pPieces[k].m_Tier > piece.m_Tier
				&& (bricks[k]->m_State & 1);
		}
		if (held) {
			continue;
		}
		Vector at = OnJoint(walker->m_Joints[piece.m_Joint], walker->m_Pieces[i]).m_Pos;
		at.y -= 1.5f;
		float score = at.Dot(hit) - 0.02f * (float) i;
		if (best < 0 || score > most) {
			best = i;
			most = score;
		}
	}
	return best;
}

int PlusBrickWalker::NextOn(const cLegoCar* p_car)
{
	sWalker* walker = Find(p_car);
	if (!walker) {
		return -1;
	}
	const sLayout& layout = *walker->m_pLayout;
	cLegoCarBrick** bricks = p_car->m_pBrickManager->m_ppBricks;
	for (int i = layout.m_numPieces - 1; i >= 0; i--) {
		if (!(bricks[i]->m_State & 4)) {
			continue;
		}
		int wants = 0;
		for (int k = 0; k < layout.m_numPieces && !wants; k++) {
			wants = layout.m_pPieces[k].m_Limb == layout.m_pPieces[i].m_Limb
				&& layout.m_pPieces[k].m_Tier < layout.m_pPieces[i].m_Tier && (bricks[k]->m_State & 4);
		}
		if (!wants) {
			return i;
		}
	}
	return -1;
}

int PlusBrickWalker::Draw(cObject* p_object)
{
	for (int w = 0; w < c_walkers; w++) {
		sWalker& walker = s_Walkers[w];
		cLegoCar* car = walker.m_pCar;
		if (!car) {
			continue;
		}
		if (p_object != (cObject*) car) {
			for (int i = 0; i < 4; i++) {
				if (p_object == (cObject*) car->m_Wheels[i]) {
					return 1;
				}
			}
			continue;
		}
		if (car->IsVisible() != 1) {
			return 0;
		}
		cRenderObject* body = car->pRenderObject;
		const sLayout& layout = *walker.m_pLayout;
		sShadowInfo* shadow = body->pModel->pShadowFaceInfo;
		float width = shadow->Width, length = shadow->Length;
		if (layout.m_ShadowWidth > 0.0f) {
			shadow->Width = layout.m_ShadowWidth;
			shadow->Length = layout.m_ShadowLength;
		}
		body->RenderShadow(); // the car's own
		shadow->Width = width; // the model is the brick list's
		shadow->Length = length;
		for (int j = 0; j < walker.m_pLayout->m_numFrame; j++) {
			cRenderObject* piece = walker.m_pFrame[j];
			piece->SetPosition(walker.m_FramePlaces[j].m_Pos);
			piece->SetOrientation(walker.m_FramePlaces[j].m_Rot);
			// The shield, the tornado and stealth act on the car's own instance: the frame follows it.
			piece->MaterialIndex = body->MaterialIndex;
			piece->TextureBlend = body->TextureBlend;
			piece->RenderProperties = body->RenderProperties;
			piece->OverrideType = body->OverrideType;
			piece->Dist = body->Dist;
			piece->SetFade(car->m_FadeValue > 0.0f ? car->m_FadeValue : 0.0f);
			if (car->m_FadeValue < 1.0f) {
				piece->Render();
			}
		}
		return 1;
	}
	return 0;
}
