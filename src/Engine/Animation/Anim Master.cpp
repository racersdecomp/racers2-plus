#include "Engine/Core/Speed Conversion.h"
#include "Engine/Animation/Anim Master.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Net Sim.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"

#include <string.h>
#if __SIZEOF_POINTER__ == 8 // PORT: the hand-written views in Anim Master.h against the real classes
#include "Engine/Animation/skeleton.h"
#include <stddef.h>
#define SAME(a, am, b, bm) typedef char same_##a##_##am[offsetof(a, am) == offsetof(b, bm) ? 1 : -1]
SAME(sAnimOwner, m_Flags, cSkeleton, m_SkeletonDisplayOff);
SAME(sAnimOwner, m_pBones, cSkeleton, m_pBones);
SAME(sAnimOwner, m_pAnimMaster, cSkeleton, m_pAnimMaster);
SAME(sAnimOwner, m_Pos, cSkeleton, m_RootBoneOffset);
SAME(sAnimOwner, m_AnimFile, cSkeleton, m_Bsb);
SAME(sAnimBone, m_Rot, cBone, m_Rot);
typedef char sameBoneSize[sizeof(sAnimBone) == sizeof(cBone) ? 1 : -1];
#undef SAME
#endif

// 0x4c5190 / 0x4c51a0: maths.h initialiser thunk (not annotated).

// FUNCTION: LEGORACERS2 0x4c51b0
cAnimMaster::cAnimMaster(cSkeleton* p_owner, unsigned char* p_animList) : cObject(tGeneralM2, 0, 0)
{
	m_pOwner = (sAnimOwner*) p_owner;
	((sAnimOwner*) p_owner)->m_pAnimMaster = this;
	m_pAnimList = p_animList;
}

// 0x4c5200: scalar deleting destructor (compiler-generated).

// SYNTHETIC: LEGORACERS2 0x4c5200
// cAnimMaster::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4c5220
cAnimMaster::~cAnimMaster()
{
}

// FUNCTION: LEGORACERS2 0x4c5230
void cAnimMaster::InitialiseObject()
{
	cObject::InitialiseObject();
	m_numBones = m_pOwner->m_numBones;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_Pose.m_pRots = (Quaternion*) mm->GetMemory(m_numBones << 4, "QSpace for anim master");

	for (int i = 0; i < 4; i++) {
		m_Tracks[i] = new cAnimPlayer(m_numBones);
	}

	m_pCache = cAnimHandler::GetHandler();
	SetupAllAnimsInSkeleton();
	ActivateAllAnims();
	m_Mode = tAnimMasterModeAuto;
	m_RunState = 0;
	m_RunSpeed = 1.0f;
}

// FUNCTION: LEGORACERS2 0x4c52e0
void cAnimMaster::ShutDownObject()
{
	FreeAllAnims();
	cAnimHandler::FreeHandler();

	for (int i = 3; i >= 0; i--) {
		delete m_Tracks[i];
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_Pose.m_pRots);
	cObject::ShutDownObject();
}

// Flag bits cleared through the word's address (a method of a flags word, as sMiniFigFlags has): the
// value is then a one-use temporary of the scratch rotation and the owner pointer keeps eax.
static inline void ClearFlagBits(unsigned int* p_flags, unsigned int p_mask)
{
	*p_flags &= ~p_mask;
}

// FUNCTION: LEGORACERS2 0x4c5340
int cAnimMaster::UpdateObject(float p_dt)
{
	int snap;

	switch (m_Mode) {
	case tAnimMasterModeAuto:
		ProcessAutoAnimation(p_dt);
	case tAnimMasterModeManual:
		break;
	default:
		return 0;
	}

	snap = 0;
	if (m_pOwner->m_Flags & 0x4000) {
		ClearFlagBits(&m_pOwner->m_Flags, 0x4000);
		snap = 1;
	}
	if (NetSim()) { // PLUS: the flag says "was drawn since the last tick" (PreRenderFunc): pose the bones in every tick
		snap = 1;
	}

	ProcessActiveAnims(p_dt, snap);
	BlendActiveAnims(snap);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4c53a0
void cAnimMaster::SetupAllAnimsInSkeleton()
{
	char* list;
	if (!m_pAnimList) {
		cFile file(m_pOwner->m_AnimFile, tFileRead, 0);
		int size = file.Size();
		list = (char*) cMemorySystem::GetMemorySys()->GetMemory(size, "ANIMMASTER buffer");
		file.Read(list, size, 1);
	}
	else {
		list = (char*) m_pAnimList;
	}

	sAnimListHead* head = (sAnimListHead*) list;
	m_numAnims = head->m_numAnims;
	char* name = list + head->m_NameOffset;
	int length = strlen(m_pOwner->m_AnimFile);
	int slash = 0;
	int i;
	for (i = 0; i < length; i++) {
		if (m_pOwner->m_AnimFile[i] == '\\') {
			slash = i;
		}
	}

	slash = slash > 0 ? slash + 1 : 0;

	char dir[256];
	strcpy(dir, m_pOwner->m_AnimFile);
	dir[slash] = 0;

	for (i = 0; i < m_numAnims; i++) {
		String24 animName(name);
		m_Anims[i] = m_pCache->SetupAnimation(dir, &animName, 0);
		name += 0x20;
	}

	if (!m_pAnimList) {
		cMemorySystem::GetMemorySys()->FreeMemory(list);
	}

	m_pAnimList = 0;
}

// FUNCTION: LEGORACERS2 0x4c54f0
void cAnimMaster::ActivateAllAnims()
{
	for (int i = 0; i < m_numAnims; i++) {
		m_pCache->ActivateAnim(m_Anims[i]);
	}
}

// FUNCTION: LEGORACERS2 0x4c5530
void cAnimMaster::FreeAllAnims()
{
	for (int i = m_numAnims - 1; i >= 0; i--) {
		m_pCache->FreeAnim(m_Anims[i]);
	}
}

// FUNCTION: LEGORACERS2 0x4c5560
int cAnimMaster::FindAnimationID(char* p_name, int p_unused)
{
	String24 name(p_name);

	for (int i = 0; i < m_numAnims; i++) {
		if (name == m_pCache->m_Entries[m_Anims[i]].m_Name) {
			return m_Anims[i];
		}
	}

	return -1;
}

// FUNCTION: LEGORACERS2 0x4c55f0
void cAnimMaster::InitAnimIntoSlot(char* p_name, int p_track)
{
	cAnimPlayer* track = m_Tracks[p_track];
	int anim = FindAnimationID(p_name, 1);
	if (anim < 0) { // PLUS: an alien driver lacks some that the scripts of other worlds than Mars name; the entry before the first was read
		anim = FindAnimationID((char*) "IDLE_LOOP", 1);
		if (anim < 0) {
			return;
		}
	}
	track->Activate(&m_pCache->m_Entries[anim], 1.0f, 1.0f);
}

// FUNCTION: LEGORACERS2 0x4c5640
void cAnimMaster::InitAnimIDIntoSlot(int p_anim, int p_track)
{
	m_Tracks[p_track]->Activate(&m_pCache->m_Entries[p_anim], 1.0f, 1.0f);
}

// FUNCTION: LEGORACERS2 0x4c5680
void cAnimMaster::StopAnim(int p_track)
{
	m_Tracks[p_track]->m_Anim = 0;
}

// FUNCTION: LEGORACERS2 0x4c56a0
void cAnimMaster::SetManualParameters(int p_track, float p_speed, float p_weight, float p_unused)
{
	cAnimPlayer* track = m_Tracks[p_track];
	track->m_Speed = p_speed;
	track->m_Weight = p_weight;
}

// FUNCTION: LEGORACERS2 0x4c56c0
void cAnimMaster::SetManualSpeed(int p_track, float p_speed)
{
	m_Tracks[p_track]->m_Speed = p_speed;
}

// FUNCTION: LEGORACERS2 0x4c56e0
void cAnimMaster::SetAnimBlend(float p_weight, int p_track)
{
	m_Tracks[p_track]->m_Weight = p_weight;
}

// FUNCTION: LEGORACERS2 0x4c5700
float cAnimMaster::GetAnimBlend(int p_track)
{
	return m_Tracks[p_track]->m_Weight;
}

// FUNCTION: LEGORACERS2 0x4c5720
void cAnimMaster::SetManualBlend(float p_weight)
{
	m_Tracks[0]->m_Weight = p_weight;
	m_Tracks[1]->m_Weight = 1.0f - p_weight;
}

// FUNCTION: LEGORACERS2 0x4c5750
void cAnimMaster::ProcessActiveAnims(float p_dt, int p_flag)
{
	for (int i = 0; i < 4; i++) {
		if (m_Tracks[i]->m_Anim) {
			m_Tracks[i]->UpdateAnim(p_dt, p_flag);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c5790
void cAnimMaster::ResetAnimations()
{
	for (int i = 0; i < 4; i++) {
		if (m_Tracks[i]->m_Anim) {
			m_Tracks[i]->ResetAnim();
		}
	}

	if (m_Mode == tAnimMasterModeAuto) {
		m_RunState = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4c57d0
void cAnimMaster::BlendActiveAnims(int p_flag)
{
	cAnimPlayer* active[4];
	float weights[4];
	int count = 0;

	for (int i = 0; i < 4; i++) {
		cAnimPlayer* track = m_Tracks[i];
		if (track->m_Anim) {
			float weight = track->m_Weight;
			if (weight > 0.0f) {
				weights[count] = weight;
				active[count] = track;
				count++;
			}
		}
	}

	if (count == 0) {
		return;
	}

	if (count == 1) {
		ApplyFrameToSkeleton(p_flag, active[0]);
		return;
	}

	float total = weights[0];
	for (int j = 1; j < count; j++) {
		total += weights[j];
		float t = 1.0f - (1.0f / total) * weights[j];
		if (j == 1) {
			BlendTwoFrames(active[0]->m_Pose, active[1]->m_Pose, t, p_flag);
		}
		else {
			BlendTwoFrames(m_Pose, active[j]->m_Pose, t, p_flag);
		}
	}

	ApplyFrameToSkeleton(p_flag, 0);
}

// FUNCTION: LEGORACERS2 0x4c58c0
void cAnimMaster::ApplyFrameToSkeleton(int p_flag, cAnimPlayer* p_track)
{
	m_pOwner->m_Flags |= 1;
	sAnimBone* bones = m_pOwner->m_pBones;

	Vector pos;
	Vector velocity;
	Quaternion* rots;
	if (p_track == 0) {
		pos = m_Pose.m_Pos;
		velocity = m_Pose.m_Velocity;
		rots = m_Pose.m_pRots;
	}
	else {
		pos = p_track->m_Pose.m_Pos;
		velocity = p_track->m_Pose.m_Velocity;
		rots = p_track->m_Pose.m_pRots;
	}

	m_pOwner->m_Pos = pos;
	m_pOwner->m_Velocity = velocity;

	if (p_flag) {
		for (int i = m_numBones; i > 0; i--) {
			bones->m_Rot = *rots;
			bones++;
			rots++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c59b0
void cAnimMaster::BlendTwoFrames(sAnimFrame& p_a, sAnimFrame& p_b, float p_t, int p_flag)
{
	float u = 1.0f - p_t;

	Vector pos;
	pos.x = p_t * p_a.m_Pos.x;
	pos.y = p_t * p_a.m_Pos.y;
	pos.z = p_t * p_a.m_Pos.z;
	pos.x += u * p_b.m_Pos.x;
	pos.y += u * p_b.m_Pos.y;
	pos.z += u * p_b.m_Pos.z;

	Vector velocity;
	velocity.x = p_t * p_a.m_Velocity.x;
	velocity.y = p_t * p_a.m_Velocity.y;
	velocity.z = p_t * p_a.m_Velocity.z;
	velocity.x += u * p_b.m_Velocity.x;
	velocity.y += u * p_b.m_Velocity.y;
	velocity.z += u * p_b.m_Velocity.z;

	m_Pose.m_Pos = pos;
	m_Pose.m_Velocity = velocity;

	if (p_flag) {
		Quaternion* a = p_a.m_pRots;
		int n = m_numBones;
		Quaternion* dst = m_Pose.m_pRots;
		Quaternion* b = p_b.m_pRots;
		if (p_t == 1.0f) {
			for (; n > 0; n--) {
				*dst = *a;
				dst++;
				a++;
			}
		}
		else if (p_t == 0.0f) {
			for (; n > 0; n--) {
				*dst = *b;
				dst++;
				b++;
			}
		}
		else {
			for (; n > 0; n--) {
				dst->LinearInterpolatation(*a, *b, p_t);
				dst++;
				a++;
				b++;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4c5b50
void cAnimMaster::ProcessAutoAnimation(float p_dt)
{
	switch (m_RunState) {
	case 1:
		break;
	default:
		InitAnimIntoSlot("RUN_LOOP", 0);
		SetManualSpeed(0, m_RunSpeed);
		m_RunState = 1;
	}
}
