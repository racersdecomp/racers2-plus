// PLUS: vehicles cut out of the game's own models (Plus Chop.h; where and how: Plus Chop Table.h).
//
// Loading: the model's triangles are sorted into parts (what hangs together, on one bone), parts are divided at planes, and
// what belongs to one chunk becomes a model of its own, both sides of every face drawn, as a brick is hollow. A chunk lies in
// the frame of its bone, around its own middle.
// A tick: the clip's turns make the joints, in the car's frame; the bricks ask for their places after it, the frame's are
// made here.
// The boulder: a chip is a face or two of the model, thickened towards its middle; under the chips is a smaller copy of it.
// It is one joint, which rolls as its way over the ground turns it.
// Only + - * / sqrtf, sinf and cosf on floats: every build must come to the same bits (netplay).

#include "Game Code/Game Objects/Plus Chop.h"

#include "Engine/Animation/Anim Master.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Primitive Buffer.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Game Objects/Plus Maths.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

using namespace PlusMaths;

int PlusChop::Count = 0;

namespace
{
using namespace PlusChop;

const int c_vehicles = 8;
const int c_loose = 35;  // what a saved car can hold besides its chassis
const int c_joints = 32;
const int c_chunks = c_loose + c_joints;
const int c_feet = 4;
const int c_rotors = 3;
const int c_groups = 128;
const int c_ruled = 30;  // loose chunks of a machine
const int c_soles = 4;   // points under a foot
const int c_rays = 5;
const int c_corners = 32; // of a boulder
const int c_faces = 48;
const int c_chassisBrick = 24; // of a set: never seen, but its wheels' places are used
const float c_groundY = -0.45f; // the road, from the car's body
const float c_framesPerSecond = 15.0f; // of the clips
const float c_hips = 0.57f; // a minifig's, over the soles
const float c_weld = 0.008f; // corners of one bone closer than this are one

struct sCut {
	short m_Part, m_Axis;
	float m_At;
};

struct sLoose {
	short m_Part;
	char m_Limb, m_Tier;
};

struct sJoin {
	short m_Part, m_To;
};

struct sWheel {
	short m_Tyre, m_Hub;
};

enum eSound { StepSound, LiftSound, c_sounds };

struct sGiant {
	const char* m_Name; // /playas
	const char* m_Title;
	const char* m_Model;
	const char* m_Bones; // 0: it has no skin, and wheels that turn
	const char* m_Clip;
	float m_Scale, m_MenuScale;
	int m_Turned;       // the model faces backwards
	const sCut* m_pCuts;
	int m_numCuts;
	const sLoose* m_pLoose;
	int m_numLoose;
	const short* m_pFrame;
	int m_numFrame;
	const short* m_pGone;
	int m_numGone;
	const sJoin* m_pJoins;
	int m_numJoins;
	const sWheel* m_pWheels; // joints 1, 2 (they steer) and 3
	int m_numWheels;
	unsigned int m_Legs, m_Feet; // a bit per joint
	float m_StrideSpeed; // how fast it goes at full size when the clip is played at its own pace
	float m_Slowest, m_Fastest; // the clip's pace
	float m_Swing;      // at speed the legs swing this many times as far as in the clip
	float m_Ahead;      // the model's origin ahead of the car's middle
	int m_SeatJoint;
	Vector m_Seat;      // in the model
	float m_Top;        // over the road at full size; 0: it never shrinks
	float m_CamLength;  // of a car for which the camera would stand right
	float m_LookUp, m_EyeUp;
	float m_Side;       // how far out the rays go up on both sides
	float m_ShadowWidth, m_ShadowLength;
	const char* m_Sounds[c_sounds]; // 0: none. Of a boulder: rolling (a loop) and knocking
	const short* m_pChips; // of a boulder: the chip of each face; 0: it is none
	float m_Core;       // the size of what is under the chips
	const struct sMachine* m_pMachine; // 0: cut as the lists above say, or by rule if there are none
	int m_Hops;         // it leaves the ground as its clip does
	int m_SeatTurned;   // the model faces backwards in its file, but not in its clip
};

struct sRotor {
	const char* m_Model; // 0: it is part of the vehicle's: what is ahead of m_At on the side of its hub
	Vector m_At;        // where its model is in the vehicle's
	Vector m_Hub;       // what it turns about, in its own model
	int m_Axis;         // that it turns about: 0 x, 1 y, 2 z, of the car
};

// A stiff model of a size that a car could be: cut by rule (CutByRule), its wheels found by their shape.
struct sMachine {
	const char* m_Name;
	const char* m_Title;
	const char* m_Model;
	int m_Front;        // where its front is in the model: 0 +z, 1 -z, 2 +x, 3 -x
	float m_Scale;
	int m_numWheels;    // 0: it hovers
	float m_Hover;      // how high
	float m_Wide, m_Long; // on the road
	Vector m_Seat;      // from the middle of the model turned to the front, at the model's size
	int m_Engine;       // cLegoCar::eEngineSound
	const sRotor* m_pRotors;
	int m_numRotors;
	const short* m_pGone;
	int m_numGone;
};

#include "Game Code/Game Objects/Plus Chop Table.h"

const int c_giants = sizeof(s_Giants) / sizeof(s_Giants[0]);
const int c_machines = sizeof(s_Machines) / sizeof(s_Machines[0]);
const int c_kinds = c_giants + c_machines; // to choose; after them come the hidden planes, which are not
const int c_planes = sizeof(s_Planes) / sizeof(s_Planes[0]);
const int c_sources = c_kinds + c_planes;
const char* const c_soundNames[c_sounds] = {"ChopStep", "ChopLift"};
const char* const c_rockNames[c_sounds] = {"RockRoll", "RockKnock"};
const float c_sizes[] = {1.0f, 0.85f, 0.72f, 0.6f, 0.5f, 0.42f, 0.34f, 0.27f};
const int c_numSizes = sizeof(c_sizes) / sizeof(c_sizes[0]);
const Quaternion c_level(Vector(0.0f, 0.0f, 0.0f), 1.0f);

struct sPlace {
	Vector m_Pos;
	Quaternion m_Rot;
};

struct sPoint {
	Vector m_Pos, m_Normal;
	cTextureUV m_UV[2];
	unsigned int m_Colour;
};

// What of a chunk is drawn with one texture and material.
struct sMesh {
	const cRenderGroup* m_pLike; // the model's own
	sPoint* m_pPoints;
	unsigned short* m_pIndices; // three for each triangle
	int m_numPoints, m_numIndices;
};

struct sChunk {
	int m_Joint;
	Vector m_Middle, m_Half; // in the joint's frame
	float m_Radius;
	sMesh* m_pMeshes;
	int m_numMeshes;
};

// A model cut up: the same for every car of its kind, and it does not change. The memory is not the game's own, so it does
// not make netplay's snapshots bigger.
struct sSource {
	int m_Users;
	cModel* m_pModel;
	cModel* m_pRotors[c_rotors];
	const cRenderGroup* m_pGroups[c_groups]; // of all of these
	int m_numGroups;
	sLoose m_Loose[c_loose];
	unsigned int m_Steers;     // a bit per joint: a wheel that steers
	int m_Axes[c_joints];      // of a rotor; -1: none
	int m_numJoints, m_numChunks; // the loose ones first
	short m_Parents[c_joints];
	Vector m_Offsets[c_joints];
	sPlace m_Binds[c_joints];  // where the joints are in the model's file
	Quaternion m_Straight[c_joints]; // the mean turns of the clip
	char* m_pClip;
	int m_numFrames, m_FrameSize;
	sChunk m_Chunks[c_chunks];
	int m_FootJoints[c_feet];
	Vector m_Soles[c_feet][c_soles];
	int m_numFeet;
	float m_WheelRadius, m_Bottom; // a boulder's: its middle over the ground, on average
	Vector m_Corners[c_corners], m_Faces[c_faces][3]; // a boulder's, around its middle
	unsigned int m_CornerChips[c_corners]; // a bit for each chip that has it
	int m_numCorners, m_numFaces;
};

struct sVehicle {
	cLegoCar* m_pCar;
	int m_Kind;
	cModel* m_pModels[c_chunks];
	cRenderObject* m_pFrame[c_joints];
	cRenderObject* m_pShadow; // nothing but its shadow: the chassis's is a car's, and other cars' too
	cSoundVoice* m_pSounds[c_sounds];
	sPlace m_Joints[c_joints];      // in the car's frame, at the size that it has
	sPlace m_FramePlaces[c_joints]; // in the world
	float m_Lifts[c_loose];         // where the drawing of a loose chunk was put last
	float m_Size, m_Wait;           // m_Wait: until it may grow
	float m_Fits[c_rays];
	int m_Ray;
	float m_Frame, m_Running, m_Swing, m_Lean, m_Roll, m_Speed, m_Air, m_Spin, m_Steer;
	int m_Down[c_feet];
	Quaternion m_Rolled; // a boulder's turn, in the car's frame
	float m_Under, m_Over; // its middle over the road; its top over its middle, where the driver stands
	float m_Rotors, m_Hang; // the rotors' turn; where it is in its bobbing
	float m_Knock, m_Rumble, m_Hips, m_Pace, m_Flail, m_Facing;
	Vector m_Stand; // which way up the driver is, in the car's frame
	Vector m_Hit;   // in the car's frame, from the body's middle towards the last hit
	float m_HitAge;
};


sSource* s_pSources[c_sources];
sSource* s_pWhole[c_sources]; // uncut machines, for the pictures
sVehicle s_Vehicles[c_vehicles];
cModel* s_pPictures[c_kinds]; // for the menus: each vehicle in one
Vector s_PictureMiddles[c_kinds]; // over the ground
sBrickCreationWrapper* s_pSets[c_kinds];
int s_Holders = 0;

const sGiant& Giant(int p_kind)
{
	static const sGiant* s_pMade; // of the machines; not the game's memory, and it does not change
	if (p_kind < c_giants) {
		return s_Giants[p_kind];
	}
	if (!s_pMade) {
		sGiant* made = (sGiant*) calloc(c_machines + c_planes, sizeof(sGiant));
		for (int i = 0; i < c_machines + c_planes; i++) {
			const sMachine& machine = i < c_machines ? s_Machines[i] : s_Planes[i - c_machines];
			sGiant& giant = made[i];
			giant.m_Name = machine.m_Name;
			giant.m_Title = machine.m_Title;
			giant.m_Model = machine.m_Model;
			giant.m_Scale = machine.m_Scale;
			float size = machine.m_Long > machine.m_Wide ? machine.m_Long : machine.m_Wide;
			giant.m_MenuScale = machine.m_Scale * (size > 4.6f ? 4.6f / size : 1.0f);
			giant.m_numLoose = c_ruled;
			giant.m_pGone = machine.m_pGone;
			giant.m_numGone = machine.m_numGone;
			giant.m_Seat = machine.m_Seat;
			giant.m_CamLength = 3.5f + size * 0.75f;
			giant.m_ShadowWidth = machine.m_Wide;
			giant.m_ShadowLength = machine.m_Long;
			giant.m_pMachine = &machine;
		}
		s_pMade = made;
	}
	return s_pMade[p_kind - c_giants];
}

sVehicle* Find(const cLegoCar* p_car)
{
	for (int i = 0; PlusChop::Count && i < c_vehicles; i++) {
		if (p_car && s_Vehicles[i].m_pCar == p_car) {
			return &s_Vehicles[i];
		}
	}
	return 0;
}

float Part(const Vector& p_v, int p_axis)
{
	return p_axis == 0 ? p_v.x : p_axis == 1 ? p_v.y : p_v.z;
}

void Back(Vector& p_v, const Quaternion& p_q) // the inverse of Turn
{
	Matrix m;
	m = p_q;
	p_v.TransposedMatMul(m);
}

sPlace OnJoint(const sPlace& p_joint, const Vector& p_at, float p_scale)
{
	sPlace place = p_joint;
	place.m_Pos = p_at;
	place.m_Pos *= p_scale;
	Turn(place.m_Pos, p_joint.m_Rot);
	place.m_Pos += p_joint.m_Pos;
	return place;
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

// --- cutting

struct sFace {
	sPoint m_Points[3];
	int m_Corners[3]; // welded
	int m_Bones[3];
	int m_Group, m_Part;
};

struct sPart {
	int m_Count, m_Bone, m_Owner;
	Vector m_Min, m_Max;
};

// The model's faces while it is being cut.
struct sCutter {
	sFace* m_pFaces;
	int m_numFaces, m_maxFaces;
	sPart* m_pParts;
	int m_numParts, m_maxParts;
};

sFace* AddFace(sCutter& p_cutter)
{
	if (p_cutter.m_numFaces == p_cutter.m_maxFaces) {
		p_cutter.m_maxFaces = p_cutter.m_maxFaces * 2 + 1024;
		p_cutter.m_pFaces = (sFace*) realloc((void*) p_cutter.m_pFaces, p_cutter.m_maxFaces * sizeof(sFace));
	}
	return &p_cutter.m_pFaces[p_cutter.m_numFaces++];
}

void ReadPoint(cVertexBuffer* p_buffer, int p_index, sPoint& p_point)
{
	int flags = p_buffer->GetFlags(), sets = p_buffer->GetNumTextureCoords();
	memset((void*) &p_point, 0, sizeof(p_point));
	p_point.m_Pos = *p_buffer->GetVector(p_index);
	if (flags & 2) {
		p_point.m_Normal = *p_buffer->GetNormal(p_index);
	}
	if (flags & 0x14) {
		memcpy((void*) &p_point.m_Colour, (const void*) p_buffer->GetColour(p_index), 4);
	}
	for (int s = 0; (flags & 8) && s < sets && s < 2; s++) {
		p_point.m_UV[s] = *p_buffer->GetTextureCoord(p_index, s);
	}
}

void ReadFaces(cModel* p_model, sCutter& p_cutter, sSource& p_source)
{
	const cRenderSkin* skin = p_model->pRenderSkin;
	const sModelGroup& level = p_model->pDetailLevels[0];
	for (int g = 0; g < level.NumRenderGroups; g++) {
		const cRenderGroup& group = level.pRenderGroups[g];
		if (p_source.m_numGroups == c_groups) {
			return;
		}
		int number = p_source.m_numGroups++;
		p_source.m_pGroups[number] = &group;
		cVertexBuffer* buffer = group.pVertexBuffer;
		const cPrimitiveBuffer* indices = group.pPrimitiveBuffer;
		int strip = indices->m_PrimitiveType == tTriangleStripPrimitive;
		int count = (int) (indices->m_pCurrentIndices - indices->m_pVertexIndices);
		if (buffer->Open(0, buffer->GetNumVertices(), 0, 0) != 1) {
			continue;
		}
		for (int i = 0; i + 2 < count; i += strip ? 1 : 3) {
			int odd = strip ? i & 1 : 0;
			int corners[3] = {i, i + 1 + odd, i + 2 - odd};
			sFace* face = AddFace(p_cutter);
			face->m_Group = number;
			for (int k = 0; k < 3; k++) {
				int index = indices->m_pVertexIndices[corners[k]];
				ReadPoint(buffer, index, face->m_Points[k]);
				face->m_Bones[k] = skin ? ((const sSkinVertex*) skin->m_pBlend)[skin->m_pVertices[g].m_pLookup[index]].m_Inf[0].m_Bone : 0;
			}
		}
		buffer->Close(0);
	}
}

int Root(int* p_links, int p_at)
{
	while (p_links[p_at] != p_at) {
		p_links[p_at] = p_links[p_links[p_at]];
		p_at = p_links[p_at];
	}
	return p_at;
}

// Which faces hang together.
void FindParts(sCutter& p_cutter)
{
	int count = p_cutter.m_numFaces * 3, corners = 0, f, k;
	const sPoint** points = (const sPoint**) malloc(count * sizeof(sPoint*));
	int* bones = (int*) malloc(count * sizeof(int));
	int* links = (int*) malloc(count * sizeof(int));
	int* numbers = (int*) malloc(count * sizeof(int));
	for (f = 0; f < p_cutter.m_numFaces; f++) {
		sFace& face = p_cutter.m_pFaces[f];
		for (k = 0; k < 3; k++) {
			const Vector& at = face.m_Points[k].m_Pos;
			int c;
			for (c = 0; c < corners; c++) {
				const Vector& other = points[c]->m_Pos;
				float x = at.x - other.x, y = at.y - other.y, z = at.z - other.z;
				if (bones[c] == face.m_Bones[k] && x * x + y * y + z * z < c_weld * c_weld) {
					break;
				}
			}
			if (c == corners) {
				points[c] = &face.m_Points[k];
				bones[c] = face.m_Bones[k];
				links[c] = c;
				numbers[c] = -1;
				corners++;
			}
			face.m_Corners[k] = c;
		}
		for (k = 1; k < 3; k++) {
			int a = Root(links, face.m_Corners[0]), b = Root(links, face.m_Corners[k]);
			if (a != b) {
				links[b] = a;
			}
		}
	}
	for (f = 0; f < p_cutter.m_numFaces; f++) {
		int root = Root(links, p_cutter.m_pFaces[f].m_Corners[0]);
		if (numbers[root] < 0) {
			numbers[root] = p_cutter.m_numParts++;
		}
		p_cutter.m_pFaces[f].m_Part = numbers[root];
	}
	free(numbers);
	free(links);
	free(bones);
	free((void*) points);
}

sPoint Between(const sPoint& p_a, const sPoint& p_b, float p_t)
{
	sPoint point = p_a;
	point.m_Pos = Mix(p_a.m_Pos, p_b.m_Pos, p_t);
	point.m_Normal = Mix(p_a.m_Normal, p_b.m_Normal, p_t);
	for (int s = 0; s < 2; s++) {
		point.m_UV[s].U = p_a.m_UV[s].U + (p_b.m_UV[s].U - p_a.m_UV[s].U) * p_t;
		point.m_UV[s].V = p_a.m_UV[s].V + (p_b.m_UV[s].V - p_a.m_UV[s].V) * p_t;
	}
	return point;
}

// What of the part lies beyond the plane becomes the next part; faces across it are divided.
void Divide(sCutter& p_cutter, const sCut& p_cut)
{
	int next = p_cutter.m_numParts++, count = p_cutter.m_numFaces;
	for (int f = 0; f < count; f++) {
		if (p_cutter.m_pFaces[f].m_Part != p_cut.m_Part) {
			continue;
		}
		sFace face = p_cutter.m_pFaces[f];
		int beyond[3], sum = 0, k;
		for (k = 0; k < 3; k++) {
			beyond[k] = Part(face.m_Points[k].m_Pos, p_cut.m_Axis) > p_cut.m_At;
			sum += beyond[k];
		}
		if (sum == 0 || sum == 3) {
			p_cutter.m_pFaces[f].m_Part = sum ? next : p_cut.m_Part;
			continue;
		}
		int reused = 0;
		for (int side = 0; side < 2; side++) {
			sPoint points[4];
			int bones[4], n = 0;
			for (k = 0; k < 3; k++) {
				int after = (k + 1) % 3;
				if (beyond[k] == side) {
					points[n] = face.m_Points[k];
					bones[n++] = face.m_Bones[k];
				}
				if (beyond[k] != beyond[after]) {
					float from = Part(face.m_Points[k].m_Pos, p_cut.m_Axis), to = Part(face.m_Points[after].m_Pos, p_cut.m_Axis);
					points[n] = Between(face.m_Points[k], face.m_Points[after], (p_cut.m_At - from) / (to - from));
					bones[n++] = face.m_Bones[k];
				}
			}
			for (k = 1; k < n - 1; k++) {
				sFace* piece = reused ? AddFace(p_cutter) : &p_cutter.m_pFaces[f];
				reused = 1;
				*piece = face;
				piece->m_Part = side ? next : p_cut.m_Part;
				int from[3] = {0, k, k + 1};
				for (int c = 0; c < 3; c++) {
					piece->m_Points[c] = points[from[c]];
					piece->m_Bones[c] = bones[from[c]];
				}
			}
		}
	}
}

// How big the parts are and on which bone: the one of most of their corners.
void MeasureParts(sCutter& p_cutter)
{
	p_cutter.m_pParts = (sPart*) malloc(p_cutter.m_numParts * sizeof(sPart));
	int* votes = (int*) calloc(p_cutter.m_numParts * c_joints, sizeof(int));
	int p;
	for (p = 0; p < p_cutter.m_numParts; p++) {
		sPart& part = p_cutter.m_pParts[p];
		part.m_Count = 0;
		part.m_Bone = 0;
		part.m_Owner = -1;
	}
	for (int f = 0; f < p_cutter.m_numFaces; f++) {
		const sFace& face = p_cutter.m_pFaces[f];
		sPart& part = p_cutter.m_pParts[face.m_Part];
		for (int k = 0; k < 3; k++) {
			if (!part.m_Count++) {
				part.m_Min = part.m_Max = face.m_Points[k].m_Pos;
			}
			part.m_Min.Min(face.m_Points[k].m_Pos);
			part.m_Max.Max(face.m_Points[k].m_Pos);
			votes[face.m_Part * c_joints + face.m_Bones[k]]++;
		}
	}
	for (p = 0; p < p_cutter.m_numParts; p++) {
		for (int b = 1; b < c_joints; b++) {
			if (votes[p * c_joints + b] > votes[p * c_joints + p_cutter.m_pParts[p].m_Bone]) {
				p_cutter.m_pParts[p].m_Bone = b;
			}
		}
	}
	free(votes);
}

const int c_gone = -2;

// Which chunk every part belongs to. Parts of the frame: one chunk for each bone.
void Allot(const sGiant& p_giant, sCutter& p_cutter, sSource& p_source)
{
	int frames[c_joints], seeds = p_giant.m_numLoose + p_giant.m_numFrame, i, p;
	for (i = 0; i < c_joints; i++) {
		frames[i] = -1;
	}
	int* first = (int*) malloc(seeds * sizeof(int));
	sPart* parts = p_cutter.m_pParts;
	p_source.m_numChunks = p_giant.m_numLoose;
	for (i = 0; i < seeds; i++) {
		int loose = i < p_giant.m_numLoose;
		first[i] = loose ? p_giant.m_pLoose[i].m_Part : p_giant.m_pFrame[i - p_giant.m_numLoose];
		sPart& part = parts[first[i]];
		if (loose) {
			p_source.m_Loose[i] = p_giant.m_pLoose[i];
			part.m_Owner = i;
			p_source.m_Chunks[i].m_Joint = part.m_Bone;
			continue;
		}
		if (frames[part.m_Bone] < 0) {
			frames[part.m_Bone] = p_source.m_numChunks++;
			p_source.m_Chunks[frames[part.m_Bone]].m_Joint = part.m_Bone;
		}
		part.m_Owner = frames[part.m_Bone];
	}
	for (i = 0; i < p_giant.m_numGone; i++) {
		parts[p_giant.m_pGone[i]].m_Owner = c_gone;
	}
	for (i = 0; i < p_giant.m_numJoins; i++) {
		parts[p_giant.m_pJoins[i].m_Part].m_Owner = parts[p_giant.m_pJoins[i].m_To].m_Owner;
	}
	int* nearest = (int*) malloc(p_cutter.m_numParts * sizeof(int));
	for (p = 0; p < p_cutter.m_numParts; p++) {
		const sPart& part = parts[p];
		nearest[p] = -1;
		float least = 0.0f, closest = 0.0f;
		for (i = 0; part.m_Owner == -1 && part.m_Count && i < seeds; i++) {
			const sPart& seed = parts[first[i]];
			if (seed.m_Bone != part.m_Bone) {
				continue;
			}
			float gap = 0.0f, apart = 0.0f;
			for (int axis = 0; axis < 3; axis++) {
				float under = Part(seed.m_Min, axis) - Part(part.m_Max, axis), over = Part(part.m_Min, axis) - Part(seed.m_Max, axis);
				float d = under > over ? under : over;
				gap += d > 0.0f ? d * d : 0.0f;
				d = Part(seed.m_Min, axis) + Part(seed.m_Max, axis) - Part(part.m_Min, axis) - Part(part.m_Max, axis);
				apart += d * d;
			}
			if (nearest[p] < 0 || gap < least || (gap == least && apart < closest)) {
				nearest[p] = seed.m_Owner;
				least = gap;
				closest = apart;
			}
		}
		if (nearest[p] < 0 && part.m_Owner == -1 && part.m_Count) {
			if (frames[part.m_Bone] < 0) {
				frames[part.m_Bone] = p_source.m_numChunks++;
				p_source.m_Chunks[frames[part.m_Bone]].m_Joint = part.m_Bone;
			}
			nearest[p] = frames[part.m_Bone];
		}
	}
	for (p = 0; p < p_cutter.m_numParts; p++) {
		if (nearest[p] >= 0) {
			parts[p].m_Owner = nearest[p];
		}
	}
	free(nearest);
	free(first);
}

int DrawnAlike(const cRenderGroup& p_a, const cRenderGroup& p_b)
{
	const cTextureBlends &a = p_a.TextureBlends, &b = p_b.TextureBlends;
	if (p_a.Material != p_b.Material || a.NumEffects != b.NumEffects || a.NumCoords != b.NumCoords
		|| p_a.pVertexBuffer->GetFlags() != p_b.pVertexBuffer->GetFlags()) {
		return 0;
	}
	for (int i = 0; i < a.NumEffects; i++) {
		if (a.Blends[i].Effect != b.Blends[i].Effect || a.Blends[i].TextureIndex != b.Blends[i].TextureIndex
			|| a.Blends[i].CoordIndex != b.Blends[i].CoordIndex || a.Blends[i].TilingInfo != b.Blends[i].TilingInfo) {
			return 0;
		}
	}
	return 1;
}

int SamePoint(const sPoint& p_a, const sPoint& p_b)
{
	return memcmp((const void*) &p_a, (const void*) &p_b, sizeof(sPoint)) == 0;
}

void AddPoint(sMesh& p_mesh, const sPoint& p_point)
{
	int i;
	for (i = p_mesh.m_numPoints - 1; i >= 0 && !SamePoint(p_mesh.m_pPoints[i], p_point); i--) {
	}
	if (i < 0) {
		i = p_mesh.m_numPoints++;
		p_mesh.m_pPoints[i] = p_point;
	}
	p_mesh.m_pIndices[p_mesh.m_numIndices++] = (unsigned short) i;
}

// The points of every chunk, in its joint's frame and around its middle.
void FillChunks(const sCutter& p_cutter, sSource& p_source)
{
	const cRenderGroup** groups = p_source.m_pGroups;
	int numGroups = p_source.m_numGroups, f, k;
	int* like = (int*) malloc(numGroups * sizeof(int));
	int* counts = (int*) malloc(numGroups * sizeof(int));
	for (int g = 0; g < numGroups; g++) {
		for (like[g] = 0; like[g] < g && !DrawnAlike(*groups[like[g]], *groups[g]); like[g]++) {
		}
	}
	for (int c = 0; c < p_source.m_numChunks; c++) {
		sChunk& chunk = p_source.m_Chunks[c];
		const sPlace& bind = p_source.m_Binds[chunk.m_Joint];
		Vector min, max;
		int seen = 0;
		memset((void*) counts, 0, numGroups * sizeof(int));
		for (f = 0; f < p_cutter.m_numFaces; f++) {
			const sFace& face = p_cutter.m_pFaces[f];
			if (p_cutter.m_pParts[face.m_Part].m_Owner != c) {
				continue;
			}
			counts[like[face.m_Group]] += 6;
			for (k = 0; k < 3; k++) {
				Vector at = face.m_Points[k].m_Pos;
				at -= bind.m_Pos;
				Back(at, bind.m_Rot);
				if (!seen++) {
					min = max = at;
				}
				min.Min(at);
				max.Max(at);
			}
		}
		chunk.m_Middle = Mix(min, max, 0.5f);
		chunk.m_Half = max;
		chunk.m_Half -= chunk.m_Middle;
		chunk.m_Radius = chunk.m_Half.GetLength();
		chunk.m_pMeshes = (sMesh*) malloc(numGroups * sizeof(sMesh));
		for (int g = 0; g < numGroups; g++) {
			if (!counts[g]) {
				continue;
			}
			sMesh& mesh = chunk.m_pMeshes[chunk.m_numMeshes++];
			mesh.m_pLike = groups[g];
			mesh.m_pPoints = (sPoint*) malloc(counts[g] * sizeof(sPoint));
			mesh.m_pIndices = (unsigned short*) malloc(counts[g] * sizeof(unsigned short));
			mesh.m_numPoints = mesh.m_numIndices = 0;
			for (f = 0; f < p_cutter.m_numFaces; f++) {
				const sFace& face = p_cutter.m_pFaces[f];
				if (p_cutter.m_pParts[face.m_Part].m_Owner != c || like[face.m_Group] != g) {
					continue;
				}
				for (k = 0; k < 6; k++) { // then the back
					sPoint point = face.m_Points[k < 3 ? k : 5 - k];
					point.m_Pos -= bind.m_Pos;
					Back(point.m_Pos, bind.m_Rot);
					point.m_Pos -= chunk.m_Middle;
					Back(point.m_Normal, bind.m_Rot);
					if (k >= 3) {
						point.m_Normal *= -1.0f;
					}
					AddPoint(mesh, point);
				}
			}
		}
	}
	free(counts);
	free(like);
}

// --- bones

char* ReadWhole(const char* p_name, int& p_size)
{
	int opened = 0;
	cFile file(p_name, tFileRead, &opened);
	p_size = opened ? file.Size() : 0;
	char* data = p_size > 0 ? (char*) malloc(p_size) : 0;
	if (data) {
		file.Read(data, p_size, 1);
	}
	return data;
}

// Where the model's file has a bone: from points of its skin, which are in the bone's frame, and their corners.
void FindBind(const cModel& p_model, int p_bone, sPlace& p_bind)
{
	const cRenderSkin& skin = *p_model.pRenderSkin;
	const sSkinVertex* blend = (const sSkinVertex*) skin.m_pBlend;
	Vector ours[3], theirs[3]; // in the bone's frame, in the model's
	p_bind.m_Pos = Vector(0.0f, 0.0f, 0.0f);
	p_bind.m_Rot = c_level;
	for (int step = 0; step < 3; step++) { // any; the farthest from it; the farthest from the line of both
		float most = -1.0f;
		for (int m = 0; m < skin.m_numVertices; m++) {
			cVertexBuffer* buffer = p_model.pDetailLevels[0].pRenderGroups[m].pVertexBuffer;
			if (buffer->Open(0, buffer->GetNumVertices(), 0, 0) != 1) {
				continue;
			}
			for (int v = 0; v < skin.m_pVertices[m].m_Count; v++) {
				const sSkinInfluence& in = blend[skin.m_pVertices[m].m_pLookup[v]].m_Inf[0];
				if (in.m_Bone != p_bone) {
					continue;
				}
				Vector at(in.m_X, in.m_Y, in.m_Z), from = at;
				float score = 0.0f;
				if (step) {
					from -= ours[0];
					if (step == 2) {
						Vector line = ours[1];
						line -= ours[0];
						line *= 1.0f / line.GetLength();
						from.AddScaled(line, -from.Dot(line));
					}
					score = from.GetLengthSquared();
				}
				if (score > most) {
					most = score;
					ours[step] = at;
					theirs[step] = *buffer->GetVector(v);
				}
			}
			buffer->Close(0);
		}
		if (most < 0.0f || (step && most < 0.0001f)) {
			return; // nothing is on it
		}
	}
	Quaternion turns[2];
	for (int i = 0; i < 2; i++) {
		const Vector* p = i ? theirs : ours;
		Vector x = p[1], y = p[2];
		x -= p[0];
		x *= 1.0f / x.GetLength();
		y -= p[0];
		turns[i] = Axes(x, Across(y, x, Vector(0.0f, 1.0f, 0.0f)));
	}
	Quaternion back;
	back.SetConjugate(turns[0]);
	p_bind.m_Rot = turns[1];
	p_bind.m_Rot *= back;
	p_bind.m_Rot.Normalise();
	p_bind.m_Pos = ours[0];
	p_bind.m_Pos *= -1.0f;
	Turn(p_bind.m_Pos, p_bind.m_Rot);
	p_bind.m_Pos += theirs[0];
}

const Quaternion* Turns(const sSource& p_source, int p_frame) // of a clip's frame: after two vectors
{
	return (const Quaternion*) (p_source.m_pClip + 32 + p_frame * p_source.m_FrameSize + 2 * sizeof(Vector));
}

const Vector& Origin(const sSource& p_source, int p_frame)
{
	return *(const Vector*) (p_source.m_pClip + 32 + p_frame * p_source.m_FrameSize);
}

void LoadBones(const sGiant& p_giant, sSource& p_source)
{
	int size = 0;
	char* bones = ReadWhole(p_giant.m_Bones, size);
	p_source.m_pClip = ReadWhole(p_giant.m_Clip, size);
	short frames;
	memcpy(&frames, p_source.m_pClip + 16, 2);
	p_source.m_numFrames = frames;
	memcpy(&p_source.m_numJoints, bones + 16, 4);
	p_source.m_FrameSize = 2 * sizeof(Vector) + p_source.m_numJoints * sizeof(Quaternion);
	int first, j;
	memcpy(&first, bones + 20, 4);
	for (j = 0; j < p_source.m_numJoints; j++) { // each: its number, its parent, a turn, its place on the parent
		const char* bone = bones + first + j * 32;
		memcpy(&p_source.m_Parents[j], bone + 2, 2);
		memcpy((void*) &p_source.m_Offsets[j], bone + 20, sizeof(Vector));
		FindBind(*p_source.m_pModel, j, p_source.m_Binds[j]);
		Quaternion sum(Vector(0.0f, 0.0f, 0.0f), 0.0f), start = Turns(p_source, 0)[j];
		for (int f = 0; f < p_source.m_numFrames; f++) {
			const Quaternion& turn = Turns(p_source, f)[j];
			float sign = turn.V.Dot(start.V) + turn.R * start.R < 0.0f ? -1.0f : 1.0f;
			sum.V.AddScaled(turn.V, sign);
			sum.R += turn.R * sign;
		}
		sum.Normalise();
		p_source.m_Straight[j] = sum;
	}
	free(bones);
}

// The wheels of the one without bones are joints of their own.
void MarkWheels(const sGiant& p_giant, sCutter& p_cutter, sSource& p_source)
{
	p_source.m_numJoints = 1 + p_giant.m_numWheels;
	p_source.m_Steers = 6;
	p_source.m_Binds[0].m_Pos = Vector(0.0f, 0.0f, 0.0f);
	p_source.m_Binds[0].m_Rot = c_level;
	for (int w = 0; w < p_giant.m_numWheels; w++) {
		Vector min, max;
		int seen = 0;
		for (int f = 0; f < p_cutter.m_numFaces; f++) {
			sFace& face = p_cutter.m_pFaces[f];
			int tyre = face.m_Part == p_giant.m_pWheels[w].m_Tyre;
			if (!tyre && face.m_Part != p_giant.m_pWheels[w].m_Hub) {
				continue;
			}
			for (int k = 0; k < 3; k++) {
				face.m_Bones[k] = w + 1;
				if (tyre) {
					if (!seen++) {
						min = max = face.m_Points[k].m_Pos;
					}
					min.Min(face.m_Points[k].m_Pos);
					max.Max(face.m_Points[k].m_Pos);
				}
			}
		}
		p_source.m_Binds[w + 1].m_Pos = Mix(min, max, 0.5f);
		p_source.m_Binds[w + 1].m_Rot = c_level;
		p_source.m_WheelRadius = (max.y - min.y) * 0.5f;
		p_source.m_Bottom = min.y;
	}
}

// Four points under each foot: the outermost of the lowest.
void FindSoles(const sGiant& p_giant, const sCutter& p_cutter, sSource& p_source)
{
	for (int j = 0; j < p_source.m_numJoints; j++) {
		if (!(p_giant.m_Feet >> j & 1)) {
			continue;
		}
		const sPlace& bind = p_source.m_Binds[j];
		int foot = p_source.m_numFeet++, seen = 0, f, k;
		float low = 0.0f, most[c_soles];
		p_source.m_FootJoints[foot] = j;
		for (f = 0; f < p_cutter.m_numFaces; f++) {
			for (k = 0; k < 3; k++) {
				float y = p_cutter.m_pFaces[f].m_Points[k].m_Pos.y;
				if (p_cutter.m_pFaces[f].m_Bones[k] == j && (!seen++ || y < low)) {
					low = y;
				}
			}
		}
		seen = 0;
		for (f = 0; f < p_cutter.m_numFaces; f++) {
			for (k = 0; k < 3; k++) {
				const Vector& at = p_cutter.m_pFaces[f].m_Points[k].m_Pos;
				if (p_cutter.m_pFaces[f].m_Bones[k] != j || at.y > low + 0.4f) {
					continue;
				}
				float out[c_soles] = {at.x, -at.x, at.z, -at.z};
				for (int s = 0; s < c_soles; s++) {
					if (!seen || out[s] > most[s]) {
						most[s] = out[s];
						Vector sole = at;
						sole -= bind.m_Pos;
						Back(sole, bind.m_Rot);
						p_source.m_Soles[foot][s] = sole;
					}
				}
				seen = 1;
			}
		}
	}
}

// --- the boulder

int IsBoulder(int p_kind)
{
	return Giant(p_kind).m_pChips != 0;
}

Vector Wall(const Vector& p_a, const Vector& p_b, const Vector& p_c) // across a face, of length 1
{
	Vector u = p_b, v = p_c, n;
	u -= p_a;
	v -= p_a;
	n.Cross(u, v);
	n *= 1.0f / n.GetLength();
	return n;
}

// A face of a chip or of the core; the normals of faces that the model does not have are square to them.
void PutFace(sCutter& p_cutter, const sFace& p_like, int p_part, const sPoint& p_a, const sPoint& p_b, const sPoint& p_c, int p_flat)
{
	sFace* face = AddFace(p_cutter);
	*face = p_like;
	face->m_Part = p_part;
	face->m_Points[0] = p_a;
	face->m_Points[1] = p_b;
	face->m_Points[2] = p_c;
	for (int k = 0; p_flat && k < 3; k++) {
		face->m_Points[k].m_Normal = Wall(p_a.m_Pos, p_b.m_Pos, p_c.m_Pos);
	}
}

sPoint Deeper(const sPoint& p_point, const Vector& p_middle, float p_core, int p_wall)
{
	sPoint point = p_point;
	point.m_Pos = Mix(p_middle, p_point.m_Pos, p_core);
	for (int s = 0; p_wall && s < 2; s++) { // so that a wall is not one colour from top to bottom
		point.m_UV[s].U += 0.17f;
		point.m_UV[s].V += 0.11f;
	}
	return point;
}

int Near(const Vector& p_a, const Vector& p_b)
{
	Vector d = p_a;
	d -= p_b;
	return d.GetLengthSquared() < c_weld * c_weld;
}

// The model's faces become chips and the core.
void MakeChips(const sGiant& p_giant, sCutter& p_cutter, sSource& p_source)
{
	int count = p_cutter.m_numFaces, f, k, i;
	sFace* faces = (sFace*) malloc(count * sizeof(sFace));
	memcpy((void*) faces, (const void*) p_cutter.m_pFaces, count * sizeof(sFace));
	Vector min = faces[0].m_Points[0].m_Pos, max = min;
	for (f = 0; f < count; f++) {
		faces[f].m_Part = f < c_faces ? p_giant.m_pChips[f] : p_giant.m_numLoose;
		for (k = 0; k < 3; k++) {
			min.Min(faces[f].m_Points[k].m_Pos);
			max.Max(faces[f].m_Points[k].m_Pos);
		}
	}
	Vector middle = Mix(min, max, 0.5f);
	p_source.m_numJoints = 1;
	p_source.m_Binds[0].m_Pos = middle;
	p_source.m_Binds[0].m_Rot = c_level;
	p_source.m_Bottom = (max.x - min.x + max.y - min.y + max.z - min.z) / 6.0f;
	p_cutter.m_numFaces = 0;
	p_cutter.m_numParts = p_giant.m_numLoose + 1;
	for (f = 0; f < count; f++) {
		const sFace& face = faces[f];
		sPoint deep[3], wall[3], core[3];
		for (k = 0; k < 3; k++) {
			deep[k] = Deeper(face.m_Points[k], middle, p_giant.m_Core, 0);
			wall[k] = Deeper(face.m_Points[k], middle, p_giant.m_Core, 1);
			core[k] = Deeper(face.m_Points[k], middle, p_giant.m_Core - 0.01f, 0);
			Vector corner = face.m_Points[k].m_Pos;
			corner -= middle;
			if (f < c_faces) {
				p_source.m_Faces[f][k] = corner;
				p_source.m_numFaces = f + 1;
			}
			for (i = 0; i < p_source.m_numCorners && !Near(p_source.m_Corners[i], corner); i++) {
			}
			if (i == p_source.m_numCorners && i < c_corners) {
				p_source.m_Corners[p_source.m_numCorners++] = corner;
			}
			if (i < c_corners) {
				p_source.m_CornerChips[i] |= 1u << face.m_Part;
			}
		}
		PutFace(p_cutter, face, face.m_Part, face.m_Points[0], face.m_Points[1], face.m_Points[2], 0);
		PutFace(p_cutter, face, face.m_Part, deep[0], deep[2], deep[1], 1);
		PutFace(p_cutter, face, p_giant.m_numLoose, core[0], core[1], core[2], 0);
		for (k = 0; k < 3; k++) {
			const sPoint &a = face.m_Points[k], &b = face.m_Points[(k + 1) % 3];
			int inside = 0; // the edge between the two faces of a chip
			for (i = 0; i < count && !inside; i++) {
				int shared = 0;
				for (int c = 0; i != f && faces[i].m_Part == face.m_Part && c < 3; c++) {
					shared += Near(faces[i].m_Points[c].m_Pos, a.m_Pos) + Near(faces[i].m_Points[c].m_Pos, b.m_Pos);
				}
				inside = shared == 2;
			}
			if (!inside) {
				PutFace(p_cutter, face, face.m_Part, a, wall[k], wall[(k + 1) % 3], 1);
				PutFace(p_cutter, face, face.m_Part, a, wall[(k + 1) % 3], b, 1);
			}
		}
	}
	free((void*) faces);
}

// --- the machines

void TurnToFront(const sMachine& p_machine, Vector& p_v)
{
	float x = p_v.x, z = p_v.z;
	switch (p_machine.m_Front) {
	case 1:
		p_v.x = -x;
		p_v.z = -z;
		break;
	case 2:
		p_v.x = -z;
		p_v.z = x;
		break;
	case 3:
		p_v.x = z;
		p_v.z = -x;
		break;
	}
}

// A machine's faces, turned to the front, and those of its rotors, each with its number as its bone.
void ReadMachine(const sMachine& p_machine, sCutter& p_cutter, sSource& p_source)
{
	int ends[1 + c_rotors], m, f, k;
	ends[0] = p_cutter.m_numFaces;
	for (m = 0; m < p_machine.m_numRotors; m++) {
		if (p_machine.m_pRotors[m].m_Model) {
			p_source.m_pRotors[m] = cModel::Read(p_machine.m_pRotors[m].m_Model, 0, 1, 0);
			ReadFaces(p_source.m_pRotors[m], p_cutter, p_source);
		}
		ends[m + 1] = p_cutter.m_numFaces;
	}
	for (f = 0, m = 0; f < p_cutter.m_numFaces; f++) {
		while (f == ends[m]) {
			m++;
		}
		sFace& face = p_cutter.m_pFaces[f];
		for (k = 0; k < 3; k++) {
			face.m_Bones[k] = m;
			Vector *at = &face.m_Points[k].m_Pos, *normal = &face.m_Points[k].m_Normal;
			if (m) {
				*at += p_machine.m_pRotors[m - 1].m_At;
			}
			TurnToFront(p_machine, *at);
			TurnToFront(p_machine, *normal);
		}
	}
}

struct sExtent {
	Vector m_Min, m_Max;
	float m_Area;
	int m_Count, m_Bone;

	float Size(int p_axis) const { return Part(m_Max, p_axis) - Part(m_Min, p_axis); }
	float Middle(int p_axis) const { return (Part(m_Max, p_axis) + Part(m_Min, p_axis)) * 0.5f; }
};

void Measure(const sCutter& p_cutter, int p_part, sExtent& p_extent)
{
	memset((void*) &p_extent, 0, sizeof(p_extent));
	for (int f = 0; f < p_cutter.m_numFaces; f++) {
		const sFace& face = p_cutter.m_pFaces[f];
		if (face.m_Part != p_part) {
			continue;
		}
		if (!p_extent.m_Count++) {
			p_extent.m_Min = p_extent.m_Max = face.m_Points[0].m_Pos;
			p_extent.m_Bone = face.m_Bones[0];
		}
		for (int k = 0; k < 3; k++) {
			p_extent.m_Min.Min(face.m_Points[k].m_Pos);
			p_extent.m_Max.Max(face.m_Points[k].m_Pos);
		}
		Vector u = face.m_Points[1].m_Pos, v = face.m_Points[2].m_Pos, across;
		u -= face.m_Points[0].m_Pos;
		v -= face.m_Points[0].m_Pos;
		across.Cross(u, v);
		p_extent.m_Area += across.GetLength();
	}
}

const int c_maxRuled = 224; // parts of a machine

void SetBone(sCutter& p_cutter, int p_part, int p_bone)
{
	for (int f = 0; f < p_cutter.m_numFaces; f++) {
		if (p_cutter.m_pFaces[f].m_Part == p_part) {
			p_cutter.m_pFaces[f].m_Bones[0] = p_cutter.m_pFaces[f].m_Bones[1] = p_cutter.m_pFaces[f].m_Bones[2] = p_bone;
		}
	}
}

// The joints: the body, the wheels (round from the side, no wider than high, on the ground) and the rotors.
void FindJoints(const sMachine& p_machine, sCutter& p_cutter, sSource& p_source, sExtent* p_parts)
{
	int count = p_cutter.m_numParts, i, k, w, wheels[16], numWheels = 0;
	float bottom = 1000.0f, front = -1000.0f, back = 1000.0f;
	for (i = 0; i < count; i++) {
		if (p_parts[i].m_Count && !p_parts[i].m_Bone && p_parts[i].m_Min.y < bottom) {
			bottom = p_parts[i].m_Min.y;
		}
	}
	p_source.m_Bottom = bottom;
	p_source.m_WheelRadius = 0.5f;
	for (i = 0; i < c_joints; i++) {
		p_source.m_Binds[i].m_Pos = Vector(0.0f, 0.0f, 0.0f);
		p_source.m_Binds[i].m_Rot = c_level;
	}
	for (i = 0; p_machine.m_numWheels && i < count && numWheels < 16; i++) {
		const sExtent& part = p_parts[i];
		float high = part.Size(1), odd = high - part.Size(2);
		if (!part.m_Bone && part.m_Count >= 16 && part.m_Min.y < bottom + 0.25f && high > 0.5f && odd < 0.12f * high && odd > -0.12f * high
			&& part.Size(0) < 1.1f * high) {
			wheels[numWheels++] = i;
			front = part.Middle(2) > front ? part.Middle(2) : front;
			back = part.Middle(2) < back ? part.Middle(2) : back;
		}
	}
	for (i = 0; i < count; i++) { // the rotors go behind the wheels
		if (p_parts[i].m_Bone) {
			SetBone(p_cutter, i, p_parts[i].m_Bone + numWheels);
			p_parts[i].m_Bone += numWheels;
		}
	}
	for (w = 0; w < numWheels; w++) {
		sExtent wheel = p_parts[wheels[w]];
		p_source.m_Binds[w + 1].m_Pos = Mix(wheel.m_Min, wheel.m_Max, 0.5f);
		p_source.m_WheelRadius = wheel.Size(1) * 0.5f;
		if (front - back > 1.0f && wheel.Middle(2) > (front + back) * 0.5f) {
			p_source.m_Steers |= 1u << (w + 1);
		}
		for (i = 0; i < count; i++) { // with what is on it
			const sExtent& part = p_parts[i];
			int on = part.m_Count && !part.m_Bone;
			for (k = 0; k < numWheels; k++) {
				on = on && (i != wheels[k] || k == w);
			}
			for (k = 0; k < 3 && on; k++) {
				float over = k ? 0.12f : 0.3f;
				on = Part(part.m_Min, k) >= Part(wheel.m_Min, k) - over && Part(part.m_Max, k) <= Part(wheel.m_Max, k) + over;
			}
			if (on) {
				SetBone(p_cutter, i, w + 1);
				p_parts[i].m_Bone = w + 1;
			}
		}
	}
	for (i = 0; i < p_machine.m_numRotors; i++) {
		int joint = 1 + numWheels + i;
		Vector hub = p_machine.m_pRotors[i].m_Hub;
		if (p_machine.m_pRotors[i].m_Model) {
			hub += p_machine.m_pRotors[i].m_At;
		}
		else {
			for (k = 0; k < count; k++) {
				if (p_parts[k].m_Count && p_parts[k].m_Min.z >= p_machine.m_pRotors[i].m_At.z && p_parts[k].Middle(0) * hub.x > 0.0f) {
					SetBone(p_cutter, k, joint);
					p_parts[k].m_Bone = joint;
				}
			}
		}
		TurnToFront(p_machine, hub);
		p_source.m_Binds[joint].m_Pos = hub;
		p_source.m_Axes[joint] = p_machine.m_pRotors[i].m_Axis;
	}
	p_source.m_numJoints = 1 + numWheels + p_machine.m_numRotors;
}

// The body in c_ruled loose chunks and a frame: the parts with the most surface, the biggest of them halved until there are
// enough; the frame is what is low and in the middle and what the driver sits on. In each quarter of each side the highest and
// outermost goes first.
// A walker is cut on all its bones, the limbs are its bones, and the frame has the biggest part of each.
void CutByRule(const sGiant& p_giant, sCutter& p_cutter, sSource& p_source, sLoose* p_loose, short* p_frame, int& p_numFrame)
{
	const int c_most = 14, c_seeds = c_ruled + c_most, walks = !p_giant.m_pMachine;
	const int numFrame = walks ? c_most : 8, numSeeds = c_ruled + numFrame;
	sExtent* parts = (sExtent*) calloc(c_maxRuled, sizeof(sExtent));
	int i, k, seeds[c_seeds];
	for (i = 0; i < p_cutter.m_numParts && i < c_maxRuled; i++) {
		Measure(p_cutter, i, parts[i]);
	}
	if (!walks) {
		FindJoints(*p_giant.m_pMachine, p_cutter, p_source, parts);
	}
	for (i = 0; i < p_giant.m_numGone; i++) {
		parts[p_giant.m_pGone[i]].m_Count = 0;
	}
	float total = 0.0f;
	Vector min = Vector(1000.0f, 1000.0f, 1000.0f), max = Vector(-1000.0f, -1000.0f, -1000.0f);
	for (i = 0; i < p_cutter.m_numParts; i++) {
		if (parts[i].m_Count && (walks || !parts[i].m_Bone)) {
			total += parts[i].m_Area;
			min.Min(parts[i].m_Min);
			max.Max(parts[i].m_Max);
		}
	}
	while (p_cutter.m_numParts < c_maxRuled) {
		int enough = 0, biggest = -1, axis = 0;
		float most = 0.0f;
		for (i = 0; i < p_cutter.m_numParts; i++) {
			const sExtent& part = parts[i];
			if (!part.m_Count || (!walks && part.m_Bone)) {
				continue;
			}
			enough += part.m_Area > total * 0.008f;
			for (k = 0; k < 3; k++) {
				if (part.m_Area * part.Size(k) > most) {
					most = part.m_Area * part.Size(k);
					biggest = i;
					axis = k;
				}
			}
		}
		if (enough >= numSeeds || biggest < 0) {
			break;
		}
		sCut cut = {(short) biggest, (short) axis, parts[biggest].Middle(axis)};
		Divide(p_cutter, cut);
		Measure(p_cutter, biggest, parts[biggest]);
		Measure(p_cutter, p_cutter.m_numParts - 1, parts[p_cutter.m_numParts - 1]);
	}
	float keys[c_seeds], sizes[3] = {(max.x - min.x) * 0.5f, max.y - min.y, (max.z - min.z) * 0.5f};
	int taken[c_maxRuled];
	memset(taken, 0, sizeof(taken));
	for (k = 0; k < numSeeds; k++) {
		int next = -1;
		for (i = 0; i < p_cutter.m_numParts; i++) {
			if (parts[i].m_Count && (walks || !parts[i].m_Bone) && !taken[i] && (next < 0 || parts[i].m_Area > parts[next].m_Area)) {
				next = i;
			}
		}
		taken[next] = 1;
		seeds[k] = next;
		float x = parts[next].Middle(0) - (min.x + max.x) * 0.5f, z = parts[next].Middle(2) - (min.z + max.z) * 0.5f;
		keys[k] = (parts[next].Middle(1) - min.y) / sizes[1] + fabsf(x) / sizes[0] + fabsf(z) / sizes[2];
	}
	int under = -1; // the driver
	Vector seat = p_giant.m_Seat;
	for (k = 0; k < numSeeds; k++) {
		const sExtent& part = parts[seeds[k]];
		if (part.m_Min.x <= seat.x && part.m_Max.x >= seat.x && part.m_Min.z <= seat.z && part.m_Max.z >= seat.z && part.m_Min.y < seat.y
			&& (under < 0 || part.m_Max.y > parts[seeds[under]].m_Max.y) && part.Middle(1) < seat.y) {
			under = k;
		}
	}
	if (under >= 0) {
		keys[under] = -1.0f;
	}
	int framed[c_seeds], numLoose = 0;
	memset(framed, 0, sizeof(framed));
	for (k = 0; walks && k < numSeeds; k++) { // they are in the order of their size
		int first = 1;
		for (i = 0; i < k; i++) {
			first = first && parts[seeds[i]].m_Bone != parts[seeds[k]].m_Bone;
		}
		keys[k] -= first ? 10.0f : 0.0f;
	}
	for (p_numFrame = 0; p_numFrame < numFrame; p_numFrame++) {
		int next = -1;
		for (k = 0; k < numSeeds; k++) {
			if (!framed[k] && (next < 0 || keys[k] < keys[next])) {
				next = k;
			}
		}
		framed[next] = 1;
		p_frame[p_numFrame] = (short) seeds[next];
	}
	for (k = 0; k < numSeeds; k++) {
		if (framed[k]) {
			continue;
		}
		const sExtent& part = parts[seeds[k]];
		int quarter = (int) ((part.Middle(2) - min.z) / (max.z - min.z) * 3.999f), side = part.Middle(0) > (min.x + max.x) * 0.5f;
		sLoose& loose = p_loose[numLoose++];
		loose.m_Part = (short) seeds[k];
		loose.m_Limb = (char) ('A' + (walks ? part.m_Bone : quarter * 2 + side));
		loose.m_Tier = 1;
		for (i = 0; i < numSeeds; i++) {
			const sExtent& other = parts[seeds[i]];
			int its = (int) ((other.Middle(2) - min.z) / (max.z - min.z) * 3.999f) * 2 + (other.Middle(0) > (min.x + max.x) * 0.5f);
			loose.m_Tier += !framed[i] && (walks ? other.m_Bone == part.m_Bone : its == quarter * 2 + side) && (keys[i] < keys[k] || (keys[i] == keys[k] && i < k));
		}
	}
	free((void*) parts);
}

// p_whole: a machine in one piece, for its picture.
sSource& HoldSource(int p_kind, int p_whole)
{
	const sGiant& giant = Giant(p_kind);
	sSource*& held = p_whole ? s_pWhole[p_kind] : s_pSources[p_kind];
	if (!held) {
		held = (sSource*) calloc(1, sizeof(sSource));
	}
	sSource& source = *held;
	if (source.m_Users++) {
		return source;
	}
	int i;
	for (i = 0; i < c_joints; i++) {
		source.m_Axes[i] = -1;
	}
	source.m_pModel = cModel::Read(giant.m_Model, 0, 1, 0);
	sCutter cutter;
	memset((void*) &cutter, 0, sizeof(cutter));
	ReadFaces(source.m_pModel, cutter, source);
	sGiant ruled = giant;
	sLoose loose[c_ruled];
	short frame[c_ruled];
	if (giant.m_pChips) {
		MakeChips(giant, cutter, source);
	}
	else {
		if (giant.m_pMachine) {
			ReadMachine(*giant.m_pMachine, cutter, source);
		}
		FindParts(cutter);
	}
	if (giant.m_Bones) {
		LoadBones(giant, source);
		FindSoles(giant, cutter, source);
	}
	for (i = 0; i < giant.m_numCuts; i++) {
		Divide(cutter, giant.m_pCuts[i]);
	}
	if (giant.m_pWheels) {
		MarkWheels(giant, cutter, source);
	}
	if (!giant.m_pLoose) {
		CutByRule(giant, cutter, source, loose, frame, ruled.m_numFrame);
		ruled.m_pLoose = loose;
		ruled.m_pFrame = frame;
	}
	MeasureParts(cutter);
	Allot(ruled, cutter, source);
	if (p_whole) { // one chunk
		for (i = 0; i < cutter.m_numParts; i++) {
			cutter.m_pParts[i].m_Owner = cutter.m_pParts[i].m_Owner == c_gone ? c_gone : 0;
		}
		source.m_numChunks = source.m_numJoints = 1;
		source.m_Chunks[0].m_Joint = 0;
	}
	FillChunks(cutter, source);
	free((void*) cutter.m_pParts);
	free((void*) cutter.m_pFaces);
	return source;
}

void DropSource(int p_kind, int p_whole)
{
	sSource& source = *(p_whole ? s_pWhole : s_pSources)[p_kind];
	if (--source.m_Users) {
		return;
	}
	for (int c = 0; c < source.m_numChunks; c++) {
		for (int m = 0; m < source.m_Chunks[c].m_numMeshes; m++) {
			free((void*) source.m_Chunks[c].m_pMeshes[m].m_pPoints);
			free((void*) source.m_Chunks[c].m_pMeshes[m].m_pIndices);
		}
		free((void*) source.m_Chunks[c].m_pMeshes);
	}
	free(source.m_pClip);
	for (int r = c_rotors - 1; r >= 0; r--) {
		delete source.m_pRotors[r];
	}
	delete source.m_pModel;
	memset((void*) &source, 0, sizeof(source));
}

// --- the chunks' models

void SetBounds(cModel& p_model, const sChunk& p_chunk, float p_scale)
{
	cBoundingBox& box = *p_model.pBoundingBox;
	for (int i = 0; i < 8; i++) {
		box.Corners[i] = Vector(p_chunk.m_Half.x * (i & 2 ? p_scale : -p_scale), p_chunk.m_Half.y * (i & 1 ? -p_scale : p_scale),
			p_chunk.m_Half.z * (i & 4 ? p_scale : -p_scale));
	}
	box.Centre = Vector(0.0f, 0.0f, 0.0f);
	box.Radius = p_model.Radius = p_chunk.m_Radius * p_scale;
}

cModel* MakeModel(const sSource& p_source, const sChunk& p_chunk, float p_scale)
{
	cModel* model = new cModel;
	model->GlobalLight = p_source.m_pModel->GlobalLight;
	model->pBoundingBox = new cBoundingBox;
	SetBounds(*model, p_chunk, p_scale);
	model->pBoundingBox->CalculateCircular();
	model->SetNumGroups(1);
	model->pDetailLevels[0].MaxEdgeLength = p_source.m_pModel->pDetailLevels[0].MaxEdgeLength;
	model->pDetailLevels[0].NumRenderGroups = p_chunk.m_numMeshes;
	model->pDetailLevels[0].pRenderGroups = new cRenderGroup[p_chunk.m_numMeshes];
	for (int m = 0; m < p_chunk.m_numMeshes; m++) {
		const sMesh& mesh = p_chunk.m_pMeshes[m];
		const cRenderGroup& like = *mesh.m_pLike;
		cRenderGroup& group = model->pDetailLevels[0].pRenderGroups[m];
		group.Material = like.Material;
		group.TextureBlends = like.TextureBlends;
		group.pBumpData = 0;
		group.NumVertices = (unsigned short) mesh.m_numPoints;
		group.NumFaces = (unsigned short) (mesh.m_numIndices / 3);
		int flags = like.pVertexBuffer->GetFlags(), sets = like.pVertexBuffer->GetNumTextureCoords();
		cVertexBuffer* buffer = group.pVertexBuffer = gpRenderer->CreateVertexBuffer(flags, mesh.m_numPoints, sets, 1);
		if (!buffer) { // no room for more buffers: a part is missing
			model->pDetailLevels[0].NumRenderGroups = m;
			break;
		}
		if (buffer->Open(0, mesh.m_numPoints, 1, 0) == 1) {
			for (int v = 0; v < mesh.m_numPoints; v++) {
				const sPoint& point = mesh.m_pPoints[v];
				Vector at = point.m_Pos;
				at *= p_scale;
				buffer->SetVector(v, at);
				if (flags & 2) {
					buffer->SetNormal(v, point.m_Normal);
				}
				if (flags & 0x14) {
					memcpy((void*) buffer->GetColour(v), (const void*) &point.m_Colour, 4);
				}
				for (int s = 0; (flags & 8) && s < sets && s < 2; s++) {
					buffer->SetTextureCoord(v, s, point.m_UV[s]);
				}
			}
			buffer->Close(1);
		}
		cPrimitiveBuffer* indices = group.pPrimitiveBuffer = gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, mesh.m_numIndices);
		if (!indices) {
			model->pDetailLevels[0].NumRenderGroups = m;
			break;
		}
		if (indices->Open(0, mesh.m_numIndices, 1) == 1) {
			indices->AddIndices(mesh.m_pIndices, mesh.m_numIndices);
			indices->Close(1, 1);
		}
		gpRenderer->FinaliseRenderGroup(group);
	}
	return model;
}

// All chunks in their places, in one model: a menu has room for few.
cModel* MakePicture(const sSource& p_source, const sPlace* p_joints, float p_scale, Vector& p_middle)
{
	sMesh meshes[64];
	sChunk whole;
	memset((void*) meshes, 0, sizeof(meshes));
	memset((void*) &whole, 0, sizeof(whole));
	whole.m_pMeshes = meshes;
	Vector min, max;
	int seen = 0, c, m, i;
	for (c = 0; c < p_source.m_numChunks; c++) {
		const sChunk& chunk = p_source.m_Chunks[c];
		for (m = 0; m < chunk.m_numMeshes; m++) {
			const sMesh& from = chunk.m_pMeshes[m];
			for (i = 0; i < whole.m_numMeshes && meshes[i].m_pLike != from.m_pLike; i++) {
			}
			if (i == 64) {
				continue;
			}
			sMesh& to = meshes[i];
			if (i == whole.m_numMeshes) {
				whole.m_numMeshes++;
				to.m_pLike = from.m_pLike;
			}
			to.m_pPoints = (sPoint*) realloc((void*) to.m_pPoints, (to.m_numIndices + from.m_numIndices) * sizeof(sPoint));
			to.m_pIndices = (unsigned short*) realloc((void*) to.m_pIndices, (to.m_numIndices + from.m_numIndices) * sizeof(unsigned short));
			for (int k = 0; k < from.m_numIndices; k++) {
				if (k % 6 >= 3) {
					continue; // a back
				}
				sPoint point = from.m_pPoints[from.m_pIndices[k]];
				point.m_Pos += chunk.m_Middle;
				point.m_Pos = OnJoint(p_joints[chunk.m_Joint], point.m_Pos, 1.0f).m_Pos;
				Turn(point.m_Normal, p_joints[chunk.m_Joint].m_Rot);
				if (!seen++) {
					min = max = point.m_Pos;
				}
				min.Min(point.m_Pos);
				max.Max(point.m_Pos);
				AddPoint(to, point);
			}
		}
	}
	p_middle = Mix(min, max, 0.5f);
	whole.m_Half = max;
	whole.m_Half -= p_middle;
	whole.m_Radius = whole.m_Half.GetLength();
	for (m = 0; m < whole.m_numMeshes; m++) {
		for (i = 0; i < meshes[m].m_numPoints; i++) {
			meshes[m].m_pPoints[i].m_Pos -= p_middle;
		}
	}
	cModel* model = MakeModel(p_source, whole, p_scale);
	for (m = 0; m < whole.m_numMeshes; m++) {
		free((void*) meshes[m].m_pPoints);
		free((void*) meshes[m].m_pIndices);
	}
	p_middle.x = p_middle.z = 0.0f; // the picture's own middle
	p_middle *= p_scale;
	return model;
}

void MakeModels(const sSource& p_source, float p_scale, cModel** p_models)
{
	for (int c = 0; c < p_source.m_numChunks; c++) {
		p_models[c] = MakeModel(p_source, p_source.m_Chunks[c], p_scale);
	}
}

void FreeModels(const sSource& p_source, cModel** p_models)
{
	for (int c = p_source.m_numChunks - 1; c >= 0; c--) {
		delete p_models[c];
		p_models[c] = 0;
	}
}

int Hangs(const sGiant& p_giant)
{
	return p_giant.m_pMachine && !p_giant.m_pMachine->m_numWheels;
}

// The size at which the buffers were filled last is no part of a snapshot, as they are none.
void Resize(sVehicle& p_vehicle)
{
	float& filled = SubFrame::Kept((int) (&p_vehicle - s_Vehicles));
	if (filled == p_vehicle.m_Size) {
		return;
	}
	filled = p_vehicle.m_Size;
	const sSource& source = *s_pSources[p_vehicle.m_Kind];
	float scale = Giant(p_vehicle.m_Kind).m_Scale * p_vehicle.m_Size;
	for (int c = 0; c < source.m_numChunks; c++) {
		const sChunk& chunk = source.m_Chunks[c];
		cModel* model = p_vehicle.m_pModels[c];
		SetBounds(*model, chunk, scale);
		for (int m = 0; m < model->pDetailLevels[0].NumRenderGroups; m++) {
			const sMesh& mesh = chunk.m_pMeshes[m];
			cVertexBuffer* buffer = model->pDetailLevels[0].pRenderGroups[m].pVertexBuffer;
			if (buffer->Open(0, mesh.m_numPoints, 1, 0) == 1) {
				for (int v = 0; v < mesh.m_numPoints; v++) {
					Vector at = mesh.m_pPoints[v].m_Pos;
					at *= scale;
					buffer->SetVector(v, at);
				}
				buffer->Close(1);
			}
		}
	}
}

// --- the joints

float Bend(float p_from, float p_to, float p_part)
{
	return p_from + (p_to - p_from) * p_part;
}

// The clip at a frame, its legs' swing p_swing times as wide; the lowest sole on the height 0. -> how high each foot is.
void Walk(const sGiant& p_giant, const sSource& p_source, float p_frame, float p_swing, float p_scale, sPlace* p_joints, float* p_feet)
{
	int first = (int) p_frame, j;
	float part = p_frame - (float) first;
	first %= p_source.m_numFrames;
	int next = (first + 1) % p_source.m_numFrames;
	const Quaternion *from = Turns(p_source, first), *to = Turns(p_source, next);
	const Vector &here = Origin(p_source, first), &there = Origin(p_source, next);
	for (j = 0; j < p_source.m_numJoints; j++) {
		float sign = from[j].V.Dot(to[j].V) + from[j].R * to[j].R < 0.0f ? -1.0f : 1.0f;
		Quaternion turn;
		turn.V = from[j].V;
		turn.V *= 1.0f - part;
		turn.V.AddScaled(to[j].V, part * sign);
		turn.R = from[j].R * (1.0f - part) + to[j].R * part * sign;
		turn.Normalise();
		if (p_giant.m_Legs >> j & 1) {
			// What the clip turns it by from its mean turn, p_swing times.
			Quaternion swing;
			swing.SetConjugate(p_source.m_Straight[j]);
			swing *= turn;
			if (swing.R < 0.0f) {
				swing.V *= -1.0f;
				swing.R = -swing.R;
			}
			swing.V *= p_swing;
			turn = p_source.m_Straight[j];
			turn *= swing;
			turn.Normalise();
		}
		sPlace& joint = p_joints[j];
		if (!j) {
			joint.m_Pos = Vector(Bend(here.x, there.x, part), Bend(here.y, there.y, part), 0.0f);
			joint.m_Pos *= p_scale;
			joint.m_Rot = turn;
			if (p_giant.m_Turned) {
				joint.m_Pos.x = -joint.m_Pos.x;
				Quaternion about(Vector(0.0f, 1.0f, 0.0f), 0.0f);
				about *= turn;
				joint.m_Rot = about;
			}
			continue;
		}
		joint = OnJoint(p_joints[p_source.m_Parents[j]], p_source.m_Offsets[j], p_scale);
		joint.m_Rot *= turn;
		joint.m_Rot.Normalise();
	}
	float lowest = 0.0f;
	int f;
	for (f = 0; f < p_source.m_numFeet; f++) {
		for (int s = 0; s < c_soles; s++) {
			float y = OnJoint(p_joints[p_source.m_FootJoints[f]], p_source.m_Soles[f][s], p_scale).m_Pos.y;
			p_feet[f] = !s || y < p_feet[f] ? y : p_feet[f];
		}
		lowest = !f || p_feet[f] < lowest ? p_feet[f] : lowest;
	}
	if (p_giant.m_Hops) {
		lowest -= Clamp(Bend(here.y, there.y, part) * p_swing, 0.0f, 10.0f) * p_scale;
	}
	for (f = 0; f < p_source.m_numFeet; f++) {
		p_feet[f] -= lowest;
	}
	for (j = 0; j < p_source.m_numJoints; j++) {
		p_joints[j].m_Pos.y -= lowest;
	}
}

// On wheels: they turn, and the two in front steer.
void Roll(const sSource& p_source, float p_spin, float p_steer, float p_rotors, float p_scale, sPlace* p_joints)
{
	for (int j = 0; j < p_source.m_numJoints; j++) {
		p_joints[j].m_Pos = p_source.m_Binds[j].m_Pos;
		p_joints[j].m_Pos.y -= p_source.m_Bottom;
		p_joints[j].m_Pos *= p_scale;
		p_joints[j].m_Rot = c_level;
		if (p_source.m_Axes[j] >= 0) {
			float half = sinf(p_rotors * 0.5f);
			p_joints[j].m_Rot = Quaternion(Vector(p_source.m_Axes[j] == 0 ? half : 0.0f, p_source.m_Axes[j] == 1 ? half : 0.0f,
				p_source.m_Axes[j] == 2 ? half : 0.0f), cosf(p_rotors * 0.5f));
		}
		else if (j) {
			float steer = p_source.m_Steers >> j & 1 ? p_steer * 0.5f : 0.0f;
			p_joints[j].m_Rot = Quaternion(Vector(0.0f, sinf(steer), 0.0f), cosf(steer));
			p_joints[j].m_Rot *= Quaternion(Vector(sinf(p_spin * 0.5f), 0.0f, 0.0f), cosf(p_spin * 0.5f));
		}
	}
}

// Every chunk of the frame to its place in the world.
void PlaceFrame(sVehicle& p_vehicle, int p_track)
{
	const sSource& source = *s_pSources[p_vehicle.m_Kind];
	int loose = Giant(p_vehicle.m_Kind).m_numLoose;
	float scale = Giant(p_vehicle.m_Kind).m_Scale * p_vehicle.m_Size;
	for (int i = 0; i + loose < source.m_numChunks; i++) {
		sPlace& place = p_vehicle.m_FramePlaces[i];
		if (p_track) {
			SubFrame::Track(&place.m_Pos.x, 3, 8.0f);
			SubFrame::TrackRotation(&place.m_Rot.V.x);
		}
		const sChunk& chunk = source.m_Chunks[i + loose];
		place = OnJoint(p_vehicle.m_Joints[chunk.m_Joint], chunk.m_Middle, scale);
		InWorld(p_vehicle.m_pCar, place);
	}
}

void Sound(sVehicle& p_vehicle, int p_which, float p_volume)
{
	cSoundVoice* sound = p_vehicle.m_pSounds[p_which];
	if (sound) {
		sound->SetVol(p_volume, p_volume);
		sound->SetPitch(1.0f + (1.0f - p_vehicle.m_Size) * 0.6f); // the smaller, the higher
		sound->StartSound();
	}
}

// --- the boulder on the road

// How far below its middle a boulder reaches, straight down p_up. p_chips: a bit for each one that it has; else it is the core.
float Reach(const sSource& p_source, const Vector& p_up, unsigned int p_chips, float p_core)
{
	float most = 0.0f;
	for (int i = 0; i < p_source.m_numCorners; i++) {
		float down = -p_source.m_Corners[i].Dot(p_up) * (p_source.m_CornerChips[i] & p_chips ? 1.0f : p_core);
		most = down > most ? down : most;
	}
	return most;
}

// How far its surface is from its middle, along p_way (of length 1).
float Surface(const sGiant& p_giant, const sSource& p_source, const Vector& p_way, unsigned int p_chips)
{
	float most = 0.0f;
	for (int f = 0; f < p_source.m_numFaces; f++) {
		const Vector* p = p_source.m_Faces[f];
		Vector u = p[1], v = p[2], across, n;
		u -= p[0];
		v -= p[0];
		across.Cross(p_way, v);
		float size = u.Dot(across);
		if (fabsf(size) < 0.0001f) {
			continue;
		}
		Vector from = p[0];
		from *= -1.0f; // the way starts in the middle
		float a = from.Dot(across) / size;
		n.Cross(from, u);
		float b = p_way.Dot(n) / size, out = v.Dot(n) / size;
		if (a >= -0.001f && b >= -0.001f && a + b <= 1.002f) {
			out *= p_chips >> p_giant.m_pChips[f] & 1 ? 1.0f : p_giant.m_Core;
			most = out > most ? out : most;
		}
	}
	return most > 0.0f ? most : p_source.m_Bottom;
}

// Its middle's height, its top and its driver's, for the turn that it has.
void SetOnGround(sVehicle& p_vehicle, float p_smooth, float p_part)
{
	const sGiant& giant = Giant(p_vehicle.m_Kind);
	const sSource& source = *s_pSources[p_vehicle.m_Kind];
	cLegoCarBrick** bricks = p_vehicle.m_pCar->m_pBrickManager->m_ppBricks;
	unsigned int chips = 0;
	float left = 0.0f;
	for (int i = 0; i < giant.m_numLoose; i++) {
		if (bricks[i]->m_State & 1) {
			chips |= 1u << i;
			left += 1.0f / (float) giant.m_numLoose;
		}
	}
	float mean = source.m_Bottom * (giant.m_Core + (1.0f - giant.m_Core) * left);
	Vector up(0.0f, 1.0f, 0.0f), stand = p_vehicle.m_Stand;
	Back(up, p_vehicle.m_Rolled);
	Back(stand, p_vehicle.m_Rolled);
	p_vehicle.m_Under = Towards(p_vehicle.m_Under, Bend(Reach(source, up, chips, giant.m_Core), mean, p_smooth) * giant.m_Scale, p_part);
	p_vehicle.m_Over = Towards(p_vehicle.m_Over, Bend(Surface(giant, source, stand, chips), mean, p_smooth) * giant.m_Scale, p_part);
}

void Tumble(sVehicle& p_vehicle, int p_ground, float p_time)
{
	cLegoCar* car = p_vehicle.m_pCar;
	const sSource& source = *s_pSources[p_vehicle.m_Kind];
	Vector vel = car->GetVel(), up;
	const Matrix& m = *car->GetRotationMat();
	m.Column(1, up);
	float yaw = car->GetMobilePhysics()->w.Dot(up);
	vel.TransposedMatMul(m);
	float speed = sqrtf(vel.x * vel.x + vel.z * vel.z), forward = vel.z, fast = Clamp(speed / 22.0f, 0.0f, 1.0f);

	// It rolls the way it goes, whichever that is.
	float angle = speed * p_time / (source.m_Bottom * Giant(p_vehicle.m_Kind).m_Scale);
	if (angle > 0.0001f) {
		float part = sinf(angle * 0.5f) / speed;
		Quaternion turned(Vector(vel.z * part, 0.0f, -vel.x * part), cosf(angle * 0.5f));
		turned *= p_vehicle.m_Rolled;
		turned.Normalise();
		p_vehicle.m_Rolled = turned;
	}
	p_vehicle.m_Knock += angle;
	if (p_vehicle.m_Knock > 2.4f) { // it is no ball
		p_vehicle.m_Knock -= 2.4f;
		if (p_ground && speed > 2.0f) {
			Sound(p_vehicle, LiftSound, Clamp(0.1f + speed * 0.006f, 0.0f, 0.3f));
			const sPhysicalSurfaceProps& surface = car->m_pRacer->m_Surface;
			if (surface.m_EffectScale >= 0.1f) {
				Vector at = *car->GetPosition();
				at.AddScaled(up, c_groundY);
				gpLegoCollisionEffects->SpawnSparks(&at, 12.0f + speed * 0.5f, surface.m_Colour, surface.m_EffectScale);
			}
		}
	}

	// Its driver: half way between the road's upright and the world's, leaning into speed and turns, and never quite still.
	float gain = (forward - p_vehicle.m_Speed) / (p_time > 0.001f ? p_time : 1.0f / 30.0f);
	p_vehicle.m_Speed = forward;
	p_vehicle.m_Frame = fmodf(p_vehicle.m_Frame + p_time * 2.6f, 2.0f * g_pi);
	float sway = 0.05f + 0.05f * (1.0f - fast);
	p_vehicle.m_Lean = Towards(p_vehicle.m_Lean, Clamp(gain * 0.008f, -0.25f, 0.25f) + Clamp(forward * 0.004f, -0.1f, 0.14f)
		+ sinf(p_vehicle.m_Frame) * sway * 0.6f, p_time * 6.0f);
	p_vehicle.m_Roll = Towards(p_vehicle.m_Roll, Clamp(yaw * forward * 0.007f, -0.3f, 0.3f)
		+ cosf(p_vehicle.m_Frame) * sway, p_time * 6.0f);
	p_vehicle.m_Facing = Towards(p_vehicle.m_Facing, Clamp(yaw * 0.35f, -0.6f, 0.6f), p_time * 6.0f);
	Vector stand(m.m[1][0], m.m[1][1], m.m[1][2]); // the world's upright, in the car's frame
	stand = stand.y > 0.3f ? Mix(Vector(0.0f, 1.0f, 0.0f), stand, 0.5f) : Vector(0.0f, 1.0f, 0.0f);
	stand.x += p_vehicle.m_Roll;
	stand.z += p_vehicle.m_Lean;
	stand *= 1.0f / stand.GetLength();
	p_vehicle.m_Stand = stand;

	// His feet go with the top of the boulder: forwards when it rolls forwards, so he runs backwards. Turning is shuffling.
	float turning = fabsf(yaw) * 1.5f, going = fabsf(forward) > turning ? fabsf(forward) : turning;
	p_vehicle.m_Running = Clamp(p_vehicle.m_Running + (going > 0.7f ? p_time * 6.0f : p_time * -3.0f), 0.0f, 1.0f);
	float pace = Clamp(going / 3.6f, 0.3f, 3.4f);
	p_vehicle.m_Pace = forward > -0.3f ? -pace : pace;
	int flails = !p_ground || p_vehicle.m_HitAge < 0.5f;
	p_vehicle.m_Flail = Clamp(p_vehicle.m_Flail + (flails ? p_time * 5.0f : p_time * -3.0f), 0.0f, 0.75f);
	p_vehicle.m_Rumble = Towards(p_vehicle.m_Rumble, p_ground ? Clamp((speed - 0.5f) * 0.03f, 0.0f, 0.75f) : 0.0f, p_time * 9.0f);
	SetOnGround(p_vehicle, fast * 0.7f, 0.6f);
}

void Pose(sVehicle& p_vehicle, const Quaternion& p_turn, float* p_feet)
{
	const sGiant& giant = Giant(p_vehicle.m_Kind);
	const sSource& source = *s_pSources[p_vehicle.m_Kind];
	float scale = giant.m_Scale * p_vehicle.m_Size;
	if (giant.m_pChips) {
		p_vehicle.m_Joints[0].m_Pos = Vector(0.0f, p_vehicle.m_Under, 0.0f);
		p_vehicle.m_Joints[0].m_Rot = p_vehicle.m_Rolled;
	}
	else if (giant.m_Bones) {
		Walk(giant, source, p_vehicle.m_Frame, p_vehicle.m_Swing, scale, p_vehicle.m_Joints, p_feet);
	}
	else {
		Roll(source, p_vehicle.m_Spin, p_vehicle.m_Steer, p_vehicle.m_Rotors, scale, p_vehicle.m_Joints);
	}
	Vector base(0.0f, c_groundY, giant.m_Ahead * p_vehicle.m_Size);
	if (Hangs(giant)) {
		base.y += giant.m_pMachine->m_Hover + sinf(p_vehicle.m_Hang) * 0.06f;
	}
	for (int j = 0; j < source.m_numJoints; j++) {
		sPlace& joint = p_vehicle.m_Joints[j];
		Turn(joint.m_Pos, p_turn);
		joint.m_Pos += base;
		Quaternion rot = p_turn;
		rot *= joint.m_Rot;
		joint.m_Rot = rot;
	}
}

void Reset(sVehicle& p_vehicle)
{
	int i;
	p_vehicle.m_Size = 1.0f;
	p_vehicle.m_Wait = 0.0f;
	p_vehicle.m_Ray = 0;
	for (i = 0; i < c_rays; i++) {
		p_vehicle.m_Fits[i] = 1.0f;
	}
	p_vehicle.m_Frame = p_vehicle.m_Running = p_vehicle.m_Swing = p_vehicle.m_Lean = p_vehicle.m_Roll = p_vehicle.m_Speed = 0.0f;
	p_vehicle.m_Rotors = p_vehicle.m_Hang = p_vehicle.m_Air = p_vehicle.m_Spin = p_vehicle.m_Steer = 0.0f;
	p_vehicle.m_HitAge = 100.0f;
	p_vehicle.m_Rolled = c_level;
	p_vehicle.m_Stand = Vector(0.0f, 1.0f, 0.0f);
	p_vehicle.m_Knock = p_vehicle.m_Rumble = p_vehicle.m_Pace = p_vehicle.m_Flail = p_vehicle.m_Facing = 0.0f;
	p_vehicle.m_Hips = c_hips;
	if (IsBoulder(p_vehicle.m_Kind)) {
		SetOnGround(p_vehicle, 0.0f, 1.0f);
	}
	for (i = 0; i < c_feet; i++) {
		p_vehicle.m_Down[i] = 1;
	}
	float feet[c_feet];
	Pose(p_vehicle, c_level, feet);
	PlaceFrame(p_vehicle, 0);
}

// How far away the camera is at this size, of its distance at full size.
float CameraSize(float p_size)
{
	return 0.2f + 0.8f * p_size;
}

int IsClear(const Vector& p_from, const Vector& p_way)
{
	Vector end = p_from;
	end += p_way;
	end.x += 0.02f; // the collision grid is walked along a line, not a point
	end.z += 0.01f;
	cCollisionInfo hit;
	return !pCollisionSystem->RayIntersect(p_from, end, hit);
}

// The biggest size at which nothing is in the way over p_at, which is p_up over the road.
float FitUnder(const sGiant& p_giant, const Vector& p_at, float p_up)
{
	for (int i = 0; i < c_numSizes - 1; i++) {
		float length = p_giant.m_Top * c_sizes[i] - p_up;
		if (length < 0.5f || IsClear(p_at, Vector(0.0f, length, 0.0f))) {
			return c_sizes[i];
		}
	}
	return c_sizes[c_numSizes - 1];
}

// The biggest size at which nothing is between the car and the camera, which stands about here.
float FitCamera(const sGiant& p_giant, const Vector& p_at, const Vector& p_ahead)
{
	for (int i = 0; i < c_numSizes - 1; i++) {
		float size = p_giant.m_Top * CameraSize(c_sizes[i]);
		if (IsClear(p_at, Vector(p_ahead.x * size * -0.9f, size * 1.1f, p_ahead.z * size * -0.9f))) {
			return c_sizes[i];
		}
	}
	return c_sizes[c_numSizes - 1];
}

// One ray a tick: up over the middle, ahead, and to both sides, and back to the camera.
void Fit(sVehicle& p_vehicle, float p_forward, float p_time)
{
	const sGiant& giant = Giant(p_vehicle.m_Kind);
	if (giant.m_Top <= 0.0f) {
		return;
	}
	cLegoCar* car = p_vehicle.m_pCar;
	const Matrix& m = *car->GetRotationMat();
	Vector side, ahead, at = *car->GetPosition();
	m.Column(0, side);
	m.Column(2, ahead);
	int ray = p_vehicle.m_Ray;
	p_vehicle.m_Ray = (ray + 1) % c_rays;
	float up = 3.0f;
	if (ray == 1) {
		float reach = 6.0f + Clamp(p_forward * 0.6f, 0.0f, 30.0f);
		at.AddScaled(ahead, reach);
		up += reach * 0.12f;
	}
	else if (ray == 2 || ray == 3) {
		at.AddScaled(side, (ray == 2 ? giant.m_Side : -giant.m_Side) * p_vehicle.m_Size);
	}
	at.y += up + c_groundY;
	p_vehicle.m_Fits[ray] = ray == 4 ? FitCamera(giant, at, ahead) : FitUnder(giant, at, up);
	float goal = 1.0f;
	for (int i = 0; i < c_rays; i++) {
		goal = p_vehicle.m_Fits[i] < goal ? p_vehicle.m_Fits[i] : goal;
	}
	SubFrame::Track(&p_vehicle.m_Size, 1);
	p_vehicle.m_Wait -= p_time;
	if (goal < p_vehicle.m_Size) {
		p_vehicle.m_Wait = 0.6f;
		float size = p_vehicle.m_Size - p_time * 2.0f;
		p_vehicle.m_Size = size > goal ? size : goal;
	}
	else if (p_vehicle.m_Wait <= 0.0f) {
		float size = p_vehicle.m_Size + p_time * 0.4f;
		p_vehicle.m_Size = size < goal ? size : goal;
	}
}

void DrawFrame(sVehicle& p_vehicle)
{
	cLegoCar* car = p_vehicle.m_pCar;
	cRenderObject* body = car->pRenderObject;
	const sGiant& giant = Giant(p_vehicle.m_Kind);
	cRenderObject* shadow = p_vehicle.m_pShadow;
	shadow->pModel->pShadowFaceInfo->Width = giant.m_ShadowWidth * p_vehicle.m_Size;
	shadow->pModel->pShadowFaceInfo->Length = giant.m_ShadowLength * p_vehicle.m_Size;
	shadow->SetPosition(body->Pos);
	shadow->SetOrientation(body->Rot);
	shadow->Dist = gpCurrentCamera->GetZOrder(&body->Pos); // not body->Dist: that is set when an object is drawn, and the car is not
	shadow->RenderShadow();
	if (car->m_FadeValue >= 1.0f) {
		return;
	}
	for (int i = 0; i + giant.m_numLoose < s_pSources[p_vehicle.m_Kind]->m_numChunks; i++) {
		cRenderObject* piece = p_vehicle.m_pFrame[i];
		piece->SetPosition(p_vehicle.m_FramePlaces[i].m_Pos);
		piece->SetOrientation(p_vehicle.m_FramePlaces[i].m_Rot);
		// The shield, the tornado and stealth act on the car's own instance: the frame follows it.
		piece->MaterialIndex = body->MaterialIndex;
		piece->TextureBlend = body->TextureBlend;
		piece->RenderProperties = body->RenderProperties;
		piece->OverrideType = body->OverrideType;
		// As cObject::IsVisible does it for a brick. Nothing has asked it about the car.
		float radius = piece->pModel->Radius, dist = gpCurrentCamera->GetZOrder(&piece->Pos), front = dist - radius;
		if (dist + radius <= 0.1f || !(front < piece->GetFadeBack()) || !gpCurrentCamera->IsSphereVisible(&piece->Pos, radius)) {
			continue;
		}
		piece->Dist = dist;
		float fade = front > piece->GetFadeFront() ? (front - piece->Near) * piece->GetFadeScalar() : 0.0f;
		piece->SetFade(car->m_FadeValue > 0.0f ? car->m_FadeValue : fade);
		piece->Render();
	}
}

// A chunk on the road collides as the small brick that every loose brick is: it is drawn higher, so that it lies on the road.
void LiftLoose(sVehicle& p_vehicle, int p_index, cLegoCarBrick* p_brick)
{
	cRenderObject* drawn = p_brick->pRenderObject;
	if (drawn->Pos.y == p_vehicle.m_Lifts[p_index]) {
		return; // of the other half of a split screen
	}
	const sChunk& chunk = s_pSources[p_vehicle.m_Kind]->m_Chunks[p_index];
	Matrix m;
	m = drawn->Rot;
	float half = fabsf(m.m[1][0]) * chunk.m_Half.x + fabsf(m.m[1][1]) * chunk.m_Half.y + fabsf(m.m[1][2]) * chunk.m_Half.z;
	half = half * Giant(p_vehicle.m_Kind).m_Scale * p_vehicle.m_Size - 0.25f;
	if (half > 0.0f) {
		drawn->Pos.y += half * Clamp(p_brick->m_LooseTime * 1.5f, 0.0f, 1.0f);
	}
	p_vehicle.m_Lifts[p_index] = drawn->Pos.y;
}
} // namespace

const char* PlusChop::Name(int p_kind)
{
	return Giant(p_kind).m_Name;
}

const char* PlusChop::Title(int p_kind)
{
	return Giant(p_kind).m_Title;
}

sBrickCreationWrapper* PlusChop::Set(int p_kind)
{
	const sGiant& giant = Giant(p_kind);
	if (s_pSets[p_kind]) {
		return s_pSets[p_kind];
	}
	sBrickCreationWrapper* set = s_pSets[p_kind] = (sBrickCreationWrapper*) calloc(1, sizeof(sBrickCreationWrapper));
	set->ActiveBricks = giant.m_numLoose + 1;
	set->VersionNumber = 0x13;
	set->ChassisIndex = c_chassisBrick;
	set->CarMinBound = Vector(-1.6f, 0.0f, giant.m_CamLength * -0.5f);
	set->CarMaxBound = Vector(1.6f, 3.0f, giant.m_CamLength * 0.5f);
	// Never seen: what the car weighs, and its collision box. Small bricks in three layers of twelve.
	for (int i = 0; i < giant.m_numLoose; i++) {
		set->BrickData[i].UniqueID = 116; // 2x2
		set->BrickData[i].Position = Vector((float) (i % 3 - 1) * 0.8f, 0.5f + (float) (i / 12) * 0.5f, ((float) (i / 3 % 4) - 1.5f) * 0.8f);
		if (giant.m_pChips) { // as wide as it is long
			set->BrickData[i].Position = Vector((float) (i % 3 - 1) * 1.2f, 0.5f + (float) (i / 12) * 1.6f, ((float) (i / 3 % 4) - 1.5f) * 0.8f);
		}
		if (giant.m_pMachine) { // as wide and long as it is, within what goes where cars go
			float side = Clamp((giant.m_ShadowWidth - 0.8f) * 0.5f, 0.6f, 1.2f), along = Clamp((giant.m_ShadowLength - 0.8f) / 3.0f, 0.7f, 1.6f);
			set->BrickData[i].Position = Vector((float) (i % 3 - 1) * side, 0.5f + (float) (i / 12) * 0.5f, ((float) (i / 3 % 4) - 1.5f) * along);
		}
	}
	// The mark: no builder puts the chassis off its place.
	set->BrickData[giant.m_numLoose].UniqueID = c_chassisBrick;
	set->BrickData[giant.m_numLoose].Position = Vector(0.25f, 0.375f, p_kind < c_giants ? 0.125f * (float) p_kind : 0.0078125f * (float) p_kind);
	return set;
}

int PlusChop::KindOf(const sBrickCreationWrapper& p_set)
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

int PlusChop::Tall(const sBrickCreationWrapper& p_set)
{
	int kind = KindOf(p_set);
	return kind >= 0 && Giant(kind).m_Top > 0.0f;
}

int PlusChop::Picture(int p_kind, int p_index, cModel*& p_model, Vector& p_pos, Quaternion& p_rot)
{
	if (p_index || !s_pPictures[p_kind]) {
		return 0;
	}
	p_model = s_pPictures[p_kind];
	p_pos = s_PictureMiddles[p_kind];
	p_rot = c_level;
	return 1;
}

void PlusChop::HoldPictures()
{
	if (s_Holders++) {
		return;
	}
	for (int k = 0; k < c_kinds; k++) {
		const sGiant& giant = Giant(k);
		const sSource& source = HoldSource(k, giant.m_pMachine != 0);
		sPlace joints[c_joints];
		float feet[c_feet];
		if (giant.m_pChips) {
			joints[0].m_Pos = Vector(0.0f, Reach(source, Vector(0.0f, 1.0f, 0.0f), ~0u, 1.0f), 0.0f);
			joints[0].m_Rot = c_level;
		}
		else if (giant.m_Bones) {
			Walk(giant, source, 0.0f, 0.5f, 1.0f, joints, feet);
		}
		else {
			Roll(source, 0.0f, 0.0f, 0.0f, 1.0f, joints);
		}
		s_pPictures[k] = MakePicture(source, joints, giant.m_MenuScale, s_PictureMiddles[k]);
		s_PictureMiddles[k].y += 0.3f;
	}
}

void PlusChop::ReleasePictures()
{
	if (--s_Holders) {
		return;
	}
	for (int k = c_kinds - 1; k >= 0; k--) {
		delete s_pPictures[k];
		s_pPictures[k] = 0;
		DropSource(k, Giant(k).m_pMachine != 0);
	}
}

void PlusChop::Load(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle) {
		Reset(*vehicle); // the race starts again
		return;
	}
	int kind = KindOf(*p_car->m_pBricks), i;
	for (i = 0; kind >= 0 && i < c_vehicles && !vehicle; i++) {
		if (!s_Vehicles[i].m_pCar) {
			vehicle = &s_Vehicles[i];
		}
	}
	if (!vehicle) {
		return;
	}
	const sGiant& giant = Giant(kind);
	const sSource& source = HoldSource(kind, 0);
	vehicle->m_pCar = p_car;
	vehicle->m_Kind = kind;
	Count++;
	MakeModels(source, giant.m_Scale, vehicle->m_pModels);
	SubFrame::Kept((int) (vehicle - s_Vehicles)) = 1.0f;
	for (i = 0; i < giant.m_numLoose; i++) {
		p_car->m_pBrickManager->m_ppBricks[i]->pRenderObject->pModel = vehicle->m_pModels[i];
	}
	Vector origin(0.0f, 0.0f, 0.0f);
	for (i = 0; i + giant.m_numLoose < source.m_numChunks; i++) {
		vehicle->m_pFrame[i] = new cRenderObject(p_car, sFileName(""), &origin, &c_level, 0);
		vehicle->m_pFrame[i]->pModel = vehicle->m_pModels[i + giant.m_numLoose];
	}
	cRenderObject* shadow = vehicle->m_pShadow = new cRenderObject(p_car, sFileName(""), &origin, &c_level, 1);
	cModel* nothing = shadow->pModel = new cModel;
	nothing->pBoundingBox = new cBoundingBox;
	SetBounds(*nothing, source.m_Chunks[0], giant.m_Scale);
	shadow->SetShadowable(1, (char*) "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
	nothing->pShadowFaceInfo->SetNoOffset();
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (i = 0; i < c_sounds; i++) {
		if (!giant.m_Sounds[i]) {
			continue;
		}
		String24 name(giant.m_pChips ? c_rockNames[i] : c_soundNames[i]);
		sInitSoundEffect desc(name, sFileName(giant.m_Sounds[i]), p_car->GetName());
		sound->SfxAddSound(&desc, p_car, 0);
		vehicle->m_pSounds[i] = sound->SfxGetSound(p_car, &name);
		vehicle->m_pSounds[i]->SetVol(0.5f, 0.5f);
		vehicle->m_pSounds[i]->SetPitch(1.0f);
		vehicle->m_pSounds[i]->SetFlags(giant.m_pChips && !i ? 0x5c0 : 0x180);
		vehicle->m_pSounds[i]->StopSound();
	}
	Reset(*vehicle);
}

void PlusChop::Unload(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return;
	}
	const sGiant& giant = Giant(vehicle->m_Kind);
	const sSource& source = *s_pSources[vehicle->m_Kind];
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	int i;
	for (i = c_sounds - 1; i >= 0; i--) {
		if (vehicle->m_pSounds[i]) {
			sound->SfxRemoveSound(vehicle->m_pSounds[i]);
		}
	}
	for (i = 0; i + giant.m_numLoose < source.m_numChunks; i++) {
		vehicle->m_pFrame[i]->pModel = 0;
		delete vehicle->m_pFrame[i];
	}
	vehicle->m_pShadow->SetShadowable(0, 0, 1);
	vehicle->m_pShadow->ShutDown();
	delete vehicle->m_pShadow;
	cLegoUniqueBlocks* list = gTheGameManager.pUniqueBlocksManager;
	for (i = 0; i < giant.m_numLoose; i++) {
		cLegoCarBrick* brick = p_car->m_pBrickManager->m_ppBricks[i];
		brick->pRenderObject->pModel = list->GetUniqueModel(p_car->m_pBricks->BrickData[i].UniqueID, 0); // the brick list's again
	}
	FreeModels(source, vehicle->m_pModels);
	DropSource(vehicle->m_Kind, 0);
	memset((void*) vehicle, 0, sizeof(*vehicle));
	Count--;
}

int PlusChop::Engine(const sBrickCreationWrapper& p_set, int p_engine)
{
	int kind = KindOf(p_set);
	return kind >= 0 && Giant(kind).m_pMachine ? Giant(kind).m_pMachine->m_Engine : p_engine;
}

int PlusChop::Hovers(const cLegoCar* p_car)
{
	int kind = KindOf(p_car);
	return kind >= 0 && Hangs(Giant(kind));
}

int PlusChop::KindOf(const cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	return vehicle ? vehicle->m_Kind : -1;
}

int PlusChop::Walks(const cLegoCar* p_car)
{
	int kind = KindOf(p_car);
	return kind >= 0 && !Giant(kind).m_pWheels && !Giant(kind).m_pMachine;
}

void PlusChop::Update(cLegoCar* p_car, float p_time)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return;
	}
	const sGiant& giant = Giant(vehicle->m_Kind);
	const sSource& source = *s_pSources[vehicle->m_Kind];
	cLegoRacer* racer = p_car->m_pRacer;
	const Matrix& m = *p_car->GetRotationMat();
	Vector up, ahead, vel = p_car->GetVel();
	m.Column(1, up);
	m.Column(2, ahead);
	Vector flat = vel;
	flat.AddScaled(up, -vel.Dot(up));
	float speed = flat.GetLength(), forward = vel.Dot(ahead), yaw = p_car->GetMobilePhysics()->w.Dot(up);
	vehicle->m_HitAge += p_time;
	vehicle->m_Air = p_car->m_WheelsOnGround > 0 ? 0.0f : vehicle->m_Air + p_time;
	int ground = vehicle->m_Air < 0.15f, f;
	Fit(*vehicle, forward, p_time);

	Quaternion turn = c_level;
	float feet[c_feet] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (giant.m_pChips) {
		Tumble(*vehicle, ground, p_time);
	}
	else if (giant.m_Bones) {
		// Stand or walk, the feet as fast as the ground goes by; turning on the spot is walking too.
		float turning = fabsf(yaw) * giant.m_Side * vehicle->m_Size * 0.5f, going = speed > turning ? speed : turning;
		vehicle->m_Running = Clamp(vehicle->m_Running + (going > 1.0f ? p_time * 4.0f : p_time * -2.0f), 0.0f, 1.0f);
		float fast = Clamp(speed / 30.0f, 0.0f, 1.0f);
		vehicle->m_Swing = vehicle->m_Running * (1.0f + (giant.m_Swing - 1.0f) * fast);
		float pace = Clamp(going / (giant.m_StrideSpeed * vehicle->m_Size), giant.m_Slowest, giant.m_Fastest);
		pace *= vehicle->m_Running * (ground ? 1.0f : 0.4f) * (forward < -1.0f ? -1.0f : 1.0f);
		float count = (float) source.m_numFrames;
		vehicle->m_Frame += pace * c_framesPerSecond * p_time;
		while (vehicle->m_Frame >= count) {
			vehicle->m_Frame -= count;
		}
		while (vehicle->m_Frame < 0.0f) {
			vehicle->m_Frame += count;
		}

		// It leans into speed and turns, a little.
		float gain = (speed - vehicle->m_Speed) / (p_time > 0.001f ? p_time : 1.0f / 30.0f);
		vehicle->m_Speed = speed;
		vehicle->m_Lean = Towards(vehicle->m_Lean, Clamp(gain * 0.003f, -0.08f, 0.08f), p_time * 4.0f);
		vehicle->m_Roll = Towards(vehicle->m_Roll, Clamp(yaw * forward * 0.002f, -0.08f, 0.08f), p_time * 4.0f);
		Vector base(vehicle->m_Roll, 1.0f, vehicle->m_Lean);
		base *= 1.0f / base.GetLength();
		turn = Upright(base, Vector(0.0f, 0.0f, 1.0f));
	}
	else {
		if (Hangs(giant)) { // it leans into speed and turns
			float gain = (forward - vehicle->m_Speed) / (p_time > 0.001f ? p_time : 1.0f / 30.0f);
			vehicle->m_Speed = forward;
			vehicle->m_Hang = fmodf(vehicle->m_Hang + p_time * 2.4f, 2.0f * g_pi);
			vehicle->m_Lean = Towards(vehicle->m_Lean, Clamp(gain * 0.006f, -0.12f, 0.12f), p_time * 4.0f);
			vehicle->m_Roll = Towards(vehicle->m_Roll, Clamp(yaw * forward * 0.006f, -0.3f, 0.3f), p_time * 5.0f);
			Vector base(vehicle->m_Roll, 1.0f, vehicle->m_Lean);
			base *= 1.0f / base.GetLength();
			turn = Upright(base, Vector(0.0f, 0.0f, 1.0f));
		}
		vehicle->m_Rotors = fmodf(vehicle->m_Rotors + p_time * 23.0f, 4.0f * g_pi);
		vehicle->m_Spin += Hangs(giant) ? 0.0f : forward * p_time / (source.m_WheelRadius * giant.m_Scale);
		vehicle->m_Spin = fmodf(vehicle->m_Spin, 4.0f * g_pi); // a quaternion's half turns
		float along = fabsf(forward) > 6.0f ? forward : forward < 0.0f ? -6.0f : 6.0f;
		vehicle->m_Steer = Towards(vehicle->m_Steer, Clamp(yaw * 5.0f / along, -0.4f, 0.4f), p_time * 10.0f);
	}
	Pose(*vehicle, turn, feet);

	// Feet that come down.
	for (f = 0; f < source.m_numFeet; f++) {
		float step = 0.35f * vehicle->m_Size;
		int down = feet[f] < (vehicle->m_Down[f] ? step * 1.5f : step);
		if (down != vehicle->m_Down[f] && vehicle->m_Running > 0.3f && ground) {
			Sound(*vehicle, down ? StepSound : LiftSound, down ? Clamp(0.3f + speed * 0.008f, 0.0f, 0.6f) : 0.12f);
			sPlace place = OnJoint(vehicle->m_Joints[source.m_FootJoints[f]], source.m_Soles[f][0], giant.m_Scale * vehicle->m_Size);
			InWorld(p_car, place);
			const sPhysicalSurfaceProps& surface = racer->m_Surface;
			if (down && surface.m_EffectScale >= 0.1f) {
				gpLegoCollisionEffects->SpawnSparks(&place.m_Pos, 18.0f + speed * 0.4f, surface.m_Colour, surface.m_EffectScale);
			}
		}
		vehicle->m_Down[f] = down;
	}
	PlaceFrame(*vehicle, 1);
}

float PlusChop::Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return 1.0f;
	}
	const sGiant& giant = Giant(vehicle->m_Kind);
	p_lookUp = giant.m_LookUp * vehicle->m_Size;
	p_eyeUp = giant.m_EyeUp * vehicle->m_Size;
	return giant.m_Top > 0.0f ? CameraSize(vehicle->m_Size) : 1.0f;
}

int PlusChop::Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot)
{
	cLegoCar* car = p_brick->m_pManager->m_pCar;
	sVehicle* vehicle = Find(car);
	int index = vehicle ? (int) (p_brick->m_pInitPosition - car->m_pBricks->BrickData) : -1;
	if (index < 0 || index >= Giant(vehicle->m_Kind).m_numLoose) {
		return 0;
	}
	const sChunk& chunk = s_pSources[vehicle->m_Kind]->m_Chunks[index];
	sPlace place = OnJoint(vehicle->m_Joints[chunk.m_Joint], chunk.m_Middle, Giant(vehicle->m_Kind).m_Scale * vehicle->m_Size);
	InWorld(car, place);
	p_pos = place.m_Pos;
	p_rot = place.m_Rot;
	return 1;
}

int PlusChop::Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn)
{
	for (int i = 0; Count && i < c_vehicles; i++) {
		const sVehicle& vehicle = s_Vehicles[i];
		if (!vehicle.m_pCar || vehicle.m_pCar->m_pRacer != p_racer) {
			continue;
		}
		const sGiant& giant = Giant(vehicle.m_Kind);
		if (giant.m_pChips) {
			p_pos = Vector(0.0f, c_groundY + vehicle.m_Under, 0.0f);
			p_pos.AddScaled(vehicle.m_Stand, vehicle.m_Over + vehicle.m_Hips);
			p_turn = Upright(vehicle.m_Stand, Vector(sinf(vehicle.m_Facing), 0.0f, cosf(vehicle.m_Facing)));
			return 1;
		}
		const sPlace& bind = s_pSources[vehicle.m_Kind]->m_Binds[giant.m_SeatJoint];
		Vector seat = giant.m_Seat;
		seat -= bind.m_Pos;
		Back(seat, bind.m_Rot);
		sPlace place = OnJoint(vehicle.m_Joints[giant.m_SeatJoint], seat, giant.m_Scale * vehicle.m_Size);
		// The driver sits as the model does: the bone's turn from the one that it has there.
		Quaternion back;
		back.SetConjugate(bind.m_Rot);
		place.m_Rot *= back;
		if (giant.m_Turned || giant.m_SeatTurned) {
			place.m_Rot *= Quaternion(Vector(0.0f, 1.0f, 0.0f), 0.0f);
		}
		p_pos = place.m_Pos;
		p_turn = place.m_Rot;
		return 1;
	}
	return 0;
}

int PlusChop::RunOnTop(cLegoMiniFig* p_figure, float p_time)
{
	sVehicle* vehicle = 0;
	for (int i = 0; i < c_vehicles && !vehicle; i++) {
		if (s_Vehicles[i].m_pCar && s_Vehicles[i].m_pCar->m_pRacer == p_figure->m_pRacer && IsBoulder(s_Vehicles[i].m_Kind)) {
			vehicle = &s_Vehicles[i];
		}
	}
	if (!vehicle) {
		return 0;
	}
	cAnimMaster* anim = p_figure->m_pBody->m_pAnimMaster;
	const sAnimLoaderEntry* run = &anim->m_pCache->m_Entries[p_figure->m_RunLoopAnim];
	if (anim->m_Tracks[1]->m_pEntry != run) { // he has just been sat down as a driver
		anim->InitAnimIntoSlot((char*) "IDLE_LOOP", 0);
		anim->InitAnimIDIntoSlot(p_figure->m_RunLoopAnim, 1);
		anim->InitAnimIntoSlot((char*) "INAIR_LOOP", 2);
	}
	if (p_figure->m_CrashTime > 0.0f) {
		p_figure->m_CrashTime = 0.0f;
		vehicle->m_HitAge = vehicle->m_HitAge < 0.1f ? vehicle->m_HitAge : 0.1f;
	}
	float firm = 1.0f - vehicle->m_Flail;
	anim->SetManualParameters(0, 1.0f, (1.0f - vehicle->m_Running) * firm, 0);
	anim->SetManualParameters(1, vehicle->m_Pace, vehicle->m_Running * firm, 0);
	anim->SetManualParameters(2, 1.5f, vehicle->m_Flail, 0);
	float standing = p_figure->m_RaceType == tRaceAlien ? 0.67f : p_figure->m_RaceType == tRaceRama ? 0.45f : c_hips;
	float running = p_figure->m_RaceType == tRaceAlien ? 0.7f : p_figure->m_RaceType == tRaceRama ? 0.6f : c_hips;
	vehicle->m_Hips = Bend(standing, running, vehicle->m_Running);
	return 1;
}

void PlusChop::RollSounds(cLegoCar* p_car, float)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle || !IsBoulder(vehicle->m_Kind)) {
		return;
	}
	cSoundVoice* sound = vehicle->m_pSounds[0];
	if (vehicle->m_Rumble < 0.01f) {
		sound->StopSound();
		return;
	}
	sound->SetVol(vehicle->m_Rumble, vehicle->m_Rumble);
	sound->SetPitch(0.6f + Clamp(fabsf(vehicle->m_Speed) * 0.012f, 0.0f, 0.6f));
	sound->StartSound();
}

void PlusChop::StopSounds(cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle && IsBoulder(vehicle->m_Kind)) {
		vehicle->m_pSounds[0]->StopSound();
		vehicle->m_Rumble = 0.0f;
	}
}

void PlusChop::HitFrom(cLegoCar* p_car, const Vector& p_direction)
{
	sVehicle* vehicle = Find(p_car);
	if (vehicle) {
		vehicle->m_Hit = p_direction;
		vehicle->m_Hit.TransposedMatMul(*p_car->GetRotationMat());
		vehicle->m_HitAge = 0.0f;
	}
}

void PlusChop::HitAt(const Vector& p_pos)
{
	for (int i = 0; Count && i < c_vehicles; i++) {
		cLegoCar* car = s_Vehicles[i].m_pCar;
		if (!car) {
			continue;
		}
		Vector from = p_pos;
		from -= *car->GetPosition();
		if (from.GetLengthSquared() < 400.0f) {
			HitFrom(car, from);
		}
	}
}

int PlusChop::NextOff(const cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return -1;
	}
	const sGiant& giant = Giant(vehicle->m_Kind);
	const sSource& source = *s_pSources[vehicle->m_Kind];
	const sLoose* loose = source.m_Loose;
	cLegoCarBrick** bricks = p_car->m_pBrickManager->m_ppBricks;
	Vector hit = vehicle->m_Hit;
	int known = vehicle->m_HitAge < 1.0f && hit.GetLength() > 0.01f, best = -1;
	hit *= known ? 1.0f / hit.GetLength() : 0.0f;
	float most = 0.0f, scale = giant.m_Scale * vehicle->m_Size;
	for (int i = 0; i < giant.m_numLoose; i++) {
		if (!(bricks[i]->m_State & 1)) {
			continue;
		}
		int held = 0;
		for (int k = 0; k < giant.m_numLoose && !held; k++) {
			held = loose[k].m_Limb == loose[i].m_Limb && loose[k].m_Tier > loose[i].m_Tier
				&& (bricks[k]->m_State & 1);
		}
		if (held) {
			continue;
		}
		const sChunk& chunk = source.m_Chunks[i];
		// The sides count, not the height: what hits a walker hits it low.
		Vector at = OnJoint(vehicle->m_Joints[chunk.m_Joint], chunk.m_Middle, scale).m_Pos;
		at.y = 0.0f;
		float score = at.Dot(hit) / (scale * 4.0f) + 0.1f * (float) loose[i].m_Tier - 0.05f * (float) (i * 7 % giant.m_numLoose);
		if (best < 0 || score > most) {
			best = i;
			most = score;
		}
	}
	return best;
}

int PlusChop::NextOn(const cLegoCar* p_car)
{
	sVehicle* vehicle = Find(p_car);
	if (!vehicle) {
		return -1;
	}
	const sGiant& giant = Giant(vehicle->m_Kind);
	const sLoose* loose = s_pSources[vehicle->m_Kind]->m_Loose;
	cLegoCarBrick** bricks = p_car->m_pBrickManager->m_ppBricks;
	for (int i = giant.m_numLoose - 1; i >= 0; i--) {
		if (!(bricks[i]->m_State & 4)) {
			continue;
		}
		int wants = 0;
		for (int k = 0; k < giant.m_numLoose && !wants; k++) {
			wants = loose[k].m_Limb == loose[i].m_Limb && loose[k].m_Tier < loose[i].m_Tier
				&& (bricks[k]->m_State & 4);
		}
		if (!wants) {
			return i;
		}
	}
	return -1;
}

int PlusChop::Draw(cObject* p_object)
{
	for (int v = 0; v < c_vehicles; v++) {
		sVehicle& vehicle = s_Vehicles[v];
		cLegoCar* car = vehicle.m_pCar;
		if (!car) {
			continue;
		}
		Resize(vehicle);
		int i;
		if (p_object == (cObject*) car) {
			DrawFrame(vehicle);
			return 1;
		}
		for (i = 0; i < 4; i++) {
			if (p_object == (cObject*) car->m_Wheels[i]) {
				return 1;
			}
		}
		for (i = 0; i < Giant(vehicle.m_Kind).m_numLoose; i++) {
			cLegoCarBrick* brick = car->m_pBrickManager->m_ppBricks[i];
			if (p_object == (cObject*) brick) {
				if (brick->m_State & 4) {
					LiftLoose(vehicle, i, brick);
				}
				else if (IsBoulder(vehicle.m_Kind) && (brick->m_State & 1)) {
					// Between two ticks a brick is drawn on the straight line, the core on the turn: a fast boulder would pulse.
					const sSource& source = *s_pSources[vehicle.m_Kind];
					Vector from = source.m_Chunks[i].m_Middle;
					from -= source.m_Chunks[Giant(vehicle.m_Kind).m_numLoose].m_Middle;
					sPlace place = OnJoint(vehicle.m_FramePlaces[0], from, Giant(vehicle.m_Kind).m_Scale);
					brick->pRenderObject->SetPosition(place.m_Pos);
					brick->pRenderObject->SetOrientation(place.m_Rot);
				}
				return 0;
			}
		}
		// The driver is too big for a seat that has shrunk: out of sight until it has grown again.
		cLegoMiniFig* figure = ((cLegoNormalRacer*) car->m_pRacer)->m_pMiniFig;
		if (vehicle.m_Size < 0.8f && figure && figure->m_State == tMiniFigModeDriving
			&& (p_object == (cObject*) figure->m_pBody || p_object == (cObject*) figure->m_pHead)) {
			return 1;
		}
	}
	return 0;
}

// --- the hidden planes

int PlusChop::HoldPlane(int p_plane, cModel** p_models, int& p_numLoose)
{
	const sGiant& giant = Giant(c_kinds + p_plane);
	const sSource& source = HoldSource(c_kinds + p_plane, 0);
	MakeModels(source, giant.m_Scale, p_models);
	p_numLoose = giant.m_numLoose;
	return source.m_numChunks;
}

void PlusChop::DropPlane(int p_plane, cModel** p_models)
{
	FreeModels(*s_pSources[c_kinds + p_plane], p_models);
	DropSource(c_kinds + p_plane, 0);
}

void PlusChop::PosePlane(int p_plane, float p_rotors, Vector* p_at, Quaternion* p_rot, Vector& p_seat)
{
	const sGiant& giant = Giant(c_kinds + p_plane);
	const sSource& source = *s_pSources[c_kinds + p_plane];
	sPlace joints[c_joints];
	Roll(source, 0.0f, 0.0f, p_rotors, giant.m_Scale, joints);
	for (int i = 0; i < source.m_numChunks; i++) {
		sPlace place = OnJoint(joints[source.m_Chunks[i].m_Joint], source.m_Chunks[i].m_Middle, giant.m_Scale);
		p_at[i] = place.m_Pos;
		p_rot[i] = place.m_Rot;
	}
	p_seat = OnJoint(joints[0], giant.m_Seat, giant.m_Scale).m_Pos;
}
