#ifndef FOYERHOTSPOT_H
#define FOYERHOTSPOT_H


#include "Engine/Objects/Positional Object.h"
#include "Engine/Core/ClassRegister.h"

class cFoyerHotSpot;

// The owner of the hot spots (gTheGameManager.m_pFoyerManager) is foyer.h's cFoyerManager.


// Spherical trigger area in the foyer. The description's rotation fields hold the radius and
// the hot spot index.
// SIZE 0x6c
// VTABLE: LEGORACERS2 0x530fc4
class cFoyerHotSpot : public cPositionalObj {
public:
	cFoyerHotSpot(sObjectDesc* p_desc)
		: cPositionalObj(p_desc, p_desc->m_Placement.Pos), m_RadiusSq(Square(p_desc->m_Placement.Q.V.x)),
		  m_Index(*(int*) &p_desc->m_Placement.Q.V.y)
	{
	}

	// UNSURE-NAME: invented helper name.
	static float Square(float p_x) { return p_x * p_x; }

	void InitialiseObject();
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	void ShutDownObject();
	// FUNCTION: LEGORACERS2 0x42d260 FOLDED
	int GetObjectSize() { return sizeof(*this); } // 0x42d260 (shared with another 0x6c-byte class)

	int CheckObjectActivation(const Vector& p_pos) const;

	float m_RadiusSq; // 0x64
	int m_Index;      // 0x68
};

// VTABLE: LEGORACERS2 0x530fb4
class cRegisterFoyerHotSpot : public cObjectFactory {
public:
	cRegisterFoyerHotSpot(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43c280
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cFoyerHotSpot((sObjectDesc*) p_desc); }
};

#endif // FOYERHOTSPOT_H
