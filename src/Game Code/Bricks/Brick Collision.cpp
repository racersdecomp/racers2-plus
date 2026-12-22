#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/Brick Collision.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Bricks/Unique Blocks.h"

#include <string.h>

// LIB-PULL-PAD (track LIB-LINK; temporary scaffolding): the original pulls maths.obj from the engine library right
// after file.obj and before mobilebody.obj, i.e. from a reference between carbuilder.obj's cFile references and
// carbuilderbrick.obj's cAtomPhysics::SetOrientation; no live code there calls maths.cpp. Candidate real references: this file's
// PS2 functions that are dead-stripped on both builds (FindTriSpan, SpanIntersect, cBrickCollisionBox::FindSpan /
// Intersect / Enclose, GetGridPosFromModelPos) - geometry code that would call an out-of-line maths.cpp function. Their
// bodies are not recoverable (no PS2 code or types), so this directive stands in; which maths.cpp symbol is arbitrary.

// 0x403450 / 0x403460: the maths.h 2 pi initialiser of this unit (TWOPI copy at 0x5538b4).
// 0x403470 / 0x403480: the dynamic initialiser of AxesVec (not annotated).

// The three axes; nothing reads them (PS2 AxesVec, file-local const, 0x24 bytes).
// GLOBAL: LEGORACERS2 0x553890
static const Vector AxesVec[3] = {
	Vector(1.0f, 0.0f, 0.0f),
	Vector(0.0f, 1.0f, 0.0f),
	Vector(0.0f, 0.0f, 1.0f)
};

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cBrickCollisionData::ReMinMax is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (160 bytes, 8 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cBrickCollisionData::ReMinMax(sBCDGridVector& p_min, sBCDGridVector& p_max)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++; fill++; fill++; fill++; fill++; fill++;

	unsigned char swap;
	if (p_min.m_X > p_max.m_X) {
		swap = p_min.m_X;
		p_min.m_X = p_max.m_X;
		p_max.m_X = swap;
	}
	if (p_min.m_Y > p_max.m_Y) {
		swap = p_min.m_Y;
		p_min.m_Y = p_max.m_Y;
		p_max.m_Y = swap;
	}
	if (p_min.m_Z > p_max.m_Z) {
		swap = p_min.m_Z;
		p_min.m_Z = p_max.m_Z;
		p_max.m_Z = swap;
	}
}

// FUNCTION: LEGORACERS2 0x4034e0
cBrickCollisionData::cBrickCollisionData(cLegoUniqueBlocks* p_bricks)
{
	m_pBricks = p_bricks;
	m_pBuffer = (char*) cMemorySystem::GetMemorySys()->GetMemory(140000, "Memory for storing car builder collision data ");
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cBrickCollisionData::SaveBlockCollisionData is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBrickCollisionData::SaveBlockCollisionData(int p_brick)
{
}

// FUNCTION: LEGORACERS2 0x403510
cBrickCollisionData::~cBrickCollisionData()
{
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pBuffer);
}

// Rotates a cell position by p_rot quarter turns about the vertical axis inside a brick of size p_size.
// FUNCTION: LEGORACERS2 0x403530
void cBrickCollisionData::RotateGridCoords(sBCDGridVector* p_size, sBCDGridVector* p_out, const sBCDGridVector* p_in, int p_rot)
{
	switch (p_rot) {
	case 1:
		p_out->m_X = p_in->m_Z;
		p_out->m_Y = p_in->m_Y;
		p_out->m_Z = p_size->m_Z - p_in->m_X - 1;
		return;
	case 2:
		p_out->m_X = p_size->m_X - p_in->m_X - 1;
		p_out->m_Y = p_in->m_Y;
		p_out->m_Z = p_size->m_Z - p_in->m_Z - 1;
		return;
	case 3:
		p_out->m_X = p_size->m_X - p_in->m_Z - 1;
		p_out->m_Y = p_in->m_Y;
		p_out->m_Z = p_in->m_X;
		return;
	default:
		*p_out = *p_in;
	}
}

// Loads the .BCD file of every brick that is in use.
// FUNCTION: LEGORACERS2 0x4035d0
void cBrickCollisionData::ReadBrickCollisionData()
{
	char* buffer = m_pBuffer;
	m_Count = m_pBricks->m_Count;

	for (int i = 0; i < m_Count; i++) {
		if (!m_pBricks->IsBlockActive(i)) {
			m_Headers[i] = 0;
			m_Cells[i] = 0;
		}
		else {
			m_Headers[i] = (sBrickCollisionHeader*) buffer;
			m_Cells[i] = (unsigned char*) buffer + sizeof(sBrickCollisionHeader);

			tBrickType category;
			sFileName name = *m_pBricks->GetName(i, category);
			strcpy(name.GetFileExtension(), "BCD");

			cFile file(name.Name, tFileRead, 0);
			int size = file.Size();
			file.Read(m_Headers[i], size, 1);
			file.CloseFile();
			buffer += size;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4036d0
unsigned char* cBrickCollisionData::FindVoxelFlags(int p_brick, int p_rot, const sBCDGridVector* p_cell)
{
	sBCDGridVector size;
	size = m_Headers[p_brick]->m_Size;
	sBCDGridVector cell;
	RotateGridCoords(&size, &cell, p_cell, 4 - p_rot);
	return m_Cells[p_brick] + (cell.m_Y * size.m_Z + cell.m_Z) * size.m_X + cell.m_X;
}

// STAND-IN, size fitted: PS2 cBrickCollisionData::ClearVoxelFlags is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBrickCollisionData::ClearVoxelFlags(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
}

// STAND-IN, size fitted: PS2 cBrickCollisionData::SetVoxelFlags is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBrickCollisionData::SetVoxelFlags(int p_brick, int p_rot, const sBCDGridVector& p_cell, unsigned char p_flags)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x403770
unsigned char cBrickCollisionData::GetVoxelFlags(int p_brick, int p_rot, const sBCDGridVector& p_cell)
{
	return *FindVoxelFlags(p_brick, p_rot, &p_cell);
}

// STAND-IN: PS2 cBrickCollisionData::GetGridPosFromModelPos is dead-stripped there and uncalled here, so /OPT:REF
// discards it. Name and parameters are PS2's. The body is only a carrier: the original's pool has 0.0, -0.1 and 1e-5 at
// this unit's place, so its discarded geometry code used them; which function did, and how, is not known.
void cBrickCollisionData::GetGridPosFromModelPos(int p_brick, int p_rot, const Vector& p_pos, sBCDGridVector& p_cell)
{
	Vector pos = p_pos;
	pos.x += 1e-5f;
	if (pos.y < -0.1f) {
		pos.y = -0.1f;
	}
	if (pos.x < 0.0f) {
		pos.x = 0.0f;
	}
	sBCDGridVector cell((unsigned char) FloatToInt(pos.x), (unsigned char) FloatToInt(pos.y), (unsigned char) FloatToInt(pos.z));
	RotateGridCoords(&m_Headers[p_brick]->m_Size, &p_cell, &cell, p_rot);
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cBrickCollisionBox {
public:
	int FindSpan(const Vector& p_dir, float& p_min, float& p_max) const;
	int Intersect(const Vector* p_axes) const;
	void Enclose(const Vector& p_point) const;
};

// STAND-IN, size fitted: PS2 cBrickCollisionBox::FindSpan is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cBrickCollisionBox::FindSpan(const Vector& p_dir, float& p_min, float& p_max) const
{

	return 0;
}

// STAND-IN, size fitted: PS2 cBrickCollisionBox::Intersect is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cBrickCollisionBox::Intersect(const Vector* p_axes) const
{
	ForceGameObjectLinking();

	return 0;
}

// STAND-IN, size fitted: PS2 cBrickCollisionBox::Enclose is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBrickCollisionBox::Enclose(const Vector& p_point) const
{
}
