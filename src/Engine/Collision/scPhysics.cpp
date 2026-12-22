#include "Engine/Core/maths.h"
#include "Engine/Collision/scShell.h"

// Compilation unit 0x4f50c0 - 0x4f5120. 0x4f50c0 (jmp thunk) / 0x4f50d0: compiler-generated
// initialiser of this unit's TWOPI (from maths.h), not annotated.

// FUNCTION: LEGORACERS2 0x4f50e0
scPhysics::scPhysics()
{
	m_Pos.x = 0.0f;
	m_Pos.y = 0.0f;
	m_Pos.z = 0.0f;

	unsigned int j = 0;
	unsigned int i = 0;

	for (unsigned int base = 0; base < 9; base += 3) {
		for (j = 0; j < 3; j++) {
			if (i == j) {
				(&m_Rot.m[0][0])[j + base] = 1.0f;
			} else {
				(&m_Rot.m[0][0])[j + base] = 0.0f;
			}
		}

		i++;
	}
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 scPhysics::PositionHasChanged is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (256 bytes, 6 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scPhysics::PositionHasChanged(const Vector& p_pos, const Matrix& p_rot) const
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++;

	return 0;
}
