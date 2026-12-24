#include "Engine/Core/Speed Conversion.h"
#include "Engine/Animation/skeleton.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Direct3D/Platform Specific Accelerator.h"
#include "Engine/Render/Camera.h" // eCameraMode
#include "Engine/Animation/Anim Master.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Game Objects/Plus Vehicle.h" // PLUS
#include "port/dents.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

#ifndef FUN_INLINE_QUAT4
#define FUN_INLINE_QUAT4 // also in Actor Factory.h / Lego Normal Racer.h
#endif

// A rotation from a vector part and w (file-local; 0x4c1f50 builds the identity with it): the vector
// part is copied as one Vector into the quaternion temporary, then w.

// Static initialisers: 0x4c1d80/0x4c1d90 (2 pi, from maths.h); 0x4c2d60/0x4c2d70 build the factory.
// 0x4c1ee0 is the constructor, called (not inlined) from the factory's create function 0x4c2d90.


// Defined further down, where the original has its initialiser 0x4c2d70: its name string follows the
// strings of the functions before it.

// GLOBAL: LEGORACERS2 0x54a620
cObjectFactory* pRegisterSkeleton = &gRegisterSkeleton;

// FUNCTION: LEGORACERS2 0x4c1da0
int cSkeleton::UpdateObject(float p_time)
{
	if ((m_SkeletonDisplayOff & 1) == 0) {
		return 0;
	}

	for (int i = 0; i < m_numBones; i++) { // PLUS
		SubFrame::TrackRotation(&m_pBones[i].m_WorldRot.V.x);
		SubFrame::Track(&m_pBones[i].m_WorldPos.x, 3, 1.0f);
	}
	RefreshSkeletonForNewFrame();
	if (m_HeadLookAtEnabled == 1) {
		CalculateHeadPoint(p_time);
	}

	m_SkeletonDisplayOff |= 2;
	if (m_pRenderSkin) {
		m_pRenderSkin->m_BlendDirty = 1;
		m_SkeletonDisplayOff |= 0x2000;
		SubFrame::Touch(&m_pRenderSkin->m_BlendDirty, 1); // PLUS
		SubFrame::TouchBits(&m_SkeletonDisplayOff, 0x2000); // PLUS
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4c1e10
void cSkeleton::SetSkeletonDisplayOff(int p_on)
{
	if (p_on) {
		GetControl().SetRenderSleep(1);
		m_SkeletonDisplayOff |= 4;
	}
	else {
		GetControl().SetRenderSleep(0);
		m_SkeletonDisplayOff &= ~4;
	}
}

// FUNCTION: LEGORACERS2 0x4c1e70
void cSkeleton::PreRenderFunc()
{
	unsigned int flags = (m_SkeletonDisplayOff |= 0x4000);
	if ((flags & 0x2000) && (flags & 0x1000) && (flags & 4) != 1) {
		if (m_pRenderSkin) {
			const unsigned int lost = PlusVehicle::Figures ? PlusVehicle::Lost(this) : 0; // PLUS: damage that shows
			if (PlusVehicle::Figures && m_pRenderSkin->m_BlendDirty && Dents::Skin(m_pRenderSkin, lost)) {
			}
			else if (!GetPlatformSpecificAccelerator()->SkeletalPreRender(m_pRenderSkin)) {
				m_pRenderSkin->ProcessBlendVertices();
				m_pRenderSkin->UpdateModel();
			}
		}
		m_SkeletonDisplayOff &= ~0x2000;
	}
}

// FUNCTION: LEGORACERS2 0x4c1ee0
cSkeleton::cSkeleton(sInitSkeleton& p_desc)
	: cGeneralMobileFadable(9, &p_desc), m_pAnimMaster(0), m_Bsb(p_desc.m_Bsb)
{
	m_SkeletonDisplayOff = 0;
}

// FUNCTION: LEGORACERS2 0x4c1f50
void cSkeleton::InitialiseObject()
{
	cBone* bones;

	if (!GetControl().GetMemAlloced()) {
		cFile file(m_Bsb.Name, tFileRead, 0);
		int size = file.Size();
		sSkelFileHeader* header = (sSkelFileHeader*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "skeleton buffer space");
		file.Read(header, size, 1);

		m_numBones = header->m_numBones;
		m_HeadBoneIndex = header->m_Root;
		bones = new cBone[m_numBones];
		m_pBones = bones;

		const short* entry = (const short*) ((char*) header + header->m_BoneOffset);
		for (int i = m_numBones; i > 0; i--) {
			bones->Initialise((sInitBone*) entry, this);
			bones++;
			entry += 0x10;
		}

		m_pAnimMaster = new cAnimMaster(this, (unsigned char*) header);
		m_pAnimMaster->InitialiseObject();
		cObjectControl* flags = &m_pAnimMaster->GetControl();
		flags->SetNoAutoDelete(1);

		cMemorySystem::GetMemorySys()->FreeMemory(header);
	}

	cGeneralMobile::InitialiseObject();
	m_SkeletonDisplayOff &= ~1;
	m_RootBoneOffset = Vector(0, 0, 0);
	m_Velocity = Vector(0, 0, 0);
	RefreshSkeletonForNewFrame();

	m_pRenderSkin = pRenderObject->pModel->pRenderSkin;
	if (m_pRenderSkin) {
		m_pRenderSkin->m_pSkeleton = this;
		m_pRenderSkin->m_BlendDirty = 1;
		m_SkeletonDisplayOff |= 0x1000;
	}

	if (m_HeadBoneIndex > 0) {
		cBone* root = &m_pBones[m_HeadBoneIndex];
		Matrix matrix;
		matrix = root->m_WorldRot;
		Vector axis(matrix.m[0][0], matrix.m[1][0], matrix.m[2][0]);

		Quaternion parentInv = root->m_pParent->m_WorldRot;
		parentInv.V.x = -parentInv.V.x;
		parentInv.V.y = -parentInv.V.y;
		parentInv.V.z = -parentInv.V.z;
		Matrix parentMatrix;
		parentMatrix = parentInv;
		axis *= parentMatrix;

		m_HeadUp = axis;
		m_HeadBlendTime = 0.0f;
		m_HeadMaxViewCos = 0.0f;
		m_HeadLookAtEnabled = 0;
		m_BlendFlags = 0;
		m_HeadTarget = Vector(0, 0, 0);
		m_LastHeadRot = Quaternion(Vector(0, 0, 0), 1.0f);
	}
}

// FUNCTION: LEGORACERS2 0x4c2280
void cSkeleton::ShutDownObject()
{
	cGeneralMobile::ShutDownObject();
	m_pAnimMaster->ShutDownObject();
	delete m_pAnimMaster;
	delete m_pBones;
}

// FUNCTION: LEGORACERS2 0x4c22c0
void cSkeleton::RefreshSkeletonForNewFrame()
{
	cBone* bones = m_pBones;
	Vector offset = bones[0].m_Offset;
	Quaternion rot = bones[0].m_Rot;
	offset += m_RootBoneOffset;
	bones[0].m_WorldRot = rot;
	bones[0].m_WorldPos = offset;
	Vector pos = offset;

	int i = 1;
	if (m_numBones > i) {
		cBone* bone = bones;
		do {
			bone++;
			offset = bone->m_Offset;
			if (bone->m_ParentIndex != i - 1) {
				cBone* parent = &m_pBones[bone->m_ParentIndex];
				rot = parent->m_WorldRot;
				pos = parent->m_WorldPos;
			}
			Matrix matrix;
			matrix = rot;
			offset *= matrix;
			offset += pos;
			Quaternion turn = bone->m_Rot; // PLUS
			if (PlusVehicle::Figures) {
				PlusVehicle::Swing(this, i, turn);
			}
			rot *= turn;
			i++;
			bone->m_WorldRot = rot;
			bone->m_WorldPos = offset;
			pos = offset;
		} while (i < m_numBones);
	}
}

// FUNCTION: LEGORACERS2 0x4c24b0
void cSkeleton::SetExternalForce(Vector& p_vec)
{
	m_ExternalForce = p_vec;
	m_SkeletonDisplayOff |= 0x20000;
}

// FUNCTION: LEGORACERS2 0x4c24e0
int cSkeleton::UpdatePhysics()
{
	if (!(m_SkeletonDisplayOff & 0x400)) {
		if (m_SkeletonDisplayOff & 0x40000) {
			m_SkeletonDisplayOff &= ~0x40000;
			GetForce() = Vector(0, 0, 0);
		}

		if (m_SkeletonDisplayOff & 0x20000) {
			Vector sum = GetForce();
			sum += m_ExternalForce;
			GetForce() = sum;
			m_SkeletonDisplayOff &= ~0x20000;
		}

		return cMobilePhysics::StandardUpdatePhysics();
	}

	if (!(m_SkeletonDisplayOff & 0x10000)) {
		m_SkeletonDisplayOff |= 0x10000;
		Vector* bodyPos = cObject::pPhysicsObject->GetPosition();
		m_FreezeBodyPos = *bodyPos;
		m_FreezeTime = 0;
	}

	cMobilePhysics* body = GetMobilePhysics();
	Vector pos = *body->GetPosition();
	Vector vel = m_Velocity;
	Matrix matrix;
	matrix = *body->GetQuaternion();
	vel *= matrix;
	float scale = cMobilePhysics::DeltaTime;
	vel *= scale;
	pos.x += vel.x;
	pos.y += vel.y;
	pos.z += vel.z;
	cObject::pPhysicsObject->SetPosition(pos);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4c26c0
int cSkeleton::PreparePhysics()
{
	if (!(m_SkeletonDisplayOff & 0x400)) {
		return StandardPreparePhysics();
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4c26e0
void cSkeleton::HeadOverride(int p_enable)
{
	if (m_HeadBoneIndex >= 0) {
		if (p_enable) {
			Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
			m_LastHeadRot = identity;
			m_HeadLookAtEnabled = 1;
			m_HeadBlendTime = 1.0f;
			return;
		}
		m_HeadLookAtEnabled = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4c2770
void cSkeleton::SetHeadMaxViewAngle(float p_angle)
{
	m_HeadMaxViewCos = (float) cos((g_pi * p_angle) * 0.0055555557f);
}

// FUNCTION: LEGORACERS2 0x4c2790
void cSkeleton::CalculateHeadPoint(float p_time)
{
	if (m_HeadBoneIndex < 0) {
		return;
	}

	cBone* root = &m_pBones[m_HeadBoneIndex];
	cBone* parent = &m_pBones[root->m_ParentIndex];

	Vector target = m_HeadTarget;
	target -= *GetPosition();

	Quaternion inv = *GetQuaternion();
	inv.V.x = -inv.V.x;
	inv.V.y = -inv.V.y;
	inv.V.z = -inv.V.z;
	Matrix matrix;
	matrix = inv;
	target *= matrix;

	Quaternion result(Vector(0, 0, 0), 1.0f);

	Quaternion parentInv = parent->m_WorldRot;
	parentInv.V.x = -parentInv.V.x;
	parentInv.V.y = -parentInv.V.y;
	parentInv.V.z = -parentInv.V.z;
	matrix = parentInv;
	target *= matrix;
	target.Normalise();

	result.CreateLineOfSightOri(target, Vector(0.0f, 0.0f, 0.0f), m_HeadUp, 1);

	Vector forward(0.0f, 0.0f, 1.0f);
	matrix = parentInv;
	forward *= matrix;

	float dot = target.Dot(forward);
	if (dot < m_HeadMaxViewCos) {
		if (m_BlendFlags & 1) {
			m_HeadBlendTime = 0.0f;
			m_BlendFlags &= ~1;
		}

		float blend = m_HeadBlendTime;
		if (blend < 1.0f) {
			Quaternion from = root->m_Rot;
			Quaternion last = m_LastHeadRot;
			result.LinearInterpolatation(from, last, blend);
			m_HeadBlendTime = p_time + m_HeadBlendTime;
		}
		else {
			result = root->m_Rot;
		}
	}
	else if (m_HeadBlendTime > 0.0f) {
		m_HeadBlendTime = m_HeadBlendTime - p_time;
		if (m_HeadBlendTime < 0.0f) {
			m_HeadBlendTime = 0.0f;
		}
		Quaternion last = m_LastHeadRot;
		Quaternion current = result;
		result.LinearInterpolatation(last, current, m_HeadBlendTime);
	}

	root->m_Rot = result;
	root->CalcBonePos();
	m_LastHeadRot = result;
	m_PrevHeadRot = result;
}

// A matrix column as a vector, and back (file-local: the original copies the columns through vector temporaries).


// FUNCTION: LEGORACERS2 0x4c2b60
void cSkeleton::GetHeadPosAndOrient(Vector& p_pos, Quaternion& p_rot)
{

	Quaternion bodyRot = *GetQuaternion();
	cBone* root = &m_pBones[m_HeadBoneIndex];
	Quaternion boneRot = root->m_WorldRot;
	Quaternion combined = bodyRot;
	combined *= boneRot;

	Vector offset = root->m_WorldPos;
	Matrix matrix;
	matrix = bodyRot;
	offset *= matrix;
	Vector* pos = GetPosition();
	offset.x += pos->x;
	offset.y += pos->y;
	offset.z += pos->z;

	Matrix headMatrix;
	headMatrix = combined;
	Vector column0(headMatrix.m[0][0], headMatrix.m[1][0], headMatrix.m[2][0]);
	Vector column1(headMatrix.m[0][1], headMatrix.m[1][1], headMatrix.m[2][1]);
	Vector column2(headMatrix.m[0][2], headMatrix.m[1][2], headMatrix.m[2][2]);
	column2 *= -1.0f;
	headMatrix.SetColumn(0, column1);
	headMatrix.SetColumn(1, column0);
	headMatrix.SetColumn(2, column2);
	Quaternion orientation;
	orientation = headMatrix;

	p_pos = offset;
	p_rot = headMatrix;
}

// PS2 cSkeleton::GetCameraMode (global): out of line, so it folds with cCar's into 0x4c8150 (car unit).
// FUNCTION: LEGORACERS2 0x4c8150 FOLDED
int cSkeleton::GetCameraMode()
{
	return tCameraModeBackAbove;
}

// GLOBAL: LEGORACERS2 0x67a3f8
cRegisterSkeleton gRegisterSkeleton = cRegisterSkeleton("cSkeleton");
