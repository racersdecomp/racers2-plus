#ifndef AWARDDISPLAY_H
#define AWARDDISPLAY_H

#include "Engine/Objects/GenStatic.h"
#include "Engine/Core/ClassRegister.h"

class cModel;

// The model loader (cModel::Read) and the model cache ModelTracker (0x579168): Models.h.

// The global at 0x554484 (cStoryManager, unlock sets at 0x1df4 / 0x1dfc): Story Control.h.

// Description of a cAwardDisplay: the general static head (its model name, 0x5c, is the model shown before the award
// is won) plus the second model and the award slot. UNSURE-NAME: no PS2 ctor symbol names it (PS2 pattern: each object
// class takes its own sInit<Class>*).
// SIZE 0x160
struct sInitAwardDisplay : public sInitGeneralStatic {
	sFileName m_Model2; // 0xdc model shown once the award is won
	int m_Type;         // 0x15c award slot (race bricks 0-3, hidden bricks 4-6, 7 upgrade)
};

// Displays an award model that is swapped for a second one once the award is won. The name is
// a guess (the factory is registered as "cAwardDisplay").
// SIZE 0x1c4
// VTABLE: LEGORACERS2 0x530b30 cObject
// VTABLE: LEGORACERS2 0x530ae0 cAtomPhysics
class cAwardDisplay : public cGeneralStatic {
public:
	cAwardDisplay(sInitAwardDisplay* p_desc)
		: cGeneralStatic(9, p_desc), m_Name1(AsFileName(p_desc->m_Model)), m_Name2(p_desc->m_Model2),
		  m_Type(p_desc->m_Type), m_AwardShown(0)
	{
	}

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	// GetObjectSize on the PS2 (multidef there: an in-class definition); a virtual slot 20.
	// FUNCTION: LEGORACERS2 0x4391b0
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50

	int IsAwardOn();

	sFileName m_Name1;  // 0xb4
	sFileName m_Name2;  // 0x134
	cModel* m_pModel1;   // 0x1b4
	cModel* m_pModel2;   // 0x1b8
	int m_Type;         // 0x1bc
	int m_AwardShown;     // 0x1c0 UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x530ad0
class cRegisterAwardDisplay : public cObjectFactory {
public:
	cRegisterAwardDisplay(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x439120
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cAwardDisplay((sInitAwardDisplay*) p_desc); }
};

extern cObjectFactory* pRegisterAwardDisplay;

#endif // AWARDDISPLAY_H
