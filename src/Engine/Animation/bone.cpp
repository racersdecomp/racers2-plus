#include "Engine/Core/Speed Conversion.h"
#include "Engine/Animation/skeleton.h"

// The skeleton bone (cBone, skeleton.h): initialisation from a file entry and the world
// transform. Unit 0x4f60d0 - 0x4f6300; its constructor (0x460680) is shared and out of line.

// Constant temporaries: a vector, and a quaternion from a vector part and w (file-local; the
// original builds the identity as a vector temporary copied into the quaternion).

// PS2 has it as the first function of bone.cpp.
// FUNCTION: LEGORACERS2 0x460680 FOLDED
cBone::cBone()
{
}

// FUNCTION: LEGORACERS2 0x4f60f0
void cBone::Initialise(sInitBone* p_entry, cSkeleton* p_owner)
{
	m_pOwner = p_owner;
	m_Index = p_entry->m_Index;
	m_ParentIndex = p_entry->m_ParentIndex;
	if (m_ParentIndex >= 0) {
		m_pParent = this + (m_ParentIndex - m_Index);
	}
	else {
		m_pParent = 0;
	}
	m_Offset = p_entry->m_Offset;
	m_Rot = p_entry->m_Rot;
	m_WorldRot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
}

// World rotation = parent's world rotation * local rotation; world position = the local offset
// rotated by the parent (or, for the root, offset by the owner's position and rotated by its
// body rotation) plus the parent's position.
// FUNCTION: LEGORACERS2 0x4f61a0
void cBone::CalcBonePos()
{
	if (m_ParentIndex >= 0) {
		m_WorldRot = m_pParent->m_WorldRot;
	}
	else {
		m_WorldRot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	}
	m_WorldRot *= m_Rot;

	Vector pos = m_Offset;
	Matrix matrix;
	if (m_ParentIndex >= 0) {
		matrix = m_pParent->m_WorldRot;
		pos *= matrix;
		pos += m_pParent->m_WorldPos;
	}
	else {
		pos += m_pOwner->m_RootBoneOffset;
		matrix = *(m_pOwner->GetQuaternion());
		pos *= matrix;
	}
	m_WorldPos = pos;
}

// STAND-IN, size fitted: PS2 cBone::CalcWRPosFromBRPos is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBone::CalcWRPosFromBRPos(Vector& p_pos)
{
}
